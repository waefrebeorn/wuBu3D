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

/* A mask that does not land on the drawn body is a phantom. 0.90 leaves room for antialiased edges and the
   millimetre-scale difference between two draw paths into one depth buffer; the observed failures sit at 0.61
   and 0.01, so the threshold is nowhere near either cluster. */
#define TOON_VIS_FIT_FLOOR 0.90f

static float fit_fraction(long fit, long seen)
{
    return seen > 0 ? (float)fit / (float)seen : 0.0f;
}

/* One measured body. */
typedef struct {
    long seen, hidden, below, fit;
    float fh;
    int   ok;
    char  who;
} VisBody;

static float body_fit(const VisBody *v) { return fit_fraction(v->fit, v->seen); }

int toon_vis_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                    Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw)
{
    VisBody bd[2];
    memset(bd, 0, sizeof bd);
    bd[0].who = 'A';
    bd[1].who = 'B';

    bd[0].ok = A->c && cast_visibility(A->c, c, W, H, pa, ayaw, f, &bd[0].seen, &bd[0].hidden,
                                       &bd[0].below, &bd[0].fit, &bd[0].fh);
    /* A reading that covers every pixel is not a body, it is a degenerate mesh. Anything claiming more than 95% of
       the frame is rejected rather than believed. */
    bd[1].ok = B->c && cast_visibility(B->c, c, W, H, pb, byaw, f, &bd[1].seen, &bd[1].hidden,
                                       &bd[1].below, &bd[1].fit, &bd[1].fh) &&
               (bd[1].seen + bd[1].hidden) < (long)(0.95 * (double)(W * H));

    /* THE LARGER BODY COUNTS, because a two-pixel speck of B scores 1.00 and would outrank a properly framed A --
       but SIZE IS NOT THE ONLY VOTE ANY MORE. A shot that stages B somewhere the lens never drew him produces a mask
       that lands on the scenery: film2 shot 2 read "actor B: MASK IS NOT THE DRAWN BODY (fit 0.65)" on every frame
       while A stood in the middle of the same frame with a mask that fitted, and the report threw the frame away
       rather than measure the body that was there. Fit is a VETO on a body, not on the frame: the larger body is
       taken when it fits, the smaller one when only it fits, and the frame is only unmeasurable when neither does. */
    int pick = (bd[1].ok && (bd[1].seen + bd[1].hidden) > (bd[0].seen + bd[0].hidden)) ? 1 : 0;
    int other = 1 - pick;
    if ((!bd[pick].ok || (bd[pick].seen + bd[pick].hidden) == 0 || body_fit(&bd[pick]) < TOON_VIS_FIT_FLOOR) &&
        bd[other].ok && (bd[other].seen + bd[other].hidden) > 0)
        pick = other;

    VisBody *v = &bd[pick];
    if (!v->ok || (v->seen + v->hidden) == 0) {
        /* A shot that shows nobody is a defect, and the line names the shot so a reader can look at it. */
        fprintf(stderr, "vis frame %u shot %d: SUBJECT NOT IN FRAME\n", id.frame, id.shot);
        return 0;
    }

    float fitf = body_fit(v);
    if (fitf < TOON_VIS_FIT_FLOOR) {
        /* THE NUMBER WOULD BE A LIE, so it is not printed as one: a mask drawn at the wrong yaw, or from an actor who
           had not been drawn yet, compared against a depth buffer that therefore contained nobody. */
        fprintf(stderr, "vis frame %u shot %d actor %c: MASK IS NOT THE DRAWN BODY "
                        "(fit %.2f of %ld unoccluded px) -- measurement discarded\n",
                id.frame, id.shot, v->who, (double)fitf, v->seen);
        return 0;
    }

    float vis = (float)v->seen / (float)(v->seen + v->hidden);
    fprintf(stderr, "vis frame %u shot %d actor %c: %.2f visible (%ld/%ld) height %.2f, hidden %ld, "
                    "%ld of it below midline, mask fit %.2f\n",
            id.frame, id.shot, v->who, (double)vis, v->seen, v->seen + v->hidden, (double)v->fh, v->hidden, v->below,
            (double)fitf);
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
    int n = 0;
    for (int i = 3; i < argc; ++i) {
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

/* One candidate rendered and measured: the set at sample u, seen from the authored lens orbited by `az` and looked
   at by a subject standing at the interpolated mark plus (off_x, off_z). Returns 0 when the cast drew nothing. */
static int rf_measure(const ToonReframeReq *rq, Frame *probe, float u, float az, float off_x, float off_z,
                      float *vis, float *frac_h)
{
    float sx = 0.5f * (rq->ax + rq->bx), sz = 0.5f * (rq->az + rq->bz);
    float cam[3] = { rq->shot->cam[0], rq->shot->cam[1], rq->shot->cam[2] };
    float look[3] = { rq->shot->look[0], rq->shot->look[1], rq->shot->look[2] };
    /* THE SAME CAMERA THE LOOP DRAWS, guards and all. Deriving it from the authored values here (the first version of
       this fix) measured a lens 30 cm further out than the film's: the render's derived-framing step had pulled in, the
       solver's had not, so a shot "cleared at 1.00" rendered as SUBJECT NOT IN FRAME. */
    toon_shot_cam(cam, look, sx, sz, rq->cx, rq->cz, rq->shot->fov_deg, rq->shot->set,
                  u, rq->t0 + u * rq->dur, rq->motion, rq->W, rq->H, 0);
    if (az != 0.0f) {
        float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
        cam[0] = sx + rx0 * cosf(az) - rz0 * sinf(az);
        cam[2] = sz + rx0 * sinf(az) + rz0 * cosf(az);
    }
    Cam tc = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), rq->shot->fov_deg, rq->W, rq->H);
    V3 mark = v3(rq->ax + (rq->bx - rq->ax) * u + off_x, rq->stand_y, rq->az + (rq->bz - rq->az) * u + off_z);
    /* THE BODY THE FRAME WILL DRAW. cast_visibility rasterises the actor's CURRENT mesh, and the solver runs before
       the loop poses the cast for this frame, so an unposed solve measured the previous frame's pose: on ./film10 shot
       2 the sample at u=0.5 read 113849 px after shot 1 had been drawn and 114596 px in a fresh process, which was
       enough to sit either side of 0.90 and flip the chosen angle. The pose is applied here from the shot's own pose
       and the sample's own time, so the measurement does not depend on what was rendered before it. (env is the mouth
       envelope; it is passed as 0 because the mouth moves the silhouette by a few dozen pixels and a fixed value is
       the only one that makes this independent of render order.) */
    toon_actor_pose(rq->actor, rq->pose, rq->t0 + u * rq->dur, 0.0f, rq->motion);
    /* the yaw the lens will actually draw: turned to the eye when the authored facing points away from it */
    float wyaw = toon_yaw_to_lens(rq->ayaw, tc.eye.x, tc.eye.z, mark.x, mark.z);
    frame_clear(probe, 0, 0, 0);
    film_build_set(probe, &tc, rq->shot, (FilmSets *)rq->sets, u * rq->dur, rq->dur, rq->glow_gain, NULL, mark,
                   rq->night);
    long seen = 0, hid = 0, below = 0, fit = 0;
    float fh = 0.0f;
    int okv = cast_visibility(rq->actor->c, &tc, rq->W, rq->H, mark, wyaw, probe, &seen, &hid, &below, &fit, &fh);
    if (getenv("WU_RF_DEBUG"))
        fprintf(stderr, "rf shot %d u %.2f az %+3.0f off %.1f/%.1f eye %.2f,%.2f,%.2f mark %.2f,%.2f seen %ld hid %ld ok %d\n",
                rq->index, (double)u, (double)(az * 57.2958f), (double)off_x, (double)off_z,
                (double)tc.eye.x, (double)tc.eye.y, (double)tc.eye.z, (double)mark.x, (double)mark.z,
                seen, hid, okv);
    if (!okv) return 0;
    if (seen + hid <= 0) return 0;
    *vis = (float)seen / (float)(seen + hid);
    *frac_h = fh;
    return 1;
}

