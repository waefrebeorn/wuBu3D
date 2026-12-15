/* toon_solve.c -- the reframe solver, split out of toon_vis.c by the size gate (the measurement half
   stayed behind). The probe replicates the loop's camera derivation (toon_shot_cam guards, descent +
   aim correction, ladder, orbit), placement (toon_cast_place), pose path (walk override, gait phase/
   rate/drop) and yaw policy, then measures with toon_vis_measure -- one answer per shot, shared with
   the frame verdict. See toon_vis.h for the defect history. */
#include "toon_vis.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "toon_lens.h"
#include "film_sets.h"        /* film_woods_lens_clear: a lens inside a tree is not a shot */
#include "film_gait.h"        /* gait_cycle: the loop's per-shot gait phase seed (also via toon_vis.h) */
#include "toon_env.h"         /* toon_syllable: the caption envelope shape the loop rides */

#define RF_ST_ASMALL 10   /* staged control: A's drawn pixels (small body) */
#define RF_ST_BBIG   50   /* staged control: B's drawn pixels (the larger, subject body) */
#define RF_ST_CROP   1.0f /* staged control: fully inside the frame */

/* THE NEGATIVE CONTROL STAGES ITS OWN DISAGREEMENT. `make subjectctl` runs the gate with WU_RF_BODYA=1 (the old
   measure-A-only solver) and must see it FAIL; that stopped being true once no reel shot left the two bodies more
   than 0.05 apart (WORKQUEUE item 5). This synthetic pair is the case item 31 opened with -- B is the larger body, A
   is not -- and it runs through the same two lines the solver uses: the WU_RF_BODYA veto, then toon_vis_pick. With
   the control switch set it picks A and exits 1, so subject_gate's self-test line fails deterministically without
   depending on any film's staging. */
int toon_rf_selftest(void)
{
    ToonVisBody bd[2];
    memset(bd, 0, sizeof bd);
    bd[0].ok = 1; bd[0].seen = RF_ST_ASMALL; bd[0].fit = RF_ST_ASMALL; bd[0].crop = RF_ST_CROP;   /* small A, visible */
    bd[1].ok = 1; bd[1].seen = RF_ST_BBIG; bd[1].fit = RF_ST_BBIG; bd[1].crop = RF_ST_CROP;   /* larger B, visible -- the subject */
    if (getenv("WU_RF_BODYA")) bd[1].ok = 0;                            /* the solver's control line, verbatim */
    int pick = toon_vis_pick(bd);
    printf("subject_selftest: pick %c (want B)\n", pick == 1 ? 'B' : pick == 0 ? 'A' : '-');
    return pick == 1 ? 0 : 1;
}

/* ---------------------------------------------------------------- the reframe decision

   See toon_vis.h for the defect. The shape of the answer: a shot's orbit angle and standing-room offset are a
   function of the SHOT, measured at its first, middle and last frame, so that
     ./film10 --from=110 --to=110   and   frame 110 of a full render
   are the same picture, and so that an angle which rescues the opening of a shot cannot abandon its ending.

   The veto is the WORST sample, not the best: an angle that shows the subject at the top of a dolly and hides him
   at the bottom is the failure this is here to stop, and averaging the two would hide it. The floor is the 0.90 the
   single-frame search already used, so this widens what is measured rather than moving the bar. */
#define RF_ANGLES  5
#define RF_SAMPLES 3
#define RF_CLEAR   0.90f
#define RF_TALL    0.95f     /* a figure past this fraction of frame height is a close-up, not room to walk into */

static const float RF_DA[RF_ANGLES] = { 0.0f, 0.4363f, -0.4363f, 0.8727f, -0.8727f };  /* 0, +-25, +-50 deg */

/* One candidate rendered and measured: the set at sample u, seen from the authored lens orbited by `az`, with the
   cast placed exactly where the loop will place it -- both bodies, the standing-room offset on `who_off`'s mark, and
   the shoulder-width separation. Returns 0 when neither body can be measured (nothing drawn, or no mask fits).
   `*who` is the body the frame's verdict would name, from the same pick the report uses. */
/* THE LOOP'S DESCENT + AIM CORRECTION, replicated so the probe's camera is the shipped camera.
   toon_solve_camera (toon_camera.c) lowers look[1] until A's ground point is inside the frame, then yaws
   the look about the eye until the subject's head sits in the middle band. rf_measure used to stop at
   toon_shot_cam, so on walking shots it measured from a lens aimed at the shot midpoint while the loop
   aimed at the actor: why shot 10 read solver 0.00 (A off-frame at u=0) against frame 0.93. Same env
   guards as the loop: inserts skip both, WU_AIM=0 skips the yaw pass. */
