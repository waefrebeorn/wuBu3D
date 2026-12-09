/* wu_shade implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_f16.h"
#include "wu_raster.h"   /* wu_rcp / wu_rsqrt: the shader is the hot half of the frame now */
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include "wu_shade.h"
#include "wu_brdf.h"      /* brdf_ggx_d / brdf_fresnel: the specular lobe, from the module that already had them */
#include <string.h>
#include <time.h>
#if defined(__SSE__)
#include <xmmintrin.h>
#define SHADOW_VEC_SSE 1
#else
#define SHADOW_VEC_SSE 0
#endif

/* Does the rim's reciprocal length use the div-free instruction on this target? One definition, because the negative
   control for the suite's op-count gate flips exactly this: while these were two separate #if defined(__SSE__)
   blocks, forcing the old path left shade_rim_divfree() still answering 1 and the test believed it. A question about
   which code is compiled has to be answered by the same condition that compiles it. */
#if defined(__SSE__)
#define WU_RIM_DIVFREE 1
#else
#define WU_RIM_DIVFREE 0
#endif

/* Shade constants (values unchanged): the fog exp table's size/scale/range (init and
   lookup must agree or the fog curve shifts) and the 0..255 channel maximum. */
#define SHADE_EXP_N      256     /* exp LUT intervals (257 entries over [0,8]) */
#define SHADE_EXP_SCALE  32.0f   /* LUT entries per unit t */
#define SHADE_EXP_RANGE  8.0f    /* LUT covers t in [0, SHADE_EXP_RANGE] */
#define SHADE_CHMAX      255.0f  /* 8-bit channel maximum (rim/fog/hdr scale) */
#define SHADE_CH         3       /* RGB stride in the shading writeback */
#define SHADE_EPS_SQ   1e-12f /* squared-length guards (rsqrt inputs) */
#define SHADE_EPS_DEN  1e-6f /* GGX denominator guard */

/* Does a fogged pixel run the inline exp core, or call the public entry twice (the pre-item-12 shape)? The shipped
   build is 1; 0 is the suite's negative control, because a gate about what the hot path skips has to be able to
   fail — a build with the old fog block must report the old counts. */
#ifndef WU_FOG_INLINE
#define WU_FOG_INLINE 1
#endif

/* Item 13: does a pixel in a frame with no shadow map skip the sampler, or walk into it to be told 1.0f?
   Shipped build 1; WU_SHADOW_EARLY=0 is the suite's negative control (`make shadowctl`), because a gate about
   what the hot path skips has to be able to fail. */
#ifndef WU_SHADOW_EARLY
#define WU_SHADOW_EARLY 1
#endif

/* Item 14: does the 3x3 PCF block take the three-contiguous-loads path, or the nine scalar taps?
   Shipped build 1; WU_SHADOW_VEC=0 (`make vecctl`) is the negative control — a gate about which path ran
   has to be able to report the other one. */
#ifndef WU_SHADOW_VEC
#define WU_SHADOW_VEC 1
#endif


/* exp(-t) for fog, from a 257-entry table over [0,8]. expf costs ~30 cycles and the shade pass calls
   it twice per pixel; the table costs two loads and a lerp. Error under 1e-4, and because both pipelines
   use this one function the A/B check still demands a bit-identical image. */
float g_exp_lut[SHADE_EXP_N + 1];
int g_exp_lut_ready;

/* noinline + cold: this runs once per process, and inlined into shade_pixel it put a 257-iteration expf loop
   inside the shader's hot body (the disassembly of the shipped build showed a PLT call to expf inside shade_pixel,
   reachable only from that cold path). The hot path should hold a load, a test and — once — a call to elsewhere. */
__attribute__((noinline, cold)) void exp_lut_init(void)
{
    if (g_exp_lut_ready) return;
    for (int i = 0; i <= SHADE_EXP_N; ++i) g_exp_lut[i] = expf(-(float)i / SHADE_EXP_SCALE);
    g_exp_lut_ready = 1;
}

/* The lookup with the table known built. Item 12: a fogged pixel needs this arithmetic, not the question
   "has anything initialised the table yet" — that question is the public entry's job, and it was being asked
   twice inside one pixel. It also dragged the 257-entry expf initialiser into shade_pixel's body: disassembling
   the shipped build showed shade_pixel containing a call to expf that only the cold init path can reach, and a
   PLT call to fmaxf, both in the hot function. Same arithmetic as before, so the gate demands a bit-identical
   image rather than a 1-ulp one. Counting lives here on purpose: the suite's claim is about what ran, and a
   counter at the call site would be the caller's opinion rather than an observation. */