/* The worst sample of one candidate over the shot. `ok` reports whether every sample measured at all -- a shot
   whose cast draws nothing anywhere is not scored, it is refused. */
static float rf_worst(const ToonReframeReq *rq, Frame *probe, float az, float off_x, float off_z,
                      int *samples, float *tallest)
{
    static const float U[RF_SAMPLES] = { 0.0f, 0.5f, 1.0f };
    float worst = 1.0f;
    *samples = 0;
    *tallest = 0.0f;
    for (int si = 0; si < RF_SAMPLES; ++si) {
        float vis = 0.0f, fh = 0.0f;
        /* A SAMPLE WHERE THE CAST DRAWS NOTHING IS A ZERO, NOT A SKIP. Skipping it was the same mistake the gate made
           in item 28: the candidates whose worst sample was unmeasurable looked like the best candidates. On ./film10
           shot 2 the -25 degree candidate lost the subject entirely at u=0 and was scored 1.00 on the two samples that
           did measure, so it won the search and shipped a frame reading SUBJECT NOT IN FRAME. */
        if (!rf_measure(rq, probe, U[si], az, off_x, off_z, &vis, &fh)) { (*samples)++; worst = 0.0f; continue; }
        (*samples)++;
        if (vis < worst) worst = vis;
        if (fh > *tallest) *tallest = fh;
    }
    return worst;
}

