/* toon_ink — see toon_ink.h. */
#include "toon_ink.h"
#include "../src/wu_ink.h"

#include <math.h>
#include <stdlib.h>

float toon_ink_width(void)
{
    const char *e = getenv("WU_INK");
    return e ? (float)atof(e) : 1.6f;
}

void toon_ink_interior(Frame *f)
{
    const char *se = getenv("WU_INKEDGE");
    const float strength = se ? (float)atof(se) : 0.5f;
    if (!(strength > 0.0f) || !f) return;
    const char *sr = getenv("WU_INKDR");
    const float depth_rel = sr ? (float)atof(sr) : 0.012f;
    /* THE NORMAL TEST IS OFF ON PURPOSE, and it took four renders to conclude that. A skinned quad mesh has a normal
       discontinuity at every seam: at a 0.86 cosine the character got a line down the middle of his chest, at 0.965 the
       line went but so did the arm, and at 0.99 the face grew a crease. The arm's boundary and the chest seam are the same
       size of discontinuity, so no cosine separates them. DEPTH does: the sleeve is in front of the torso by a real
       distance and the chest's two quads are coplanar, so a 1.2% depth test inks the limb and leaves the seam. 0.6% starts
       flooding whole surfaces -- a dark band appeared across the road -- and 2% misses the arm. */
    ink_pass(f, depth_rel, -2.0f, strength);
}
