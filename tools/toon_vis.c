/* toon_vis.c -- the two measurements toon.c takes of its own frame, in one place.

THE BUG THIS FILE EXISTS TO END. cast_visibility and cast_boundary_clutter rasterise the cast into a scratch
frame and compare it with the scene's depth. Both of them did it with m4_trs(place, 0.0f, 1.0f) -- yaw zero --
while the host drew the same body at sh->ayaw or sh->byaw. On shot 14 of ./toon (yaw 0.42) the mask at yaw 0
covered 9511 px of which 5801 sat on the drawn body: the number in the gate, 0.67 visible with 3152 px hidden,
described a character standing at an angle nobody rendered. Measured from the body the lens actually drew, the
same frame is 14260/14260 = 1.00 visible. The yaw is an argument now.

The second half of the same fault: the block ran after A was drawn and before B was. A mask drawn from a body
that is not in the depth buffer can only be "seen" -- the scene behind him is always further away -- so every
B reading was 1.00 visible with 0 hidden. That is not a measurement, it is arithmetic on an empty scene. The
report now runs after both draws, and a mask that does not land on the drawn body's own depth is rejected
rather than believed. The fit number is the check: of the mask pixels nothing occludes, how many are within
10 cm of the depth buffer's surface at that pixel, which is the body that was drawn.
*/
#include "toon_vis.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "toon_lens.h"
#include "film_sets.h"        /* film_woods_lens_clear: a lens inside a tree is not a shot */

/* A NEGATIVE ASK IS AN INSERT (film2 writes want = -1 for the shots that leave the actor out on purpose). The
   insert flag and the ladder ask ride on ToonReframeReq (rq.ins / rq.want_on), filled in by toon_camera.c where
   the script header and the ToonShot are in scope: this TU never includes the per-film script header, so
   TOON_SHOT_WANT is undefined here and the old TOON_VIS_INS macro silently expanded to 0 -- the probe derived
   insert cameras as if no shot were an insert. Carried fields cannot drift that way. */

float toon_vis_value(const ToonVisBody *b)
{
    /* CLIPPED PIXELS ARE NOT VISIBLE PIXELS. The mask only holds what fit in the frame, so the ratio below is
       "unoccluded where drawn", not "how much of this body is on screen". Multiplying by the projected-box crop makes the
       number mean what every caller already assumed it meant. */
    long tot = b->seen + b->hidden;
    float v = tot > 0 ? (float)b->seen / (float)tot : 0.0f;
    return v * (b->crop > 0.0f ? b->crop : 0.0f);
}

static float fit_fraction(long fit, long seen)
{
    return seen > 0 ? (float)fit / (float)seen : 0.0f;
}

/* THE CROP, FROM THE PROJECTED BOX. Every vertex of the posed body goes through the camera; the axis-aligned screen box
   of the result, intersected with the frame, over the box's own area. The bounding-box approximation is the standard one
   (Eurographics Symposium on Rendering 2006, probabilistic occlusion culling: the exact screen coverage "would require an
   occlusion query by itself"), and it is exact for the one question asked here: is the body hanging off an edge. A body
   with a vertex behind the lens returns 1.0 -- a straddled camera is a different defect, caught by the other tests. */
