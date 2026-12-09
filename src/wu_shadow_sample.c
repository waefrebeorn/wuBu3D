/* wu_shadow_sample - the shadow-map sampler, split out of wu_shade.c when that file passed the
   600-line size gate (the house split pattern, cf. toon_solve out of toon_vis). The arithmetic is
   unchanged byte for byte; only the translation unit moved. shadow_at_n_core is extern here because
   shade_pixel (wu_shade.c) inlines around it under WU_SHADOW_EARLY. */
#define _POSIX_C_SOURCE 200809L
#include "wu_shade.h"
#include <math.h>
#if defined(__SSE__)
#include <xmmintrin.h>
#define SHADOW_VEC_SSE 1
#else
#define SHADOW_VEC_SSE 0
#endif
#ifndef WU_SHADOW_EARLY
#define WU_SHADOW_EARLY 1
#endif
#ifndef WU_SHADOW_VEC
#define WU_SHADOW_VEC 1
#endif

/* Shadow lookup. One tap is a hard threshold: the nearest texel either passes the depth test or
   fails it, so the silhouette is a stair-stepped binary boundary. 3x3 PCF averages that same test
   over the neighbouring texels, which turns the step into a three-level ramp: the shadow keeps its
   footprint, only the pixels on the silhouette change. taps <= 1 is the old single tap, bit for bit;
   spacing is the tap pitch in texels, 1.0 = the immediate neighbours. */