static void rf_descent_aim(const ToonReframeReq *rq, float cam[3], float look[3], float u)
{
    if (rq->ins) return;
    {   /* ground contact: aim lower until A's mark projects inside the frame */
        float ly = look[1];
        V3 fp = v3(rq->ax + (rq->bx - rq->ax) * u, 0.0f, rq->az + (rq->bz - rq->az) * u);   /* current ground point, as the loop */
        for (int it = 0; it < 20; ++it) {
            Cam t = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], ly, look[2]), rq->shot->fov_deg, rq->W, rq->H);
            float px = 0.0f, py = 0.0f, pz = 0.0f;
            cam_project(&t, cam_view(&t, fp), &px, &py, &pz);
            if (py < (float)rq->H * 0.97f) break;
            ly -= 0.08f;
        }
        look[1] = ly;
    }
    {   /* aim correction: yaw about the eye until the subject head is centred */
        const char *aim = getenv("WU_AIM");
        if (aim && aim[0] == '0') return;
        const int two = rq->pose_b > 0 && (rq->cx * rq->cx + rq->cz * rq->cz) < 225.0f;
        const float cur_ax = rq->ax + (rq->bx - rq->ax) * u, cur_az = rq->az + (rq->bz - rq->az) * u;   /* current A position, as the loop */
        const float tgx = two ? 0.5f * (cur_ax + rq->cx) : cur_ax;
        const float tgz = two ? 0.5f * (cur_az + rq->cz) : cur_az;
        Cam tc = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
        for (int it = 0; it < 6; ++it) {
            V3 sv = cam_view(&tc, v3(tgx, 1.05f, tgz));
            if (sv.z <= 0.20f) break;
            float px = 0.0f, py = 0.0f, pz = 0.0f;
            cam_project(&tc, sv, &px, &py, &pz);
            float xf = px / (float)rq->W;
            if (xf >= 0.45f && xf <= 0.55f) break;
            float focal = 0.5f * (float)rq->W / tanf(0.5f * rq->shot->fov_deg * 0.017453293f);
            float err = 0.55f * atan2f(px - 0.5f * (float)rq->W, focal);
            float tx = look[0] - tc.eye.x, tz = look[2] - tc.eye.z;
            float se = sinf(err), ce = cosf(err);
            look[0] = tc.eye.x + tx * ce - tz * se;
            look[2] = tc.eye.z + tx * se + tz * ce;
            tc = cam_make(tc.eye, v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
        }
    }
}