static float vis_crop(const FilmCast *fc, Cam *c, int W, int H, V3 pos, float yaw)
{
    const Mesh *m = fc ? cast_mesh(fc) : NULL;
    const M4 xf = m4_trs(pos, yaw, 1.0f);   /* the actor's placement: posed verts are cast-local, the draw puts them at pos/yaw (cast_draw_at) */
    if (!m || m->n < 1 || !m->q) return 1.0f;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    int n = 0;
    for (int i = 0; i < m->n; ++i) {
        for (int k = 0; k < 4; ++k) {
            float sx = 0, sy = 0, d = 0;
            /* cam_project takes VIEW space -- its v.z is the depth. Handing it world coordinates returns the far
               sentinel for a body standing 3 m away, and the first version of this function therefore reported a crop
               of 1.00 for a man cut in half. */
            cam_project(c, cam_view(c, m4_point(xf, m->q[i].v[k])), &sx, &sy, &d);
            if (d <= 0.02f) return 1.0f;
            if (sx < x0) x0 = sx;
            if (sx > x1) x1 = sx;
            if (sy < y0) y0 = sy;
            if (sy > y1) y1 = sy;
            ++n;
        }
    }
    if (n < 3) return 1.0f;
    const float bw = x1 - x0, bh = y1 - y0;
    if (bw < 1.0f || bh < 1.0f) return 1.0f;
    const float ix0 = x0 < 0 ? 0 : x0, ix1 = x1 > W ? (float)W : x1;
    const float iy0 = y0 < 0 ? 0 : y0, iy1 = y1 > H ? (float)H : y1;
    if (ix1 <= ix0 || iy1 <= iy0) return 0.0f;
    return ((ix1 - ix0) * (iy1 - iy0)) / (bw * bh);
}

int toon_vis_measure(const Frame *f, Cam *c, int W, int H,
                     Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw, ToonVisBody out[2])
{
    memset(out, 0, 2 * sizeof out[0]);
    /* TWO MASKS, NOT TWO PASSES. Each body is rasterised into its own depth buffer, and cast_mask_fit is told what the
       other body covers -- that is what turns "the scene is nearer than my mask here" into "my co-star owns this
       pixel". Both buffers are released before returning; the readings are counts, not frames. */
    Frame ma, mb;
    int ha = (A && A->c && frame_alloc(&ma, W, H, 1)) ? 1 : 0;
    int hb = (B && B->c && frame_alloc(&mb, W, H, 1)) ? 1 : 0;
    if (ha) cast_mask_depth(A->c, c, W, H, pa, ayaw, &ma);
    if (hb) cast_mask_depth(B->c, c, W, H, pb, byaw, &mb);
    CastMask ca, cb;
    int oka = ha && cast_mask_fit(&ma, hb ? &mb : NULL, f, W, H, &ca);
    int okb = hb && cast_mask_fit(&mb, ha ? &ma : NULL, f, W, H, &cb);
    if (ha) frame_release(&ma);
    if (hb) frame_release(&mb);
    if (oka) {
        out[0].seen = ca.seen; out[0].hidden = ca.hidden; out[0].below = ca.below; out[0].fit = ca.fit;
        out[0].over = ca.over; out[0].stray = ca.stray; out[0].touch = ca.touch; out[0].fh = ca.fh;
        out[0].crop = A ? vis_crop(A->c, c, W, H, pa, ayaw) : 1.0f;
        out[0].ok = 1;
    }
    /* A reading that covers every pixel is not a body, it is a degenerate mesh -- the camera inside the actor.
       Anything claiming 95% of the frame is rejected rather than believed. */
    if (okb && (cb.seen + cb.hidden) < (long)(0.95 * (double)(W * H))) {
        out[1].seen = cb.seen; out[1].hidden = cb.hidden; out[1].below = cb.below; out[1].fit = cb.fit;
        out[1].over = cb.over; out[1].stray = cb.stray; out[1].touch = cb.touch; out[1].fh = cb.fh;
        out[1].crop = B ? vis_crop(B->c, c, W, H, pb, byaw) : 1.0f;
        out[1].ok = 1;
    }
    /* BOTH READINGS, on demand: the veto's denominator (seen) and the attribution counts are what a reader needs to
       tell "occluded by the set" from "occluded by the co-star" from "this mask is not the drawn body". cast_visibility
       prints the same line for callers with one body; this is the two-body form, so the film's own frames and the
       solver's probes cannot print different formats for the same question. */
    if (getenv("WU_VIS_FIT"))
        fprintf(stderr, "mask-fit: A %ld of %ld unoccluded px (%.2f), over %ld, touch %ld | B %ld of %ld (%.2f), "
                        "over %ld, touch %ld\n",
                oka ? ca.fit : 0, oka ? ca.seen : 0, oka && ca.seen ? (double)((float)ca.fit / (float)ca.seen) : 0.0,
                oka ? ca.over : 0, oka ? ca.touch : 0,
                okb ? cb.fit : 0, okb ? cb.seen : 0, okb && cb.seen ? (double)((float)cb.fit / (float)cb.seen) : 0.0,
                okb ? cb.over : 0, okb ? cb.touch : 0);
    int drawn = 0;
    for (int i = 0; i < 2; ++i)
        if (out[i].ok && out[i].seen + out[i].hidden > 0) drawn++;
    return drawn;
}