static inline float shadow_taps_core(Frame *f, V3 p, int taps, float spacing)
{
    /* item 13: one count per entry, before the early-out, so a caller can tell "the sampler was never entered"
       from "the sampler was entered and returned 1.0f". The suite's no-map check demands zero of these; the
       WU_SHADOW_EARLY=0 build reports one per pixel instead. */
    if (g_shade_count) g_shade_ops[SHADE_OP_SHADOW]++;
    if (!f->shadow.smap) return 1.0f;
    const float *m = f->shadow.mat;
    float x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    float y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    float z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
    if (z <= 0.05f) return 1.0f;
    float su = (x / (z * f->shadow.tan) * 0.5f + 0.5f) * f->shadow.ssize;
    float sv = (0.5f - y / (z * f->shadow.tan) * 0.5f) * f->shadow.ssize;
    if (taps <= 1) {
        int ix = (int)su, iy = (int)sv;
        if (ix < 0 || iy < 0 || ix >= f->shadow.ssize || iy >= f->shadow.ssize) return 1.0f;
        return (f->shadow.smap[iy * f->shadow.ssize + ix] + f->shadow.bias > z) ? 1.0f : 0.0f;
    }
    /* PCSS-lite: a light with a radius casts a penumbra whose width grows with the blocker's distance from the
       receiver. Find the nearest blocker in a small search, then widen the tap spacing to match. With radius 0 the
       old single-spacing path runs and every earlier render is bit-identical — the search is skipped entirely. */
    float spacing_used = spacing;
    if (f->shadow_radius > 0.0f) {
        float zmin = z;
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) {
                int ix = (int)su + dx, iy = (int)sv + dy;
                if (ix < 0 || iy < 0 || ix >= f->shadow.ssize || iy >= f->shadow.ssize) continue;
                float d = f->shadow.smap[iy * f->shadow.ssize + ix];
                if (d < zmin) zmin = d;                 /* nearest blocker along the receiver's ray */
            }
        float gap = z - zmin;
        if (gap > 0.0f) {
            /* width in texels = (gap / zmin) · radius, projected through the light's frustum */
            float w = (gap / (zmin > 0.05f ? zmin : 0.05f)) * f->shadow_radius / (z * f->shadow.tan) * f->shadow.ssize;
            spacing_used = w < 1.0f ? 1.0f : (w > 6.0f ? 6.0f : w);
        }
    }
    /* the receiver depth is the same for every tap; only the stored depth changes */
    /* the bias must scale with the FILTER WIDTH: a tap six texels away sits over a different piece of surface,
       so a constant bias sized for one texel fails there and the surface shadows itself — which is what turned
       the box faces into a screen-door dither the moment the radius widened the taps. spacing 1 (the old path,
       and radius 0) leaves the bias exactly as it was. It is loop-invariant, so it is computed once. */
    float bias_eff = f->shadow_radius > 0.0f ? f->shadow.bias * spacing_used : f->shadow.bias;
    /* Item 14. At spacing_used == 1.0f — radius 0 exactly, and every penumbra narrow enough to clamp — the 3x3
       block is three contiguous runs of three floats, and the nine taps were costing 13.7 ns/px against 4.8 for
       three 16-byte loads: the price was nine loads with a data-dependent branch each, not the light-space rows
       the item suspected. The rows cannot be shared: the wrapper's `z` is measured at the UN-offset point (it
       sizes the normal offset) and the sampler's at the offset point, so they are two different values and
       feeding one to the other would move every edge pixel. tools/shadowab.c prices all of this; what is left
       to make fast here is the tap loop.

       The three indices on each axis are computed with the SAME expression the scalar loop uses.
       (int)(su + dx) is NOT always (int)su + dx: at su = 0.99999994f, su + 1.0f rounds to 2.0f and truncates
       to 2, while (int)su + 1 is 1. GCC emits the shifted form for the loop already, but this code is not
       allowed to depend on that, so the contiguous case is detected rather than assumed. */
    if (spacing_used == 1.0f) {
        int S = f->shadow.ssize;
        int ix0 = (int)(su + -1.0f), ix1 = (int)(su + 0.0f), ix2 = (int)(su + 1.0f);
        int iy0 = (int)(sv + -1.0f), iy1 = (int)(sv + 0.0f), iy2 = (int)(sv + 1.0f);
        if (S > 0 && ix2 - ix0 == 2 && iy2 - iy0 == 2 && ix1 == ix0 + 1 && iy1 == iy0 + 1) {
#if WU_SHADOW_VEC && defined(__SSE__)
            /* interior: each row's three taps are inside one 16-byte load, and the fourth lane read past the
               block is still inside the map. Ordered compare, add and sum exactly as the loop does them. */
            if (ix0 >= 1 && ix2 <= S - 2 && iy0 >= 1 && iy2 <= S - 2) {
                if (g_shade_count) g_shade_ops[SHADE_OP_SHADOW_VEC]++;
                __m128 zz = _mm_set1_ps(z), bb = _mm_set1_ps(bias_eff);
                const float *base = f->shadow.smap + iy0 * S + ix0;
                int lit = 0;
                for (int d = 0; d < 3; ++d) {
                    __m128 v = _mm_loadu_ps(base + d * S);
                    unsigned m = (unsigned)_mm_movemask_ps(_mm_cmpgt_ps(_mm_add_ps(v, bb), zz));
                    lit += (int)(m & 1u) + (int)((m >> 1) & 1u) + (int)((m >> 2) & 1u);
                }
                return (float)lit / 9.0f;
            }
#endif
            /* border: clip the block once instead of testing nine taps; off the map is lit, so the taps that
               fell outside are counted up front and the rest of the block is walked without a bounds branch. */
            int x0 = ix0 < 0 ? 0 : ix0;
            int y0 = iy0 < 0 ? 0 : iy0;
            int x1 = ix2 > S - 1 ? S - 1 : ix2;
            int y1 = iy2 > S - 1 ? S - 1 : iy2;
            int inb = (x1 >= x0 && y1 >= y0) ? (x1 - x0 + 1) * (y1 - y0 + 1) : 0;
            int lit = 9 - inb;
            for (int iy = y0; iy <= y1; ++iy)
                for (int ix = x0; ix <= x1; ++ix)
                    if (f->shadow.smap[iy * S + ix] + bias_eff > z) lit++;
            return (float)lit / 9.0f;
        }
        /* not three consecutive columns (a rounded su can jump by two): the scalar loop below is exact for it. */
    }
    int lit = 0, n = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int ix = (int)(su + (float)dx * spacing_used);
            int iy = (int)(sv + (float)dy * spacing_used);
            n++;
            /* off the map is lit, matching the single tap's edge behaviour */
            if (ix < 0 || iy < 0 || ix >= f->shadow.ssize || iy >= f->shadow.ssize) { lit++; continue; }
            if (f->shadow.smap[iy * f->shadow.ssize + ix] + bias_eff > z) lit++;
        }
    return (float)lit / (float)n;
}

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

/* The shader's own entry: the normal offset and the tap step inline, so a shadowed pixel is not a call into a
   module-sized function whose register saves and reloads the body then has to pay for. Same arithmetic. */
float shadow_at_n_core(Frame *f, V3 p, V3 n)
{
    return shadow_at_n_taps(f, p, n, f->shadow.pcf, f->shadow.pcf_texels);
}

/* Forwards to the same inline the shader uses, rather than carrying a second copy of the body: dupcheck caught these two
   as identical, and a duplicate implementation of the shadow lookup is exactly the kind that drifts apart silently. */
float shadow_at_n(Frame *f, V3 p, V3 n) { return shadow_at_n_core(f, p, n); }

float shadow_at(Frame *f, V3 p) { return shadow_at_taps(f, p, f->shadow.pcf, f->shadow.pcf_texels); }