static int rf_measure(const ToonReframeReq *rq, Frame *probe, float u, float az, float off_x, float off_z,
                      int who_off, float *vis, float *frac_h, int *who)
{
    float sx = 0.5f * (rq->ax + rq->bx), sz = 0.5f * (rq->az + rq->bz);
    float cam[3] = { rq->shot->cam[0], rq->shot->cam[1], rq->shot->cam[2] };
    float look[3] = { rq->shot->look[0], rq->shot->look[1], rq->shot->look[2] };
    /* THE SAME CAMERA THE LOOP DRAWS, guards and all. Deriving it from the authored values here (the first version of
       this fix) measured a lens 30 cm further out than the film's: the render's derived-framing step had pulled in, the
       solver's had not, so a shot "cleared at 1.00" rendered as SUBJECT NOT IN FRAME. */
    toon_shot_cam(cam, look, sx, sz, rq->cx, rq->cz, rq->shot->fov_deg, rq->shot->set,
                  u, rq->t0 + u * rq->dur, rq->motion, probe->w, probe->h, rq->ins, 0);
    /* THE CAMERA TRAVELS WITH THE WALK (toon_stage.c): both arrays shift by the walk vector * u, before
       solve_camera's descent/aim -- the probe stayed at the shot-start eye while the loop dollied (why
       shot 13 at u=1: probe eye 2.1 m behind the drawn eye, mask totals 17605 vs 9548). */
    { float wdx = rq->bx - rq->ax, wdz = rq->bz - rq->az;
      if (fabsf(wdx) + fabsf(wdz) > 0.15f) { cam[0] += wdx * u; cam[2] += wdz * u; look[0] += wdx * u; look[2] += wdz * u; } }
    rf_descent_aim(rq, cam, look, u);   /* the loop's descent + aim correction, before the orbit */
    if (az != 0.0f) {
        float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
        cam[0] = sx + rx0 * cosf(az) - rz0 * sinf(az);
        cam[2] = sz + rx0 * sinf(az) + rz0 * cosf(az);
    }
    Cam tc = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), rq->shot->fov_deg, probe->w, probe->h);
    cam_roll_apply(&tc, cam_roll_degrees(rq->roll));
    /* THE LADDER THE FRAME WILL APPLY, applied here too (toon_ladder_apply): the probe must derive the shipped
       camera, ladder included, or it optimises for a lens the film never draws. Guarded on the carried flag, not
       the define: the per-film script header never reaches this TU, so TOON_SHOT_WANT is undefined here. */
    if (rq->want_on)
        toon_ladder_apply(&tc, look, rq->ax + (rq->bx - rq->ax) * u, rq->az + (rq->bz - rq->az) * u, rq->want, rq->shot->fov_deg, probe->w, probe->h);   /* current position, as the loop */
    /* THE CAST THE FRAME WILL DRAW, from the loop's own placement rule (toon_cast_place): A on his authored path, B on
       the shot's look point, the offset on the protected body's mark, then the shoulder-width separation. */
    V3 pa, pb;
    toon_cast_place(&pa, &pb, rq->ax, rq->az, rq->bx, rq->bz, u, rq->cx, rq->cz, rq->stand_y,
                    who_off, off_x, off_z, tc.eye.x, tc.eye.z, rq->bx2, rq->bz2);
    /* THE BODIES THE FRAME WILL DRAW. cast_visibility rasterises the actor's CURRENT mesh, and the solver runs before
       the loop poses the cast for this frame, so an unposed solve measured the previous frame's pose: on ./film10 shot
       2 the sample at u=0.5 read 113849 px after shot 1 had been drawn and 114596 px in a fresh process, which was
       enough to sit either side of 0.90 and flip the chosen angle. The pose is applied here from the shot's own pose
       and the sample's own time, so the measurement does not depend on what was rendered before it. (env is the mouth envelope, a pure
       function of t through film_caption_at + toon_syllable -- the loop's own formula, toon_camera.c -- so it
       is passed at the sample's time, not held at 0: holding it at 0 was measured film2 shot 22, solver 0.94
       vs shipped frame 0.88, because the DRAWN sleeves swing forward 0.35*open with the voice and a probe at
       open 0 measures arms the film never draws; on twos the envelope is sampled at the quantized drawing
       time, which is exactly the tt computed here.) */
    /* THE LOOP'S POSE PATH FOR A (toon_stage.c): a travelling figure is posed P_WALK (unless talking),
       with the per-shot gait phase seed and clip rate, and the gait drop lowers the placement. The probe
       used to pose rq->pose raw at inline speed -- a standing figure where the film drew a walking one:
       why shot 13 read solver 0.57 (standing silhouette at u=1) against frame 0.07 (walk pose). */
    int pose_a = rq->pose;
    if (fabsf(rq->bx - rq->ax) + fabsf(rq->bz - rq->az) > 0.15f && pose_a != P_TALK) pose_a = P_WALK;
    { const char *fp = getenv("WU_FORCE_POSE"); if (fp) pose_a = atoi(fp); }
    float sp_a = sqrtf((rq->bx - rq->ax) * (rq->bx - rq->ax) + (rq->bz - rq->az) * (rq->bz - rq->az)) / (rq->dur > 0.01f ? rq->dur : 0.01f);
    const float tt_s = rq->t0 + u * rq->dur;
    float env_a = 0.0f, env_b = 0.0f, env1_a = 0.0f, env1_b = 0.0f;
    if (rq->fl) {
        float al = 0.0f;
        const char *cap = film_caption_at(rq->fl, tt_s, &al);
        float e = (cap && cap[0] && al > 0.0f) ? 0.85f * al * toon_syllable(tt_s) : 0.0f;
        float al1 = 0.0f; const char *cap1 = film_caption_at(rq->fl, tt_s + 0.133f, &al1);
        float e1 = (cap1 && cap1[0] && al1 > 0.0f) ? 0.85f * al1 * toon_syllable(tt_s + 0.133f) : 0.0f;
        env1_a = (rq->talker == 1) ? e1 : 0.0f;
        env1_b = (rq->talker == 2) ? e1 : 0.0f;
        env_a = (rq->talker == 1) ? e : 0.0f;
        env_b = (rq->talker == 2) ? e : 0.0f;
    }
    { float gu = 0.37f * (float)rq->index; gu -= (float)(int)gu;
      toon_actor_gait_phase(rq->actor, gait_cycle() * gu); toon_actor_gait_rate(rq->actor, sp_a); }
    toon_actor_pose(rq->actor, pose_a, tt_s, env_a, env1_a, rq->motion, sp_a);
    { float gd = toon_actor_gait_drop(rq->actor); if (gd > 0.0005f) pa.y -= gd; }
    { float gu = 0.53f * (float)rq->index; gu -= (float)(int)gu;
      toon_actor_gait_phase(rq->actor_b, gait_cycle() * gu); toon_actor_gait_rate(rq->actor_b, 0.0f); }
    { int pose_b = rq->pose_b; const char *fp = getenv("WU_FORCE_POSE_B"); if (fp) pose_b = atoi(fp);
      toon_actor_pose(rq->actor_b, pose_b, tt_s, env_b, env1_b, rq->motion, 0.0f); }
    { float gd = toon_actor_gait_drop(rq->actor_b); if (gd > 0.0005f) pb.y -= gd; }
    /* THE YAW THE LENS WILL ACTUALLY DRAW -- the loop's policy (toon_stage.c), not the old always-face-the-lens
       rule. Bodies keep their WORLD authored yaw; the lens-relative correction applies only under WU_LENS_YAW=1,
       and WU_FORCE_YAW pins A. The probe used to turn each body to its eye unconditionally, so on an orbited
       solver candidate it measured a frontal body the film never draws: film2 shot 6 read B 0.50 in the probe
       (turned ~69 deg to face the orbited eye) against 0.32 in the frame (authored facing, back three-quarter
       to the orbited lens). The ayaw1 head turn is interpolated below at the sample's u. */
    float wayaw = rq->ayaw, wbyaw = rq->byaw;
    if (rq->ayaw1 != 0.0f && rq->ayaw1 != rq->ayaw) {   /* the loop's head turn, at this sample's u (toon_stage.c) */
        float p = (u - 0.34f) / 0.30f; p = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
        wayaw = rq->ayaw + (rq->ayaw1 - rq->ayaw) * (p * p * (3.0f - 2.0f * p));
    }
    { const char *rel = getenv("WU_LENS_YAW");
      if (rel && rel[0] == '1') {
          wayaw = toon_yaw_to_lens(atan2f(tc.eye.x - pa.x, tc.eye.z - pa.z) + wayaw, tc.eye.x, tc.eye.z, pa.x, pa.z);
          wbyaw = toon_yaw_to_lens(atan2f(tc.eye.x - pb.x, tc.eye.z - pb.z) + rq->byaw, tc.eye.x, tc.eye.z, pb.x, pb.z);
      } }
    { const char *fy = getenv("WU_FORCE_YAW"); if (fy) wayaw = (float)atof(fy) * 3.14159265f / 180.0f; }
    frame_clear(probe, 0, 0, 0);
    film_build_set(probe, &tc, rq->shot, (FilmSets *)rq->sets, u * rq->dur, rq->dur, rq->glow_gain, NULL, pa,
                   rq->night);
    /* BOTH BODIES ARE DRAWN INTO THE PROBE, exactly as the loop draws them. The probe used to hold the set and nothing
       else, which cost the measurement two things: the mask-fit check (does the scene's depth at a mask pixel belong
       to the body?) had no body to agree with, so the pick's fallback -- the rule that saved film2 shot 2 -- could
       never fire in the solver; and one actor's silhouette counted as "seen" even where the other body stood in front
       of it, which is part of why the solver read 0.93 on `why` shot 3 while the same frames' verdict read 0.94. With
       both drawn, the solver measures the frame the film ships. */
    toon_actor_draw(rq->actor, probe, &tc, pa, wayaw, env_a);
    toon_actor_draw(rq->actor_b, probe, &tc, pb, wbyaw, env_b);
    ToonVisBody bd[2];
    toon_vis_measure(probe, &tc, probe->w, probe->h, rq->actor, pa, wayaw, rq->actor_b, pb, wbyaw, bd);
    /* THE NEGATIVE CONTROL. WU_RF_BODYA=1 restores item 30's solver: measure A and only A, whatever the frame's
       verdict would name. `make subject_gate` runs it and must see the disagreement. */
    if (getenv("WU_RF_BODYA")) bd[1].ok = 0;
    int pick = toon_vis_pick(bd);
    /* A TWO-SHOT HAS TO HOLD BOTH BODIES. toon_vis_pick names the body the verdict is about -- in a two-shot that is the
       one in front -- and the solver then scored only that body, so a frame could slice the second person in half and
       still read "subject 1.00 visible". Measured on twobit: B is 1.6 m to the side of A, and at `size` 0.44-0.50 four
       of eight frames showed a torso and no head, with the solver reporting 0.96. When the shot declares a second body,
       the score is the WORST of the two, so an angle that loses either one is not an angle. */
    if (rq->pose_b > 0 && bd[0].ok && bd[1].ok) {
        const float v0 = toon_vis_value(&bd[0]), v1 = toon_vis_value(&bd[1]);
        pick = (v1 < v0) ? 1 : 0;
        if (getenv("WU_RF_DEBUG"))
            fprintf(stderr, "rf shot %d u %.2f two bodies: A %.2f B %.2f -> scoring %c\n",
                    rq->index, (double)u, (double)v0, (double)v1, pick ? 'B' : 'A');
    }
    if (getenv("WU_RF_DEBUG"))
        fprintf(stderr, "rf shot %d u %.2f az %+3.0f off %.1f/%.1f eye %.2f,%.2f,%.2f a %.2f,%.2f (seen %ld hid %ld "
                        "fit %ld) b %.2f,%.2f (seen %ld hid %ld fit %ld) pick %d\n",
                rq->index, (double)u, (double)(az * 57.2958f), (double)off_x, (double)off_z,
                (double)tc.eye.x, (double)tc.eye.y, (double)tc.eye.z, (double)pa.x, (double)pa.z,
                bd[0].seen, bd[0].hidden, bd[0].fit, (double)pb.x, (double)pb.z,
                bd[1].seen, bd[1].hidden, bd[1].fit, pick);
    if (pick < 0) return 0;
    *vis = toon_vis_value(&bd[pick]);
    *frac_h = bd[pick].fh;
    *who = pick;
    return 1;
}