static inline float exp_neg_core(float t)
{
    if (g_shade_count) g_shade_ops[SHADE_OP_FOG_CORE]++;
    if (t <= 0.0f) return 1.0f;
    if (t >= SHADE_EXP_RANGE) return g_exp_lut[SHADE_EXP_N];
    float f = t * SHADE_EXP_SCALE;
    int i = (int)f;
    float u = f - (float)i;
    return g_exp_lut[i] + (g_exp_lut[i + 1] - g_exp_lut[i]) * u;
}

float fast_exp_neg(float t)
{
    /* lazy: wu3d's main() initialised this table, but the host has a different main(), so a scene
       rendered through wuapi.c saw an all-zero table and turned every fog term into opaque black.
       A table that only one entry point initialises is a bug with a delay on it. */
    if (g_shade_count) { g_shade_ops[SHADE_OP_FOG_PUBLIC]++; g_shade_ops[SHADE_OP_FOG_READY]++; }
    if (!g_exp_lut_ready) exp_lut_init();
    return exp_neg_core(t);
}

/* the way the suite reaches the core without keeping a second copy of the arithmetic (same reason shade_rsqrt
   exists); the counting above makes a call to this visible, which is why the tests turn counting off around it. */
float shade_exp_neg_core(float t) { return exp_neg_core(t); }
int shade_fog_inline(void) { return WU_FOG_INLINE; }
int shade_shadow_early(void) { return WU_SHADOW_EARLY; }
int shade_shadow_vec(void) { return WU_SHADOW_VEC && SHADOW_VEC_SSE; }

/* a zero-initialised Frame means "the whole image": y1 == 0 is not an empty band, it is an unset one.
   Without this every test that builds a Frame by hand silently renders nothing — which is exactly what
   the raster tests did when the bands went in. */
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
static inline float shadow_at_n_core(Frame *f, V3 p, V3 n)
{
    return shadow_at_n_taps(f, p, n, f->shadow.pcf, f->shadow.pcf_texels);
}

/* Forwards to the same inline the shader uses, rather than carrying a second copy of the body: dupcheck caught these two
   as identical, and a duplicate implementation of the shadow lookup is exactly the kind that drifts apart silently. */
float shadow_at_n(Frame *f, V3 p, V3 n) { return shadow_at_n_core(f, p, n); }

float shadow_at(Frame *f, V3 p) { return shadow_at_taps(f, p, f->shadow.pcf, f->shadow.pcf_texels); }

/* ---------------------------------------------------------------- the rim's reciprocal length

   `1.0f / sqrtf(x)` is two serialising instructions — sqrtss then divss — and shade_pixel used to pay both for a
   vector it immediately threw away. `_mm_rsqrt_ss` is one instruction that is accurate to ~12 bits; that is not
   enough on its own: the raw estimate's worst relative error over the suite's samples is 2.53e-04, which is coarse
   enough to move an 8-bit level on its own. One Newton step takes the worst error to 1.88e-07 — divss territory. A
   probe over 400,000 view/normal pairs put the largest rim disagreement at 2.98e-07 (one float ulp) with not one
   quantised level moving, and the suite gates the same property over 65,536 samples. So: estimate, one step, no
   division.

   This is NOT the "bit-trick rsqrt with two Newton steps" the old comment measured as slower than a pipelined sqrtss
   (lighting 8.83 -> 12.73 ms). That was an integer-bit hack refining through extra multiplies per step; this is one
   hardware instruction and three multiplies.

   The counters cost one load and one not-taken branch per pixel when switched off (g_shade_count == 0), which is what
   the shipped build runs; the suite switches them on to prove which instructions the rim path actually issues
   instead of asserting it in a comment. tools/shadeab.c prints the guard's cost so "free" is a measurement. */
unsigned long g_shade_ops[SHADE_OP_N];
int g_shade_count;

/* The inline core. `shade_rsqrt` is public so the suite can gate its accuracy, but a public function is a call per
   pixel: with the maths only reachable through it, shadeab measured the shader 0.5 ns/px SLOWER than the frozen
   pre-change module it is supposed to beat. So the maths lives here, shade_pixel calls this, and the public name is
   a wrapper for callers outside the hot loop. */
