/* toon_ink — see toon_ink.h. */
#include "toon_ink.h"
#include "../src/wu_ink.h"
#include "../src/wu_cartoon.h"   /* boil_offset: per-drawing seeded jitter */

#include <math.h>
#include <stdlib.h>

#define BOIL_DEFAULT_AMP 0.15f      /* WU_BOIL default: fractional depth-threshold wobble per drawing */
#define BOIL_FLOOR_FRAC 0.7f        /* the wobble may not take depth_rel below this fraction of itself */
#define BOIL_SEED_MULT 104729u      /* shot -> boil seed mixer (prime near 2^17) */

float toon_ink_width(void)
{
    const char *e = getenv("WU_INK");
    return e ? (float)atof(e) : 1.6f;
}

void toon_ink_interior(Frame *f, unsigned drawing, unsigned shot)
{
    const char *se = getenv("WU_INKEDGE");
    const float strength = se ? (float)atof(se) : 0.5f;
    if (!(strength > 0.0f) || !f) return;
    const char *sr = getenv("WU_INKDR");
    float depth_rel = sr ? (float)atof(sr) : 0.012f;
    /* LINE BOIL: hand-drawn lines are redrawn every drawing, so the ink
       threshold wobbles per DRAWING (seeded, deterministic — the same drawing
       renders the same from any --from). Borderline edge pixels flip in and
       out drawing to drawing: the line breathes. Held frames reuse the
       previous buffer, so the boil steps at the drawing rate, never per
       output frame — the wobble keeps the on-twos rhythm instead of hiss.
       WU_BOIL is the fractional wobble (default 0.15); the floor here keeps
       a hostile env from reaching the 0.6% surface-flood regime above. */
    {
        static float boil_amp = -1.0f;
        if (boil_amp < 0.0f) { const char *e = getenv("WU_BOIL"); boil_amp = e ? (float)atof(e) : BOIL_DEFAULT_AMP; }
        if (boil_amp > 0.0f) {
            float w = boil_offset(drawing, shot * BOIL_SEED_MULT + 7u, 1.0f).x;
            float dr = depth_rel * (1.0f + boil_amp * w);
            float floor_dr = depth_rel * BOIL_FLOOR_FRAC;
            depth_rel = dr < floor_dr ? floor_dr : dr;
        }
    }
    /* THE NORMAL TEST IS OFF ON PURPOSE, and it took four renders to conclude that. A skinned quad mesh has a normal
       discontinuity at every seam: at a 0.86 cosine the character got a line down the middle of his chest, at 0.965 the
       line went but so did the arm, and at 0.99 the face grew a crease. The arm's boundary and the chest seam are the same
       size of discontinuity, so no cosine separates them. DEPTH does: the sleeve is in front of the torso by a real
       distance and the chest's two quads are coplanar, so a 1.2% depth test inks the limb and leaves the seam. 0.6% starts
       flooding whole surfaces -- a dark band appeared across the road -- and 2% misses the arm. */
    ink_pass(f, depth_rel, -2.0f, strength);
}
