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

/* A mask that does not land on the drawn body is a phantom. 0.90 leaves room for antialiased edges and the
   millimetre-scale difference between two draw paths into one depth buffer; the observed failures sit at 0.61
   and 0.01, so the threshold is nowhere near either cluster. */
#define TOON_VIS_FIT_FLOOR 0.90f

static float fit_fraction(long fit, long seen)
{
    return seen > 0 ? (float)fit / (float)seen : 0.0f;
}

int toon_vis_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                    Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw)
{
    long seen = 0, hidden = 0, below = 0, fit = 0;
    float fh = 0.0f;
    int got = 0;
    char who = 'A';
    long s2 = 0, h2 = 0, b2 = 0, f2 = 0;
    float fh2 = 0.0f;

    if (A->c && cast_visibility(A->c, c, W, H, pa, ayaw, f, &seen, &hidden, &below, &fit, &fh)) got = 1;
    /* A reading that covers every pixel is not a body, it is a degenerate mesh (B's cast is not built for every
       shot). Anything claiming more than 95% of the frame is rejected rather than believed. */
    if (B->c && cast_visibility(B->c, c, W, H, pb, byaw, f, &s2, &h2, &b2, &f2, &fh2) &&
        (s2 + h2) < (long)(0.95 * (double)(W * H))) {
        if ((s2 + h2) > (seen + hidden)) {
            seen = s2; hidden = h2; below = b2; fit = f2; fh = fh2; got = 1; who = 'B';
        }
    }

    if (!got || (seen + hidden) == 0) {
        /* A shot that shows nobody is a defect, and the line names the shot so a reader can look at it. */
        fprintf(stderr, "vis frame %u shot %d: SUBJECT NOT IN FRAME\n", id.frame, id.shot);
        return 0;
    }

    float fitf = fit_fraction(fit, seen);
    if (fitf < TOON_VIS_FIT_FLOOR) {
        /* THE NUMBER WOULD BE A LIE, so it is not printed as one. This is the case a gate kept passing: a mask
           drawn at the wrong yaw, or from an actor who had not been drawn yet, compared against a depth buffer
           that therefore contained nobody -- 1.00 visible with nothing hidden, by construction. */
        fprintf(stderr, "vis frame %u shot %d actor %c: MASK IS NOT THE DRAWN BODY "
                        "(fit %.2f of %ld unoccluded px) -- measurement discarded\n",
                id.frame, id.shot, who, (double)fitf, seen);
        return 0;
    }

    float vis = (float)seen / (float)(seen + hidden);
    fprintf(stderr, "vis frame %u shot %d actor %c: %.2f visible (%ld/%ld) height %.2f, hidden %ld, "
                    "%ld of it below midline, mask fit %.2f\n",
            id.frame, id.shot, who, (double)vis, seen, seen + hidden, (double)fh, hidden, below,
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