static inline float rim_rsqrt(float x)
{
#if WU_RIM_DIVFREE
    float r = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));
    if (g_shade_count) g_shade_ops[SHADE_OP_RIM_RSQRT]++;
    return r * (1.5f - 0.5f * x * r * r);
#else
    /* no SSE: the old pair, and the counters say so rather than pretending the path is the fast one */
    float s = sqrtf(x);
    if (g_shade_count) { g_shade_ops[SHADE_OP_RIM_SQRT]++; g_shade_ops[SHADE_OP_RIM_DIV]++; }
    return 1.0f / s;
#endif
}

float shade_rsqrt(float x) { return rim_rsqrt(x); }

/* what the rim path issues, for a caller that wants to check rather than trust: 1 = div-free. */
int shade_rim_divfree(void) { return WU_RIM_DIVFREE; }

/* the lighting model, once, for a surface point. Forward mode calls it per fragment (so overdraw pays
   for it several times); deferred calls it once per visible pixel. Keeping it one function is what makes
   "deferred equals forward" a checkable claim instead of two shaders that drift. */
void shade_pixel(Frame *f, Cam *cam, V3 wp, V3 nrm, const uint8_t col[3], float z,
                               float o[3])
{
    /* Per-channel since the light rig arrived: a warm key and a cool fill are the whole of art direction at this
       level, and a scalar sum could not carry them. With the default white lights (frame_alloc sets every lcol white)
       the three channels stay equal and every earlier render is bit-for-bit what it was. */
    /* 0.22 OF AMBIENT IS WHAT WHITE-BANDED EVERY HEAD. This is the DEFERRED path (shade_pass over the G-buffer) and it is
       the one the film actually goes through: the identical constants live in wu_light.c for the forward path, and editing
       those changed nothing at all - three edits, three byte-identical frames, because the actor is drawn into a G-buffer
       and shaded here.
       The measurement, at (160,540) on the head's left side face: albedo 228,186,156, geometric normal -0.94,0.00,0.34, and
       the key direction (-0.62,0.66,0.72) dots that normal at 0.828 - so the face takes 0.828 of a 1.0 key and 0.22 of
       ambient on top, which is 1.05 of irradiance against a red albedo of 0.89. Red pins at 255 and the rest rides to cream.
       A floor light is a constant, and a constant added to a face that is already near full is a clip waiting for the one
       orientation where the terms add up. 0.09 leaves the dark side dark and the key responsible for the value. */
    /* WU_RIGLIGHT prints the rig that is about to be summed, because the per-shot key/fill/rim columns in the DOCUMENT are
       dead for this set - proven by three edits and three byte-identical frames - so the numbers that actually arrive here
       are built somewhere else and there is no way to normalise a rig you cannot see. */
    {
        /* ATOMIC: band threads raced this lazy resolve (TSan 2026-12-09) — same
           value from every racer, but a plain static made it a data race. */
        static _Atomic int riglight = -1;   /* resolved once: getenv per pixel (~518k/frame) was pure overhead on a debug print */
        int rl = atomic_load(&riglight);
        if (rl < 0) { rl = getenv("WU_RIGLIGHT") ? 1 : 0; atomic_store(&riglight, rl); }
        if (rl) {
        float sum = 0.0f;
        for (int l = 0; l < 8; ++l) {
            sum += f->lint[l] * (f->lcol[l].x > f->lcol[l].y ? (f->lcol[l].x > f->lcol[l].z ? f->lcol[l].x : f->lcol[l].z)
                                                             : (f->lcol[l].y > f->lcol[l].z ? f->lcol[l].y : f->lcol[l].z));
            if (f->lint[l] > 0.0f)
                fprintf(stderr, "rig[l] int %.3f col %.2f,%.2f,%.2f dir %d\n", (double)f->lint[l],
                        (double)f->lcol[l].x, (double)f->lcol[l].y, (double)f->lcol[l].z, f->ldir[l]);
        }
        fprintf(stderr, "rig total %.3f\n", (double)sum);
        }
    }
    float sr = 0.09f, sg = 0.09f, sb = 0.09f;
    for (int l = 0; l < 8; ++l) {
        float inten = f->lint[l];
        if (inten <= 0.0f) continue;
        V3 d = vsub(f->lights[l], wp);
        float d2 = vdot(d, d);
        if (d2 < SHADE_EPS_SQ) continue;
        /* dot(n,d)/sqrt(d2) IS dot(n,d)*rsqrt(d2). The sqrt and the divide that followed it were two of the most
           expensive instructions in the frame, repeated eight times per pixel, and both were only ever used to
           produce a normalised dot product. The 1e-6 guard moves to the squared length where it belongs. */
        float inv = wu_rsqrt(d2);
        float dist = d2 * inv;
        float ndl = vdot(nrm, d) * inv;
        if (ndl <= 0.0f) continue;
        /* Directional lights skip the falloff. The two branches are written separately on purpose: `inten * (1/(1+d2))`
           and `inten / (1.0f + d2)` are not the same rounding, and folding them into one expression moved the interior
           film's bytes when it should not have. The point-light branch is the original expression, character for
           character. */
        float k = f->ldir[l] ? ndl * inten : ndl * inten * wu_rcp(1.0f + d2);
        sr += k * f->lcol[l].x;
        sg += k * f->lcol[l].y;
        sb += k * f->lcol[l].z;
        /* GGX specular, from wu_brdf — a module that was complete, gated, and called by nothing outside the suite. A
           lambert-plus-rim shader has no highlight at all, which is why every surface in the film read as paper.
           Half-vector between the light and the eye, D from the microfacet distribution, F from Schlick, and the
           standard 1/(4·n·l·n·v) denominator. `spec_gain == 0` skips the whole block, so a frame that does not ask for
           it is byte-identical to the build before this existed. */
        if (f->spec_gain > 0.0f) {
            V3 vd2 = vsub(cam->eye, wp);
            float vinv = wu_rsqrt(vdot(vd2, vd2) + SHADE_EPS_SQ);
            V3 v = vmul(vd2, vinv);
            V3 h = vadd(vmul(d, 1.0f / dist), v);
            h = vmul(h, wu_rsqrt(vdot(h, h) + SHADE_EPS_SQ));
            float ndoth = vdot(nrm, h);
            float ndotv = vdot(nrm, v);
            if (ndoth > 0.0f && ndotv > 0.0f) {
                float rough = f->spec_rough > 0.0f ? f->spec_rough : 0.35f;
                float dd = brdf_ggx_d(ndoth, rough);
                /* CLAMP the grazing denominator. brdf_fresnel -> 1 and 1/(4*ndotv) -> infinity as the view grazes a
                   surface, so a ground plane seen down a street returned a specular term thirty times its albedo: the
                   road rendered at the clear colour and every frame read as an empty pale field. A 0.12 floor is the
                   standard normal-incidence clamp and leaves every non-grazing pixel bit-identical. */
                float ndv = ndotv < 0.12f ? 0.12f : ndotv;
                float fr = brdf_fresnel(ndv, 0.04f);
                float spec = f->ldir[l]
                    ? dd * fr / (4.0f * ndv + SHADE_EPS_DEN) * inten * f->spec_gain
                    : dd * fr / (4.0f * ndv + SHADE_EPS_DEN) * inten / (1.0f + d2) * f->spec_gain;
                sr += spec * f->lcol[l].x;
                sg += spec * f->lcol[l].y;
                sb += spec * f->lcol[l].z;
            }
        }
    /* NO SURFACE RECEIVES MORE THAN UNIT IRRADIANCE. The rig is four lights summing to 5.883 - a directional key at 1.120
       plus three points at 1.579, 2.841 and 1.600 - so a plane turned toward two of them is lit past 1.0 before albedo is
       even applied, and every such plane clips. The head's left side face was the first one measured: albedo 228,186,156 on
       a normal of -0.94,0.00,0.34 arriving at rgb 255,239,183, red pinned and the rest carried to cream.
       Dividing by the largest channel when the sum exceeds 1 compresses over-unity illumination and leaves everything under
       it untouched, which preserves the hue and the falloff while making a clip impossible. It is derived per pixel from the
       numbers actually summed - not a light budget someone typed in, and not an exposure that would darken the whole film
       to fix one face. */
    {
        float mx = sr > sg ? (sr > sb ? sr : sb) : (sg > sb ? sg : sb);
        if (mx > 1.0f) { const float g2 = 1.0f / mx; sr *= g2; sg *= g2; sb *= g2; }
    }
    }
    /* the normal-offset sampler: this is the one place the surface normal is known, and without it a face near edge-on to
       the key shadows itself in a lattice of one dark spot per shadow texel */
#if WU_SHADOW_EARLY
    /* Item 13. The sampler's first act is `if (!f->shadow.smap) return 1.0f;`, but a pixel got there through
       shadow_at_n's inlined normal-offset prologue — a light-space matrix row, a compare, and a DIVIDE by the map
       size — and then a call whose only job was to answer 1.0f. tools/shadowab.c measures that chain at 5.60 ns/px
       against 0.97 for the ternary, over 518,400 pixels of a frame with no map. The ternary tests the condition the
       sampler tests and substitutes the value it returns, so a no-map frame is bit-identical (the suite compares
       both images byte for byte over 4096 pixels); a frame WITH a map takes the call unchanged. */
    float shadow = f->shadow.smap ? shadow_at_n_core(f, wp, nrm) : 1.0f;
#else
    float shadow = shadow_at_n(f, wp, nrm);
#endif
    /* The default branch is the original expression character for character: `1 - 0.35f` is not `0.65f` in binary, and
       folding the two into one formula moved the interior film's bytes when the field was first added. */
    float sh = f->shadow_floor > 0.0f ? (f->shadow_floor + (1.0f - f->shadow_floor) * shadow)
                                      : (0.35f + 0.65f * shadow);
    sr *= sh; sg *= sh; sb *= sh;
    /* Hemispheric ambient (D-014): the light a surface receives from the whole sky and from the whole ground, which no
       point light can stand in for. Downward faces take the ground colour, upward faces the sky's, and it is NOT
       multiplied by the shadow term — ambient is what arrives after occlusion has already been accounted for by the sky's
       own size. Skipped entirely when unset, so the interior film does not move. */
    if (f->amb_sky.x != 0.0f || f->amb_sky.y != 0.0f || f->amb_sky.z != 0.0f ||
        f->amb_ground.x != 0.0f || f->amb_ground.y != 0.0f || f->amb_ground.z != 0.0f) {
        float t = 0.5f * (nrm.y + 1.0f);
        sr += f->amb_ground.x + (f->amb_sky.x - f->amb_ground.x) * t;
        sg += f->amb_ground.y + (f->amb_sky.y - f->amb_ground.y) * t;
        sb += f->amb_ground.z + (f->amb_sky.z - f->amb_ground.z) * t;
    }
    V3 vd = vsub(cam->eye, wp);
    /* RIM, AND WHY IT IS A SWITCH RATHER THAN A NUMBER. 0.18 was measured as the cause of the dashed bright line on every
       sleeve and on the chest: it adds 255*rim equally to all three channels, so on a teal shirt (low red) it was +46, enough
       to lift a silhouette pixel above both neighbours -- and because the normals step from facet to facet on a capsule, the
       value stepped with them, which is why the line was dotted instead of continuous. At 0.06 with a smoothstep it still drew
       a dotted cyan line wherever two facets met. A term that depends on |n.v| is a staircase along a cylinder, and a cartoon
       needs a clean fill more than it needs a rim.
       It used to be computed and then multiplied by zero, which cost a vdot, a rsqrt and three multiplies per pixel to
       produce a number nothing used, and it left the suite's rim assertions failing against a build that could never satisfy
       them. WU_RIM 0 is the shipped answer; the maths stays here, whole, for whoever measures again. */
    float rim = 0.0f;
#if WU_RIM
    /* The rim needs |n.v| with v normalised: `dot(n,v) * rsqrt(|v|^2)` is that quantity in one instruction and three
       multiplies fewer than forming the normalised eye vector, which nothing else in this function needs. */
    rim = 1.0f - fabsf(vdot(nrm, vd) * rim_rsqrt(vdot(vd, vd) + 1e-9f));
    rim = rim * rim * (3.0f - 2.0f * rim) * 0.18f;
#else
    (void)vd;
#endif
    float r = col[0] * sr + SHADE_CHMAX * rim;
    float g = col[1] * sg + SHADE_CHMAX * rim;
    float bl = col[2] * sb + SHADE_CHMAX * rim;
    if (f->fogd > 0.0f) {
#if WU_FOG_INLINE
        /* Item 12. Two things were in this path that a pixel does not need: `fmaxf(0.0f, wp.y)` is a libm PLT call
           (tools/fogab.c measures it at 2.9 ns/px on its own) for a max against zero, and each exponential asked
           the public entry whether the table existed. The select is the same value for every input, including NaN,
           and emits a maxss; one ready check covers both exponentials. */
        if (g_shade_count) g_shade_ops[SHADE_OP_FOG_READY]++;
        if (!g_exp_lut_ready) exp_lut_init();
        float y = wp.y > 0.0f ? wp.y : 0.0f;
        float hz = exp_neg_core(f->fogh * y);
        float t = clampf(1.0f - exp_neg_core(f->fogd * z * hz), 0.0f, 1.0f);
#else
        float hz = fast_exp_neg(f->fogh * fmaxf(0.0f, wp.y));
        float t = clampf(1.0f - fast_exp_neg(f->fogd * z * hz), 0.0f, 1.0f);
#endif
        if (f->absorb.x > 0.0f || f->absorb.y > 0.0f || f->absorb.z > 0.0f) {
            /* per-channel extinction before the murk mix: far things shift colour, not just lighten */
            r *= fast_exp_neg(f->absorb.x * z);
            g *= fast_exp_neg(f->absorb.y * z);
            bl *= fast_exp_neg(f->absorb.z * z);
        }
        r = r * (1 - t) + SHADE_CHMAX * f->fogc.x * t;
        g = g * (1 - t) + SHADE_CHMAX * f->fogc.y * t;
        bl = bl * (1 - t) + SHADE_CHMAX * f->fogc.z * t;
    }
    o[0] = r; o[1] = g; o[2] = bl;
}