int toon_vis_pick(const ToonVisBody b[2])
{
    /* THE LARGER BODY COUNTS, because a two-pixel speck of the other actor scores 1.00 and would outrank a properly
       framed subject -- but SIZE IS NOT THE ONLY VOTE. A shot that stages the second actor somewhere the lens never
       drew him produces a mask that lands on the scenery (film2 shot 2 read "actor B: MASK IS NOT THE DRAWN BODY
       (fit 0.65)" on every frame while A stood in the middle of the same frame with a mask that fitted), and the
       frame used to be thrown away rather than measured. Fit is a VETO on a body, not on the frame: the larger body
       is taken when it fits, the smaller one when only it fits, and the frame is unmeasurable only when neither does.

       This is ONE function because the report and the reframe solver must pick the same body: item 30's solver
       protected A unconditionally and scored `why` shot 3 at 0.93 while the verdict for the same frames named B at
       1.00. */
    int big = -1;
    for (int i = 0; i < 2; ++i)
        if (b[i].ok && b[i].seen + b[i].hidden > 0 &&
            (big < 0 || (b[i].seen + b[i].hidden) > (b[big].seen + b[big].hidden)))
            big = i;
    if (big < 0) return -1;
    int other = 1 - big;
    if (fit_fraction(b[big].fit, b[big].seen) < TOON_VIS_FIT_FLOOR &&
        b[other].ok && b[other].seen + b[other].hidden > 0)
        return other;
    return big;
}

int toon_vis_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                    Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw)
{
    static const char WHO[2] = { 'A', 'B' };
    ToonVisBody bd[2];
    toon_vis_measure(f, c, W, H, A, pa, ayaw, B, pb, byaw, bd);
    int pick = toon_vis_pick(bd);
    if (pick < 0) {
        /* A shot that shows nobody is a defect, and the line names the shot so a reader can look at it. */
        fprintf(stderr, "vis frame %u shot %d: SUBJECT NOT IN FRAME\n", id.frame, id.shot);
        return 0;
    }

    ToonVisBody *v = &bd[pick];
    float fitf = fit_fraction(v->fit, v->seen);
    if (fitf < TOON_VIS_FIT_FLOOR) {
        /* THE NUMBER WOULD BE A LIE, so it is not printed as one: a mask drawn at the wrong yaw, or from an actor who
           had not been drawn yet, compared against a depth buffer that therefore contained nobody. */
        fprintf(stderr, "vis frame %u shot %d actor %c: MASK IS NOT THE DRAWN BODY "
                        "(fit %.2f of %ld unoccluded px) -- measurement discarded\n",
                id.frame, id.shot, WHO[pick], (double)fitf, v->seen);
        return 0;
    }

    float vis = toon_vis_value(v);
    /* WHOSE OCCLUSION IT IS, when the frame has an answer. `over` is a body in the frame, not a tolerance: a report
       that says "hidden 21000" cannot tell a wall from the co-star, and the two want different fixes (a camera move
       versus staging). Appended after the fields every gate already parses, so a new sentence does not move a number. */
    char who[200];
    who[0] = '\0';
    if (v->over > 0)
        snprintf(who + strlen(who), sizeof who - strlen(who), ", %ld of the occlusion is the other body", v->over);
    if (v->touch > 0)
        snprintf(who + strlen(who), sizeof who - strlen(who), ", %ld px touching it", v->touch);
    if (v->stray > 0)
        snprintf(who + strlen(who), sizeof who - strlen(who), ", %ld px of the mask agree with no surface", v->stray);
    fprintf(stderr, "vis frame %u shot %d actor %c: %.2f visible (%ld/%ld) height %.2f, hidden %ld, "
                    "%ld of it below midline, mask fit %.2f%s\n",
            id.frame, id.shot, WHO[pick], (double)vis, v->seen, v->seen + v->hidden, (double)v->fh, v->hidden,
            v->below, (double)fitf, who);
    return 1;
}