/* The worst sample of one candidate over the shot, and the sample it came from. `ok` reports whether every sample
   measured at all -- a shot whose cast draws nothing anywhere is not scored, it is refused. */
static float rf_worst(const ToonReframeReq *rq, Frame *probe, float az, float off_x, float off_z, int who_off,
                      int *samples, float *tallest, int *who_worst, float *u_worst)
{
    static const float U0[RF_SAMPLES] = { 0.0f, 0.5f, 1.0f };
    float U[RF_SAMPLES];
    /* SAMPLE THE FRAMES THAT SHIP, NOT THE EXACT u ENDPOINTS. The loop draws whole frames: a shot starting at
       t0=22.808s/fps30 has its first drawn frame at t=685/30 (u=0.0156), and a thin occluder (the stand post) can
       cross the actor between u=0.0 and that first frame -- measured on why shot 10, where the probe read 0.94 at
       exact u=0 and the shipped frame 0.69 with the post through the torso. The gate's plan samples are the first
       frame, the middle frame and the last frame of the shot (cut_plan), so the probe samples those same frame
       times. Fallback {0, .5, 1} when the host did not carry an fps. */
    for (int si = 0; si < RF_SAMPLES; ++si) U[si] = U0[si];
    if (rq->fps > 0.0f && rq->dur > 0.0f) {
        int f0 = (int)(rq->t0 * rq->fps + 0.5f);
        while (f0 > 0 && (f0 - 1) / rq->fps >= rq->t0) f0--;
        while (f0 / rq->fps < rq->t0) f0++;
        int f1 = (int)((rq->t0 + rq->dur) * rq->fps + 0.5f);
        while (f1 > f0 && (f1 - 1) / rq->fps >= rq->t0 + rq->dur) f1--;
        while (f1 / rq->fps < rq->t0 + rq->dur) f1++;
        int fl = f1 - 1; if (fl < f0) fl = f0;
        int fm = f0 + (fl - f0) / 2;
        /* QUANTIZE LIKE THE SHIPPED FRAME: on twos the loop draws the pose of
           the quantized local frame (shot-start + floor(local/hold)*hold), so
           a probe at the raw frame time measures a pose the film never shows
           — measured film2 shot 22: solver 0.94 vs shipped frame 0.88 solely
           from that one-frame offset. Mirror cut_frame's arithmetic. */
        const int hold = rq->hold > 1 ? rq->hold : 1;
        int F[3]; F[0] = f0; F[1] = fm; F[2] = fl;
        for (int si = 0; si < RF_SAMPLES; ++si) {
            int lf = (int)(((float)F[si] / rq->fps - rq->t0) * rq->fps + 1e-4f);
            if (lf < 0) lf = 0;
            if (hold > 1) lf -= lf % hold;
            U[si] = ((float)lf / rq->fps) / rq->dur;
        }
        for (int si = 0; si < RF_SAMPLES; ++si) { if (U[si] < 0.0f) U[si] = 0.0f; if (U[si] > 1.0f) U[si] = 1.0f; }
    }
    float worst = 1.0f;
    int recorded = 0;
    *samples = 0;
    *tallest = 0.0f;
    *who_worst = -1;
    *u_worst = 0.0f;
    for (int si = 0; si < RF_SAMPLES; ++si) {
        float vis = 0.0f, fh = 0.0f;
        int who = -1;
        /* A SAMPLE WHERE THE CAST DRAWS NOTHING IS A ZERO, NOT A SKIP. Skipping it was the same mistake the gate made
           in item 28: the candidates whose worst sample was unmeasurable looked like the best candidates. On ./film10
           shot 2 the -25 degree candidate lost the subject entirely at u=0 and was scored 1.00 on the two samples that
           did measure, so it won the search and shipped a frame reading SUBJECT NOT IN FRAME. */
        if (!rf_measure(rq, probe, U[si], az, off_x, off_z, who_off, &vis, &fh, &who)) {
            (*samples)++;
            /* A ZERO IS A READING, so it is recorded as one and a later sample cannot outrank it. The first version
               of this carried the "nobody drawn" case as who = -1 and tested `*who_worst < 0` to mean "nothing
               recorded yet", which is also who = -1 -- so the NEXT sample, any next sample, overwrote the zero.
               Measured: film10 shot 2 at -25 degrees lost the cast entirely at u=0 and scored itself 1.00 on the two
               samples that did measure, chose the angle, and shipped frames 205 and 527 reading SUBJECT NOT IN FRAME. */
            if (!recorded || 0.0f < worst) { worst = 0.0f; *who_worst = -1; *u_worst = U[si]; recorded = 1; }
            continue;
        }
        (*samples)++;
        if (!recorded || vis < worst) { worst = vis; *who_worst = who; *u_worst = U[si]; recorded = 1; }
        if (fh > *tallest) *tallest = fh;
    }
    return worst;
}

