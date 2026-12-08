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
    if (!m || m->n < 1 || !m->head) return 1.0f;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    int n = 0;
    for (int i = 0; i < m->n; ++i) {
        for (int k = 0; k < 4; ++k) {
            float sx = 0, sy = 0, d = 0;
            /* cam_project takes VIEW space -- its v.z is the depth. Handing it world coordinates returns the far
               sentinel for a body standing 3 m away, and the first version of this function therefore reported a crop
               of 1.00 for a man cut in half. */
            cam_project(c, cam_view(c, m4_point(xf, (*mesh_at(m, i)).v[k])), &sx, &sy, &d);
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