/* one triangle, perspective-correct, with the barycentric operand order that matters:
   w0 = cross(B-P, C-P) / area. The other order evaluates negative for interior points. */
#define SHADE_MORTON_BITS 16
#define SHADE_TILE 64   /* shade tile edge (WuBuTiling) */
typedef struct { unsigned key; int idx; } ShadeTileKey;
static int shade_tile_cmp(const void *a, const void *b)
{ unsigned ka = ((const ShadeTileKey *)a)->key, kb = ((const ShadeTileKey *)b)->key; return (ka > kb) - (ka < kb); }
static unsigned shade_morton(int x, int y)
{
    unsigned r = 0;
    for (int i = 0; i < SHADE_MORTON_BITS; ++i)
        r |= (unsigned)((x >> i) & 1) << (i + i) | (unsigned)((y >> i) & 1) << (i + i + 1);
    return r;
}

/* One G-buffer pixel through shade_pixel and the write-side clip. Extracted
   verbatim from shade_pass so coarse shading (below) reuses the identical
   code path for the pixels it does shade per-pixel. */
static void shade_pass_pixel(Frame *f, Cam *cam, int i)
{
    V3 wp = v3(f->gwp[i * SHADE_CH], f->gwp[i * SHADE_CH + 1], f->gwp[i * SHADE_CH + 2]);
    V3 nr = v3(wu_f16_decode(f->gnrm[i * SHADE_CH]), wu_f16_decode(f->gnrm[i * SHADE_CH + 1]), wu_f16_decode(f->gnrm[i * SHADE_CH + 2]));
    uint8_t col[3] = {f->alb[i * SHADE_CH], f->alb[i * SHADE_CH + 1], f->alb[i * SHADE_CH + 2]};
    float o[3];
    shade_pixel(f, cam, wp, nr, col, f->zb[i], o);
    if (f->hdr) {                       /* the value to8 is about to truncate, kept at full precision */
        f->hdr[i * SHADE_CH] = o[0] / SHADE_CHMAX;
        f->hdr[i * SHADE_CH + 1] = o[1] / SHADE_CHMAX;
        f->hdr[i * SHADE_CH + 2] = o[2] / SHADE_CHMAX;
    }
    /* THE CLIP IS AT THE WRITE, NOT IN THE LIGHT SUM. Normalising the irradiance left this pixel at 255 anyway, because
       the GGX specular highlight is added to the sum AFTER the light loop - so a face whose diffuse already sat at 228
       gets a highlight on top and to8() pins it at 255 with the other channels riding high: cream, not a highlight.
       The same derived rule therefore belongs at the one place the value becomes a pixel: divide by the largest channel
       only when it exceeds 1, which compresses exactly the over-range highlight and leaves every pixel under it
       untouched. Nothing here is a chosen number - the divisor is the value itself. */
    {
        float mx = o[0] > o[1] ? (o[0] > o[2] ? o[0] : o[2]) : (o[1] > o[2] ? o[1] : o[2]);
        /* o[] IS ALREADY 0..255 HERE, not unit scale: dividing by its own maximum turned the frame black in one build
           (rgb 1,0,0 at the probe), which is what a unit-scale assumption costs. The over-range value is whatever
           exceeds 255, so the divisor is 255/mx and a pixel at or under the display maximum is untouched. */
        if (mx > SHADE_CHMAX) { const float g3 = SHADE_CHMAX / mx; o[0] *= g3; o[1] *= g3; o[2] *= g3; }
    }
    f->rgb[i * SHADE_CH] = to8(o[0]);
    f->rgb[i * SHADE_CH + 1] = to8(o[1]);
    f->rgb[i * SHADE_CH + 2] = to8(o[2]);
}