/* WHERE THE LENS WOULD STAND FOR A CANDIDATE ANGLE, so a tree can be asked before a frame is spent measuring it.
   Same construction rf_measure uses, plus the orbit about the subject that the solver applies to the answer. */
static void rf_cam_at(const ToonReframeReq *rq, float az, float cam[3])
{
    float look[3] = { rq->shot->look[0], rq->shot->look[1], rq->shot->look[2] };
    const float sx = 0.5f * (rq->ax + rq->bx), sz = 0.5f * (rq->az + rq->bz);
    toon_shot_cam(cam, look, sx, sz, rq->cx, rq->cz, rq->shot->fov_deg, rq->shot->set,
                  0.5f, rq->t0 + 0.5f * rq->dur, rq->motion, rq->W, rq->H, rq->ins, 0);
    { float wdx = rq->bx - rq->ax, wdz = rq->bz - rq->az;   /* travel at u=0.5, as rf_measure (toon_stage.c) */
      if (fabsf(wdx) + fabsf(wdz) > 0.15f) { cam[0] += wdx * 0.5f; cam[2] += wdz * 0.5f; look[0] += wdx * 0.5f; look[2] += wdz * 0.5f; } }
    rf_descent_aim(rq, cam, look, 0.5f);   /* same construction as rf_measure, bark eye included */
    const float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
    cam[0] = sx + rx0 * cosf(az) - rz0 * sinf(az);
    cam[2] = sz + rx0 * sinf(az) + rz0 * cosf(az);
    if (rq->want_on) {   /* the eye the frame ships, ladder included: the bark is asked at THIS eye */
        Cam tc = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
    cam_roll_apply(&tc, cam_roll_degrees(rq->roll));
        toon_ladder_apply(&tc, look, rq->ax + (rq->bx - rq->ax) * 0.5f, rq->az + (rq->bz - rq->az) * 0.5f, rq->want, rq->shot->fov_deg, rq->W, rq->H);   /* current position at u=0.5, as the loop */
        cam[0] = tc.eye.x; cam[1] = tc.eye.y; cam[2] = tc.eye.z;
    }
}