int toon_clutter_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                        Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw)
{
    if (!f->rgb) return 0;
    float cf = 0.0f, cf2 = 0.0f;
    int okc = A->c && cast_boundary_clutter(A->c, c, W, H, pa, ayaw, f, f->rgb, &cf);
    if (B->c && cast_boundary_clutter(B->c, c, W, H, pb, byaw, f, f->rgb, &cf2)) {
        if (!okc || cf2 > cf) { cf = cf2; okc = 1; }
    }
    if (!okc) {
        /* Silence used to mean both "nothing behind him" and "the cast drew nothing", and the gate cannot tell
           those apart. A shot with no outline is reported, not skipped. */
        fprintf(stderr, "clutter frame %u shot %d: NO OUTLINE MEASURED\n", id.frame, id.shot);
        return 0;
    }
    fprintf(stderr, "clutter frame %u shot %d: %.2f of the outline has a bright object behind it\n",
            id.frame, id.shot, (double)cf);
    return 1;
}

/* ---------------------------------------------------------------- which frames anyone should look at

   A gate cannot sample a film by index and call it coverage. These four functions move the sampling plan out of the
   shell: the frames come from the cut (cut_plan), the host prints them, and a gate reads the plan and renders exactly
   those frames in one process. */

int toon_vis_plan(const WuCut *cut, float fps, int per_shot, int total_frames)
{
    int plan[4096];
    int n = cut_plan(cut, fps, per_shot, plan, 4096);
    if (n <= 0) {
        fprintf(stderr, "plan: no frames for %d samples per shot\n", per_shot);
        return 0;
    }
    int shots = 0, prev = -1;
    for (int k = 0; k < n; ++k) {
        int s = cut_index_at(cut, (float)plan[k] / fps);
        if (s != prev) { shots++; prev = s; }
        printf("plan frame %d shot %d\n", plan[k], s);
    }
    printf("plan: %d shots, %d samples, %d frames of the film\n", shots, n, total_frames);
    return n;
}

int toon_vis_frames(const char *spec, int *out, int max)
{
    if (!spec || !out || max <= 0) return 0;
    int n = 0;
    const char *p = spec;
    while (*p && n < max) {
        char *end = NULL;
        long v = strtol(p, &end, 10);
        if (end == p) break;
        if (v >= 0 && v <= 0x7fffffffL) {
            int dup = 0;
            for (int i = 0; i < n; ++i) if (out[i] == (int)v) dup = 1;
            if (!dup) out[n++] = (int)v;
        }
        p = end;
        while (*p == ',' || *p == ' ' || *p == '\t') ++p;
    }
    return n;
}