void shade_pass(Frame *f, Cam *cam)
{
    const int y_lo = band_y0(f), y_hi = band_y1(f);
    /* WUBU TILING (github.com/waefrebeorn/WuBuTiling): 64x64 tiles in Z (Morton)
       order keep a tile's G-buffer/shadow working set resident; per-pixel shading
       is independent, so output is bit-identical. */
    /* SHADE_TILE is a #define at file scope */
    const int txs = (f->w + SHADE_TILE - 1) / SHADE_TILE;
    const int tys = (y_hi - y_lo + SHADE_TILE - 1) / SHADE_TILE;
    const int nt = txs * tys;
    /* Per-thread scratch tiles (research: reuse one block instead of
       malloc/free per frame — shade_pass runs on band threads, so the
       scratch is thread-local and grow-only). Output is tile-order
       independent, so this is byte-identical to the malloc version. */
    static _Thread_local ShadeTileKey *g_tiles = NULL;
    static _Thread_local int g_tiles_cap = 0;
    if (nt > g_tiles_cap) {
        ShadeTileKey *np = (ShadeTileKey *)realloc(g_tiles, (size_t)(nt > 0 ? nt : 1) * sizeof(ShadeTileKey));
        if (!np) return;
        g_tiles = np;
        g_tiles_cap = nt;
    }
    ShadeTileKey *tiles = g_tiles;
    int tix = 0;
    for (int ty = 0; ty < tys; ++ty)
        for (int tx = 0; tx < txs; ++tx) {
            tiles[tix].key = shade_morton(tx, ty); tiles[tix].idx = tix;
            tix++;
        }
    if (nt > 1) qsort(tiles, (size_t)nt, sizeof(ShadeTileKey), shade_tile_cmp);
    /* COARSE SHADING (VRS-style, opt-in): WU_COARSE=2 shades one pixel per
       2x2 block and broadcasts, cutting shade_pixel invocations ~4x on
       flat areas. Nanite's coarse-quad caveat applies — blocks spanning a
       depth discontinuity must not share shading — so a neighbour is only
       broadcast to when its depth is within 2% of the anchor's and its
       normal agrees (dot > 0.98); anything else shades per-pixel, incl.
       the partially-empty block case (anchor empty: shade each member).
       Default 1: every pixel shaded, byte-identical to before. */
    int coarse = 1;
    { const char *ce = getenv("WU_COARSE"); if (ce) { coarse = atoi(ce); if (coarse < 1) coarse = 1; if (coarse > 2) coarse = 2; } }
    for (int ti = 0; ti < nt; ++ti) {
        const int tx = tiles[ti].idx % txs, ty = tiles[ti].idx / txs;
        const int x_lo = tx * SHADE_TILE, x_hi = x_lo + SHADE_TILE < f->w ? x_lo + SHADE_TILE : f->w;
        const int yy_lo = y_lo + ty * SHADE_TILE, yy_hi = yy_lo + SHADE_TILE < y_hi ? yy_lo + SHADE_TILE : y_hi;
        for (int yy = yy_lo; yy < yy_hi; yy += coarse)
        for (int xx = x_lo; xx < x_hi; xx += coarse) {
        const int i = yy * f->w + xx;
        if (coarse == 1) {
            if (f->zb[i] < 1e30f) shade_pass_pixel(f, cam, i);
            continue;
        }
        if (f->zb[i] >= 1e30f) { /* empty anchor: members still need shading */
            for (int dy = 0; dy < coarse; ++dy)
            for (int dx = 0; dx < coarse; ++dx) {
                int jx = xx + dx, jy = yy + dy;
                if (jx >= x_hi || jy >= yy_hi) continue;
                int j = jy * f->w + jx;
                if (f->zb[j] < 1e30f) shade_pass_pixel(f, cam, j);
            }
            continue;
        }
        shade_pass_pixel(f, cam, i);
        V3 nr = v3(wu_f16_decode(f->gnrm[i * SHADE_CH]), wu_f16_decode(f->gnrm[i * SHADE_CH + 1]), wu_f16_decode(f->gnrm[i * SHADE_CH + 2]));
        for (int dy = 0; dy < coarse; ++dy)
        for (int dx = 0; dx < coarse; ++dx) {
            if (!dx && !dy) continue;
            int jx = xx + dx, jy = yy + dy;
            if (jx >= x_hi || jy >= yy_hi) continue;
            int j = jy * f->w + jx;
            if (f->zb[j] >= 1e30f) continue;
            float dz = f->zb[j] - f->zb[i];
            if (dz < 0.0f) dz = -dz;
            if (dz > 0.02f * f->zb[i]) { shade_pass_pixel(f, cam, j); continue; }
            V3 nj = v3(wu_f16_decode(f->gnrm[j * SHADE_CH]), wu_f16_decode(f->gnrm[j * SHADE_CH + 1]), wu_f16_decode(f->gnrm[j * SHADE_CH + 2]));
            if (vdot(nr, nj) < 0.98f) { shade_pass_pixel(f, cam, j); continue; }
            f->rgb[j * SHADE_CH] = f->rgb[i * SHADE_CH];
            f->rgb[j * SHADE_CH + 1] = f->rgb[i * SHADE_CH + 1];
            f->rgb[j * SHADE_CH + 2] = f->rgb[i * SHADE_CH + 2];
            if (f->hdr) {
                f->hdr[j * SHADE_CH] = f->hdr[i * SHADE_CH];
                f->hdr[j * SHADE_CH + 1] = f->hdr[i * SHADE_CH + 1];
                f->hdr[j * SHADE_CH + 2] = f->hdr[i * SHADE_CH + 2];
            }
        }
        }
    }
    /* scratch is thread-local and reused: no free (see g_tiles above) */
}