int toon_reframe_solve(const ToonReframeReq *rq, ToonReframe *out)
{
    if (!rq || !out || !rq->shot || !rq->sets || !rq->actor || !rq->actor->c) return 0;
    memset(out, 0, sizeof *out);
    Frame probe;
    if (!frame_alloc(&probe, rq->W, rq->H, 1)) return 0;

    float best_worst = -1.0f, best_az = 0.0f;
    int best_samples = 0, best_who = -1, room_who = -1;
    float best_u = 0.0f;
    /* Candidate validity (woods lens-clearance): computed once for all angles -- cheap camera maths, no renders.
       A lens inside a tree is not a shot (see the old per-candidate note, THE LAMP HILL frame 836). */
    int valid[RF_ANGLES];
    for (int ti = 0; ti < RF_ANGLES; ++ti) {
        valid[ti] = 1;
        if (rq->shot->set == WU_SET_WOODS) {
            float cq[3];
            rf_cam_at(rq, RF_DA[ti], cq);
            const float clr = film_woods_lens_clear(cq[0], cq[2]);
            if (clr < 0.45f) {
                if (getenv("WU_LENSCLR"))
                    fprintf(stderr, "lens clear: %.0f deg skipped, %.2f m from bark\n", (double)(RF_DA[ti] * 57.2958f), (double)clr);
                valid[ti] = 0;
            }
        }
    }
    /* The authored angle (ti 0) is tried FIRST at full resolution, exactly as before: a shot that never had a
       problem keeps the camera the director wrote, and clears break the search immediately. */
    int cleared = 0;
    if (valid[0]) {
        int samples = 0, who = -1;
        float tallest = 0.0f, u = 0.0f;
        float worst = rf_worst(rq, &probe, RF_DA[0], 0.0f, 0.0f, 0, &samples, &tallest, &who, &u);
        if (samples > 0) {
            best_worst = worst; best_az = RF_DA[0]; best_samples = samples; best_who = who; best_u = u;
            if (worst >= RF_CLEAR) cleared = 1;
        }
    }
    if (!cleared) {
        /* COARSE-TO-FINE for the remaining angles: rank them at half resolution (visibility fractions move by
           ~0.01-0.03 there), refine in coarse order at full resolution, first clearer wins, else best refined.
           The full-res refine still decides -- coarse only orders the search. Choices are A/B-verified against
           the pre-change solver per shot (film2/why autofix lines) before this behaviour ships. */
        Frame cprobe;
        ToonReframeReq rq2 = *rq;
        rq2.W = rq->W / 2; rq2.H = rq->H / 2;
        float coarse[RF_ANGLES];
        int have_coarse = frame_alloc(&cprobe, rq2.W, rq2.H, 1) != 0;
        for (int ti = 0; ti < RF_ANGLES; ++ti) coarse[ti] = -1.0f;
        if (have_coarse) {
            for (int ti = 1; ti < RF_ANGLES; ++ti) {
                if (!valid[ti]) continue;
                int samples = 0, who = -1;
                float tallest = 0.0f, u = 0.0f;
                coarse[ti] = rf_worst(&rq2, &cprobe, RF_DA[ti], 0.0f, 0.0f, 0, &samples, &tallest, &who, &u);
                if (samples == 0) coarse[ti] = -1.0f;
            }
            frame_release(&cprobe);
        }
        int order[RF_ANGLES], nord = 0;
        for (int ti = 1; ti < RF_ANGLES; ++ti) if (valid[ti]) order[nord++] = ti;
        for (int a = 0; a < nord; ++a) for (int b = a + 1; b < nord; ++b)
            if (coarse[order[b]] > coarse[order[a]]) { int t = order[a]; order[a] = order[b]; order[b] = t; }
        for (int oi = 0; oi < nord && !cleared; ++oi) {
            int ti = order[oi];
            int samples = 0, who = -1;
            float tallest = 0.0f, u = 0.0f;
            float worst = rf_worst(rq, &probe, RF_DA[ti], 0.0f, 0.0f, 0, &samples, &tallest, &who, &u);
            if (samples == 0) continue;
            if (worst > best_worst) {
                best_worst = worst; best_az = RF_DA[ti]; best_samples = samples; best_who = who; best_u = u;
            }
            if (worst >= RF_CLEAR) cleared = 1;   /* first clearer in coarse order */
        }
    }
    if (best_worst < 0.0f) { frame_release(&probe); return 0; }

    /* STANDING ROOM. No angle cleared it: walk the mark of the body the verdict names toward the lens in half-metre
       steps, measured at all three samples, and take the first spot the lens can see up to 95% of height. An authored
       mark is never moved. */
    float off_x = 0.0f, off_z = 0.0f;
    int room = 0, samples = best_samples;
    /* HOW FAR THE MARK MAY MOVE. A placeholder mark is not a staging choice, it is a missing value, so it may walk up
       to 3.5 m; an AUTHORED mark is the director's staging and moves at most 1.5 m, and only when no angle clears the
       shot at all. Item 29 refused to touch an authored mark outright, and the price of that rule is now measured: two
       of the fleet's 67 shots (why 2 and why 13) hide their subject for their whole length at every angle, and a shot
       nobody can see is not a staging choice either. */
    const int room_steps = rq->placeholder ? 7 : 3;
    if (best_worst < RF_CLEAR) {
        int who_room = best_who < 0 ? 0 : best_who;
        float sx = 0.5f * (rq->ax + rq->bx), sz = 0.5f * (rq->az + rq->bz);
        float cam[3] = { rq->shot->cam[0], rq->shot->cam[1], rq->shot->cam[2] };
        float look[3] = { rq->shot->look[0], rq->shot->look[1], rq->shot->look[2] };
        toon_shot_cam(cam, look, sx, sz, rq->cx, rq->cz, rq->shot->fov_deg, rq->shot->set,
                      0.5f, rq->t0 + 0.5f * rq->dur, rq->motion, rq->W, rq->H, rq->ins, 0);
        float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
        float ex = sx + rx0 * cosf(best_az) - rz0 * sinf(best_az);
        float ez = sz + rx0 * sinf(best_az) + rz0 * cosf(best_az);
        if (rq->want_on) {   /* the direction is measured toward the eye the frame ships, ladder included */
            Cam tc = cam_make(v3(ex, cam[1], ez), v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
    cam_roll_apply(&tc, cam_roll_degrees(rq->roll));
            toon_ladder_apply(&tc, look, rq->ax + (rq->bx - rq->ax) * 0.5f, rq->az + (rq->bz - rq->az) * 0.5f, rq->want, rq->shot->fov_deg, rq->W, rq->H);   /* current position at u=0.5, as the loop */
            ex = tc.eye.x; ez = tc.eye.z;
        }
        /* the mark the offset is measured from is the protected body's own: A's mid-path mark, or B's look point */
        float mx = who_room == 1 ? rq->cx : 0.5f * (rq->ax + rq->bx);
        float mz = who_room == 1 ? rq->cz : 0.5f * (rq->az + rq->bz);
        float dx = ex - mx, dz = ez - mz, dl = sqrtf(dx * dx + dz * dz);
        if (dl > 0.1f) {
            dx /= dl; dz /= dl;
            for (int si = 1; si <= room_steps; ++si) {
                float ox = dx * 0.5f * (float)si, oz = dz * 0.5f * (float)si;
                float tallest = 0.0f, u = 0.0f;
                int s2 = 0, who = -1;
                float worst = rf_worst(rq, &probe, best_az, ox, oz, who_room, &s2, &tallest, &who, &u);
                if (s2 == 0) continue;
                if (worst >= RF_CLEAR && tallest <= RF_TALL) {
                    off_x = ox; off_z = oz; room = si;
                    best_worst = worst; samples = s2; best_who = who; best_u = u;
                    /* THE MARK THE OFFSET IS ON, which is not the same thing as the body the worst sample
                       happened to name: `who_room` is who was walked, and the loop has to walk that same body or it
                       stages a cast the solver never measured -- measured: with off on B and this field naming A,
                       `toon` shot 7 read 0.97 from the solver and 1.00 from the frame. */
                    room_who = who_room;
                    break;
                }
            }
        }
    }

    frame_release(&probe);
    out->az = best_az;
    out->off_x = off_x;
    out->off_z = off_z;
    out->vis = best_worst;
    out->samples = samples;
    out->room = room;
    /* TWO NAMES, because they are two different facts: WHO'S MARK MOVED (the placement the loop must reproduce)
       and WHOSE NUMBER THE PRINTED VISIBILITY IS (the sample the search scored worst). They differ whenever the
       worst sample and the walked body are not the same actor -- `toon` shot 7 walks B and scores A at u=0 -- and
       conflating them at first made the loop move A's mark while the solver had measured B's. */
    out->who = (char)(room ? room_who : (best_who < 0 ? 0 : best_who));
    out->vis_who = (char)(best_who < 0 ? 0 : best_who);
    out->worst_u = best_u;
    return 1;
}