int toon_vis_args(int argc, char **argv, int *k0, int *k1, int *list, int max)
{
    /* FROM ARGV[1], NOT ARGV[3]. The same assumption that put output paths at argv[1] and argv[2] meant a run written
       `./film --from=228 --to=230 out.y4m out.wav` had its range silently ignored: the film rendered start to finish,
       which reads as a hang rather than as a usage error. Flags are matched by name wherever they appear. */
    int n = 0;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] != '-' || argv[i][1] != '-') continue;
        if (!strncmp(argv[i], "--from=", 7)) *k0 = atoi(argv[i] + 7);
        else if (!strncmp(argv[i], "--to=", 5)) *k1 = atoi(argv[i] + 5);
        else if (!strncmp(argv[i], "--frames=", 9)) n = toon_vis_frames(argv[i] + 9, list, max);
    }
    if (n > 0) {
        /* min/max, not first/last: a caller's list need not be sorted, and a range that stopped short of one named
           frame would render a film of samples with a hole in it and say nothing. */
        *k0 = list[0]; *k1 = list[0];
        for (int i = 1; i < n; ++i) {
            if (list[i] < *k0) *k0 = list[i];
            if (list[i] > *k1) *k1 = list[i];
        }
    }
    return n;
}

int toon_vis_wanted(const int *list, int n, int frame)
{
    if (!list) return 1;
    for (int i = 0; i < n; ++i) if (list[i] == frame) return 1;
    return 0;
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
                  u, rq->t0 + u * rq->dur, rq->motion, rq->W, rq->H, rq->ins, 0);
    if (az != 0.0f) {
        float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
        cam[0] = sx + rx0 * cosf(az) - rz0 * sinf(az);
        cam[2] = sz + rx0 * sinf(az) + rz0 * cosf(az);
    }
    Cam tc = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
    cam_roll_apply(&tc, cam_roll_degrees(rq->roll));
    /* THE LADDER THE FRAME WILL APPLY, applied here too (toon_ladder_apply): the probe must derive the shipped
       camera, ladder included, or it optimises for a lens the film never draws. Guarded on the carried flag, not
       the define: the per-film script header never reaches this TU, so TOON_SHOT_WANT is undefined here. */
    if (rq->want_on)
        toon_ladder_apply(&tc, look, rq->ax, rq->az, rq->want, rq->shot->fov_deg, rq->W, rq->H);
    /* THE CAST THE FRAME WILL DRAW, from the loop's own placement rule (toon_cast_place): A on his authored path, B on
       the shot's look point, the offset on the protected body's mark, then the shoulder-width separation. */
    V3 pa, pb;
    toon_cast_place(&pa, &pb, rq->ax, rq->az, rq->bx, rq->bz, u, rq->cx, rq->cz, rq->stand_y,
                    who_off, off_x, off_z, tc.eye.x, tc.eye.z);
    /* THE BODIES THE FRAME WILL DRAW. cast_visibility rasterises the actor's CURRENT mesh, and the solver runs before
       the loop poses the cast for this frame, so an unposed solve measured the previous frame's pose: on ./film10 shot
       2 the sample at u=0.5 read 113849 px after shot 1 had been drawn and 114596 px in a fresh process, which was
       enough to sit either side of 0.90 and flip the chosen angle. The pose is applied here from the shot's own pose
       and the sample's own time, so the measurement does not depend on what was rendered before it. (env is the mouth
       envelope; it is passed as 0 because the mouth moves the silhouette by a few dozen pixels and a fixed value is
       the only one that makes this independent of render order.) */
    toon_actor_pose(rq->actor, rq->pose, rq->t0 + u * rq->dur, 0.0f, rq->motion,
                    sqrtf((rq->bx - rq->ax) * (rq->bx - rq->ax) + (rq->bz - rq->az) * (rq->bz - rq->az)) / (rq->dur > 0.01f ? rq->dur : 0.01f));
    toon_actor_pose(rq->actor_b, rq->pose_b, rq->t0 + u * rq->dur, 0.0f, rq->motion, 0.0f);
    /* THE YAW THE LENS WILL ACTUALLY DRAW -- the loop's policy (toon_stage.c), not the old always-face-the-lens
       rule. Bodies keep their WORLD authored yaw; the lens-relative correction applies only under WU_LENS_YAW=1,
       and WU_FORCE_YAW pins A. The probe used to turn each body to its eye unconditionally, so on an orbited
       solver candidate it measured a frontal body the film never draws: film2 shot 6 read B 0.50 in the probe
       (turned ~69 deg to face the orbited eye) against 0.32 in the frame (authored facing, back three-quarter
       to the orbited lens). Remaining known delta: the ayaw1 head-turn interpolation (toon_stage.c) is not
       carried in rq, so late samples of a turning shot still differ. */
    float wayaw = rq->ayaw, wbyaw = rq->byaw;
    { const char *rel = getenv("WU_LENS_YAW");
      if (rel && rel[0] == '1') {
          wayaw = toon_yaw_to_lens(atan2f(tc.eye.x - pa.x, tc.eye.z - pa.z) + rq->ayaw, tc.eye.x, tc.eye.z, pa.x, pa.z);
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
    toon_actor_draw(rq->actor, probe, &tc, pa, wayaw, 0.0f);
    toon_actor_draw(rq->actor_b, probe, &tc, pb, wbyaw, 0.0f);
    ToonVisBody bd[2];
    toon_vis_measure(probe, &tc, rq->W, rq->H, rq->actor, pa, wayaw, rq->actor_b, pb, wbyaw, bd);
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
    static const float U[RF_SAMPLES] = { 0.0f, 0.5f, 1.0f };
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
    const float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
    cam[0] = sx + rx0 * cosf(az) - rz0 * sinf(az);
    cam[2] = sz + rx0 * sinf(az) + rz0 * cosf(az);
    if (rq->want_on) {   /* the eye the frame ships, ladder included: the bark is asked at THIS eye */
        Cam tc = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
    cam_roll_apply(&tc, cam_roll_degrees(rq->roll));
        toon_ladder_apply(&tc, look, rq->ax, rq->az, rq->want, rq->shot->fov_deg, rq->W, rq->H);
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
    for (int ti = 0; ti < RF_ANGLES; ++ti) {
        int samples = 0, who = -1;
        float tallest = 0.0f, u = 0.0f;
        /* A LENS INSIDE A TREE IS NOT A SHOT. Visibility cannot see this: at THE LAMP HILL frame 836 a trunk covers
           sixty percent of the frame and the subject still "reads" because a cap is showing past its edge, so the
           solver scored the shot clear and kept a camera 0.2 m from the bark. The set is asked instead. */
        if (rq->shot->set == WU_SET_WOODS) {
            float cq[3];
            rf_cam_at(rq, RF_DA[ti], cq);
            const float clr = film_woods_lens_clear(cq[0], cq[2]);
            if (clr < 0.45f) {
                if (getenv("WU_LENSCLR"))
                    fprintf(stderr, "lens clear: %.0f deg skipped, %.2f m from bark\n", (double)(RF_DA[ti] * 57.2958f), (double)clr);
                continue;
            }
        }
        float worst = rf_worst(rq, &probe, RF_DA[ti], 0.0f, 0.0f, 0, &samples, &tallest, &who, &u);
        if (samples == 0) continue;
        if (worst > best_worst) {
            best_worst = worst; best_az = RF_DA[ti]; best_samples = samples; best_who = who; best_u = u;
        }
        /* the first angle that clears at EVERY sample, not the best of five: the authored angle is tried first, so
           a shot that never had a problem keeps the camera the director wrote.
           `u` here is the PHASE within the shot (0.0 / 0.5 / 1.0 from the U table), NOT a screen coordinate. An earlier
           pass read it as the subject's horizontal position and gated the search on it -- that would have changed which
           angle wins on every shot for no reason at all, and it was reverted the moment the table was read. */
        if (worst >= RF_CLEAR) break;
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
            toon_ladder_apply(&tc, look, rq->ax, rq->az, rq->want, rq->shot->fov_deg, rq->W, rq->H);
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