/* ---------------------------------------------------------------- text in world */

/* A 5x7 bitmap font for A-Z, 0-9, space and a few marks. Stellan's films are built out of readable
   type INSIDE the scene — billboards, price signs, shop fronts — and world-embedded text is also the
   cheapest way to tell a story with no voice-over. Each glyph is 7 rows of 5 bits, high bit leftmost. */

/* ---------------------------------------------------------------- material terms */

float shade_wrap(float ndl, float k)
{
    float w = clampf(k, 0.0f, 0.95f);
    /* the wrap is on the LAMBERT term: (ndl + k) / (1 + k) keeps a lit surface's peak at 1.0 instead of
       brightening the whole body as k rises */
    float d = (ndl + w) / (1.0f + w);
    return d > 0.0f ? d : 0.0f;
}

V3 shade_sss_tint(float ndl, float k, V3 tint)
{
    if (ndl >= 0.0f) return v3(0, 0, 0);         /* front-lit: ordinary shading already covers it */
    float w = clampf(k, 0.0f, 0.95f);
    /* transmission falls off as the surface turns fully away; -0.6 is the knee where skin stops glowing */
    float t = clampf((0.6f - fabsf(ndl)) / 0.6f, 0.0f, 1.0f) * w;
    return vmul(tint, t);
}

float shade_fog_amount(float depth, float density, float height_falloff, float y)
{
    if (density <= 0.0f || depth <= 0.0f) return 0.0f;
    float d = density;
    if (height_falloff > 0.0f) {
        /* fog thins with height; the exponent is clamped so a high camera cannot invert the sign */
        float hf = exp_neg_core(height_falloff * (y > 0.0f ? y : 0.0f));
        d *= hf;
    }
    float a = 1.0f - exp_neg_core(d * depth);
    return clampf(a, 0.0f, 1.0f);
}