int toon_reframe_solve(const ToonReframeReq *rq, ToonReframe *out)
{
    if (!rq || !out || !rq->shot || !rq->sets || !rq->actor || !rq->actor->c) return 0;
    memset(out, 0, sizeof *out);
    Frame probe;
    if (!frame_alloc(&probe, rq->W, rq->H, 1)) return 0;

    float best_worst = -1.0f, best_az = 0.0f;
    int best_samples = 0;
    for (int ti = 0; ti < RF_ANGLES; ++ti) {
        int samples = 0;
        float tallest = 0.0f;
        float worst = rf_worst(rq, &probe, RF_DA[ti], 0.0f, 0.0f, &samples, &tallest);
        if (samples == 0) continue;
        if (worst > best_worst) { best_worst = worst; best_az = RF_DA[ti]; best_samples = samples; }
        /* the first angle that clears at EVERY sample, not the best of five: the authored angle is tried first, so
           a shot that never had a problem keeps the camera the director wrote */
        if (worst >= RF_CLEAR) break;
    }
    if (best_worst < 0.0f) { frame_release(&probe); return 0; }

    /* STANDING ROOM. No angle cleared it and the row carried no mark of its own: walk the mark toward the lens in
       half-metre steps, measured at all three samples, and take the first spot the lens can see up to 95% of height.
       An authored mark is never moved. */
    float off_x = 0.0f, off_z = 0.0f;
    int room = 0, samples = best_samples;
    /* HOW FAR THE MARK MAY MOVE. A placeholder mark is not a staging choice, it is a missing value, so it may walk up
       to 3.5 m; an AUTHORED mark is the director's staging and moves at most 1.5 m, and only when no angle clears the
       shot at all. Item 29 refused to touch an authored mark outright, and the price of that rule is now measured: two
       of the fleet's 67 shots (why 2 and why 13) hide their subject for their whole length at every angle, and a shot
       nobody can see is not a staging choice either. */
    const int room_steps = rq->placeholder ? 7 : 3;
    if (best_worst < RF_CLEAR) {
        float sx = 0.5f * (rq->ax + rq->bx), sz = 0.5f * (rq->az + rq->bz);
        float cam[3] = { rq->shot->cam[0], rq->shot->cam[1], rq->shot->cam[2] };
        float look[3] = { rq->shot->look[0], rq->shot->look[1], rq->shot->look[2] };
        toon_shot_cam(cam, look, sx, sz, rq->cx, rq->cz, rq->shot->fov_deg, rq->shot->set,
                      0.5f, rq->t0 + 0.5f * rq->dur, rq->motion, rq->W, rq->H, 0);
        float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
        float ex = sx + rx0 * cosf(best_az) - rz0 * sinf(best_az);
        float ez = sz + rx0 * sinf(best_az) + rz0 * cosf(best_az);
        float mx = 0.5f * (rq->ax + rq->bx), mz = 0.5f * (rq->az + rq->bz);
        float dx = ex - mx, dz = ez - mz, dl = sqrtf(dx * dx + dz * dz);
        if (dl > 0.1f) {
            dx /= dl; dz /= dl;
            for (int si = 1; si <= room_steps; ++si) {
                float ox = dx * 0.5f * (float)si, oz = dz * 0.5f * (float)si;
                float tallest = 0.0f;
                int s2 = 0;
                float worst = rf_worst(rq, &probe, best_az, ox, oz, &s2, &tallest);
                if (s2 == 0) continue;
                if (worst >= RF_CLEAR && tallest <= RF_TALL) {
                    off_x = ox; off_z = oz; room = si;
                    best_worst = worst; samples = s2;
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
    return 1;
}
