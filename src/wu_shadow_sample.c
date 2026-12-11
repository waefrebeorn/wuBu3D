/* wu_shadow_sample - the shadow-map sampler, split out of wu_shade.c when that file passed the
   600-line size gate (the house split pattern, cf. toon_solve out of toon_vis). The arithmetic is
   unchanged byte for byte; only the translation unit moved. shadow_at_n_core is extern here because
   shade_pixel (wu_shade.c) inlines around it under WU_SHADOW_EARLY. */
#define _POSIX_C_SOURCE 200809L
#include "wu_shade.h"
#include <math.h>
/* The tap core and its SSE/WU_SHADOW_VEC guards moved into wu_shade.h with the inline (single copy). */

/* Shadow lookup. One tap is a hard threshold: the nearest texel either passes the depth test or
   fails it, so the silhouette is a stair-stepped binary boundary. 3x3 PCF averages that same test
   over the neighbouring texels, which turns the step into a three-level ramp: the shadow keeps its
   footprint, only the pixels on the silhouette change. taps <= 1 is the old single tap, bit for bit;
   spacing is the tap pitch in texels, 1.0 = the immediate neighbours. */
/* The public entry: the core, out-of-line for every caller outside the shader. The shader itself calls the
   core inline — the call cost 7.6 ns/px around a 4.7 ns tap step (tools/shadowab.c, prolsimd vs the call). */
float shadow_at_taps(Frame *f, V3 p, int taps, float spacing)
{
    return shadow_taps_core(f, p, taps, spacing);
}

/* Normal-offset bias.
   A depth bias is measured along the LIGHT's axis, so it is only the right size for a surface perpendicular to that axis.
   On a face that is nearly edge-on to the light, the depth across one shadow texel changes by `texel_world · tan(angle)`,
   which no constant can cover — the face shadows itself in a lattice of dark spots, one per texel, which is exactly what
   the box faces showed and what reads at a glance as dirt or a texture.
   Pushing the RECEIVER along its own normal by about one texel removes the ambiguity instead of out-bidding it: the
   sample then lands on the surface the depth actually stored. The old `shadow_at` stays as a zero-offset wrapper so every
   caller and test written before this keeps its exact result. */
float shadow_at_n_taps(Frame *f, V3 p, V3 n, int taps, float spacing)
{
    if (f->shadow.smap && f->shadow.ssize > 0) {
        const float *m = f->shadow.mat;
        float z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
        if (z > 0.05f) {
            float texel_world = 2.0f * z * f->shadow.tan / (float)f->shadow.ssize;
            p = vadd(p, vmul(n, texel_world * SHADOW_NORMAL_OFFSET));
        }
    }
    return shadow_taps_core(f, p, taps, spacing);
}

/* shadow_at_n_core lives in wu_shade.h now (static inline); the wrappers below call the same body. */

/* Forwards to the same inline the shader uses, rather than carrying a second copy of the body: dupcheck caught these two
   as identical, and a duplicate implementation of the shadow lookup is exactly the kind that drifts apart silently. */
float shadow_at_n(Frame *f, V3 p, V3 n) { return shadow_at_n_core(f, p, n); }

float shadow_at(Frame *f, V3 p) { return shadow_at_taps(f, p, f->shadow.pcf, f->shadow.pcf_texels); }
