/* wu_shade — module of the wu3d engine (ranges [(886, 915), (919, 993), (1124, 1145)] of the former single TU). */
#ifndef WU_WU_SHADE_H
#define WU_WU_SHADE_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"



void exp_lut_init(void);
float fast_exp_neg(float);
float shadow_at_taps(Frame *, V3 , int , float);
float shadow_at(Frame *, V3);
/* Receiver offset along its own normal, in shadow texels. See shadow_at_n(). */
#define SHADOW_NORMAL_OFFSET 1.5f
float shadow_at_n(Frame *, V3 , V3);
/* shadow_at_n_core is a static inline below (after the op counters it increments): shade_pixel must
   inline it, like it inlines the fog core -- an extern call chain cost two out-of-line calls per pixel. */
float shadow_at_n_taps(Frame *, V3 , V3 , int , float);
void shade_pixel(Frame *, Cam *, V3 , V3 , const uint8_t col[3], float , float o[3]);

/* The rim's reciprocal length: 1/sqrtf without the division. Accurate to 1 ulp after its Newton step, so the
   quantised image does not move; the counters let the suite prove which instructions the rim path issues
   (g_shade_count == 0 leaves one not-taken branch per pixel, which is what the shipped build runs). */
float shade_rsqrt(float x);
int shade_rim_divfree(void);
/* Only the rim's reciprocal length is counted — not the light loop's square roots or its divisions. The counters
   say what one named operation issued, which is the claim the suite gates. */
enum { SHADE_OP_RIM_SQRT = 0, SHADE_OP_RIM_DIV = 1, SHADE_OP_RIM_RSQRT = 2,
       /* item 12: what the fog path ran — core entries, table-ready checks, public-entry calls */
       SHADE_OP_FOG_CORE = 3, SHADE_OP_FOG_READY = 4, SHADE_OP_FOG_PUBLIC = 5,
       /* item 13: entries into the shadow sampler. A frame with no shadow map must issue none. */
       SHADE_OP_SHADOW = 6,
       /* item 14: 3x3 lookups that took the three-contiguous-loads path (interior pixels only). */
       SHADE_OP_SHADOW_VEC = 7, SHADE_OP_N = 8 };
extern unsigned long g_shade_ops[SHADE_OP_N];
extern int g_shade_count;

/* --- shadow tap core, header-inline (moved verbatim from wu_shadow_sample.c): shade_pixel calls
   shadow_at_n_core per pixel; as an extern it was two out-of-line calls (core -> taps wrapper) around
   an inlined body, and the in-tree shadowab measured that call shape at 7.6 ns/px against 4.7 for the
   inlined step. Same arithmetic, same order -- only the call is gone. The .c wrappers still call it. --- */
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
#ifndef WU_SHADOW_VEC
#define WU_SHADOW_VEC 1
#endif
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

static inline float shadow_at_n_core(Frame *f, V3 p, V3 n)
{
    if (f->shadow.smap && f->shadow.ssize > 0) {
        const float *m = f->shadow.mat;
        float z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
        if (z > 0.05f) {
            float texel_world = 2.0f * z * f->shadow.tan / (float)f->shadow.ssize;
            p = vadd(p, vmul(n, texel_world * SHADOW_NORMAL_OFFSET));
        }
    }
    return shadow_taps_core(f, p, f->shadow.pcf, f->shadow.pcf_texels);
}
void shade_pass(Frame *, Cam *);
/* The fog lookup with the table known ready, and whether this build's per-pixel fog uses it. */
float shade_exp_neg_core(float t);
int shade_fog_inline(void);
/* Whether this build's shade_pixel skips the sampler on a frame that has no shadow map (the WU_SHADOW_EARLY=0
   negative-control build answers 0). */
int shade_shadow_early(void);
/* Whether this build's 3x3 block takes the contiguous-load path (item 14), for the suite's negative control. */
int shade_shadow_vec(void);

/* --- material terms, ingested from legacy/shade.c ------------------------------------------------
   The legacy bound these as globals (g_sss, g_fogd) because its rasteriser had no parameter path. Globals
   for per-material state are exactly what a second module re-reading them gets wrong, so here each one is a
   pure function of its inputs. */

/* Wrapped lambert: light bleeds past the terminator by k (0 = plain lambert, 0.5 = greasy skin,
   0.95 = wax). A face and a painted box differ by this term and almost nothing else. */
float shade_wrap(float ndl, float k);

/* Back-lit transmission: the tinted term that makes an ear glow when the sun is behind it. Zero unless the
   surface is actually turned away from the light. */
V3 shade_sss_tint(float ndl, float k, V3 tint);

/* Exponential distance fog with an optional height falloff. Returns 0..1, the fraction of fog colour to
   mix in. Height falloff > 0 thins the fog as y rises, which is what makes valleys read as valleys. */
float shade_fog_amount(float depth, float density, float height_falloff, float y);

#endif /* WU_WU_SHADE_H */

/* RIM TERM, OFF BY DEFAULT AND OFF IN FACT. It was disabled by multiplying it by zero in wu_shade.c, which left the dot
   products and the rsqrt being computed for a value that was then thrown away, and left the suite's rim assertions failing
   against a build that could never satisfy them. A compile-time switch is the honest form: the shipped build pays nothing and
   a measurement that wants the term back turns it on. 0.18 is the gain it was measured at; it is not the current value
   because the term is off. */
#ifndef WU_RIM
#define WU_RIM 0
#endif
