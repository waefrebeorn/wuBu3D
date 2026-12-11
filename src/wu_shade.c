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
   reachable only from that cold path). The hot path should hold a load, a test and — once — a call to elsewhere.
   Thread-safe once-init (2026-12-11): racer threads claim the build with a CAS; losers spin until the winner's
   release-store publishes the finished table. Before this, two band threads first-touching fog together could
   read a half-written table (render_scene_mt warmed it pre-spawn, which made the demo path safe by luck of
   call order, not by construction). */
__attribute__((noinline, cold)) void exp_lut_init(void)
{
    static _Atomic int building;   /* 0 uninit, 1 building, 2 built */
    if (g_exp_lut_ready) return;
    int expected = 0;
    if (atomic_compare_exchange_strong_explicit(&building, &expected, 1,
                                                memory_order_acq_rel, memory_order_acquire)) {
        for (int i = 0; i <= SHADE_EXP_N; ++i) g_exp_lut[i] = expf(-(float)i / SHADE_EXP_SCALE);
        atomic_store_explicit(&building, 2, memory_order_release);
        g_exp_lut_ready = 1;
        return;
    }
    if (expected == 2) return;   /* a finished build beat us to it */
    while (atomic_load_explicit(&building, memory_order_acquire) == 1) { /* the winner fills 257 entries; spin */ }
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
/* Shadow lookup lives in wu_shadow_sample.c (split for the size gate);
   shadow_at_n_core is declared in wu_shade.h. */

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
    /* Normalised view vector, hoisted: the specular block below recomputed vsub+rsqrt(vdot)+vmul for EVERY
       light (up to eight identical copies per pixel). eye and wp do not change across the loop, so the hoisted
       value is bit-identical per light. Computed only when specular is on. */
    V3 vspec = { 0.0f, 0.0f, 0.0f };
    /* Specular invariants are per-PIXEL, not per-light: ndotv, the clamped ndv, its fresnel, 1/(4*ndv) and the
       GGX alpha^2 depend only on nrm/vspec/roughness. The loop below recomputed all five for every light
       (up to four copies); hoisting them is value-identical arithmetic, paid once. */
    float spec_ndotv = 0.0f, spec_fr = 0.0f, spec_rcp4 = 0.0f, spec_a2 = 0.0f;
    if (f->spec_gain > 0.0f) {
        V3 vd2 = vsub(cam->eye, wp);
        vspec = vmul(vd2, wu_rsqrt(vdot(vd2, vd2) + SHADE_EPS_SQ));
        spec_ndotv = vdot(nrm, vspec);
        {   float ndv = spec_ndotv < 0.12f ? 0.12f : spec_ndotv;
            spec_fr = brdf_fresnel(ndv, 0.04f);
            spec_rcp4 = wu_rcp(4.0f * ndv + SHADE_EPS_DEN);
        }
        spec_a2 = brdf_ggx_alpha2(f->spec_rough > 0.0f ? f->spec_rough : 0.35f);
    }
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
        float ndl = vdot(nrm, d) * inv;
        if (ndl <= 0.0f) continue;
        /* Directional lights skip the falloff. The two branches are written separately on purpose: `inten * (1/(1+d2))`
           and `inten / (1.0f + d2)` are not the same rounding, and folding them into one expression moved the interior
           film's bytes when it should not have. The point-light branch is the original expression, character for
           character. */
        float att = f->ldir[l] ? 1.0f : wu_rcp(1.0f + d2);   /* point falloff, computed once per light (was twice when spec is on) */
        float k = ndl * inten * att;
        sr += k * f->lcol[l].x;
        sg += k * f->lcol[l].y;
        sb += k * f->lcol[l].z;
        /* GGX specular, from wu_brdf — a module that was complete, gated, and called by nothing outside the suite. A
           lambert-plus-rim shader has no highlight at all, which is why every surface in the film read as paper.
           Half-vector between the light and the eye, D from the microfacet distribution, F from Schlick, and the
           standard 1/(4·n·l·n·v) denominator. `spec_gain == 0` skips the whole block, so a frame that does not ask for
           it is byte-identical to the build before this existed. */
        if (f->spec_gain > 0.0f) {
            V3 v = vspec;
            V3 h = vadd(vmul(d, inv), v);   /* d/|d| IS d*inv: the inv above already holds it; 1.0f/dist was a divss per light per pixel */
            h = vmul(h, wu_rsqrt(vdot(h, h) + SHADE_EPS_SQ));
            float ndoth = vdot(nrm, h);
            if (ndoth > 0.0f && spec_ndotv > 0.0f) {
                float dd = brdf_ggx_d_pre(ndoth, spec_a2);
                /* CLAMP the grazing denominator. brdf_fresnel -> 1 and 1/(4*ndotv) -> infinity as the view grazes a
                   surface, so a ground plane seen down a street returned a specular term thirty times its albedo: the
                   road rendered at the clear colour and every frame read as an empty pale field. A 0.12 floor is the
                   standard normal-incidence clamp and leaves every non-grazing pixel bit-identical. (The clamp now
                   lives in the hoisted spec_fr/spec_rcp4 above; att=1 for directional lights is an exact no-op.) */
                float spec = dd * spec_fr * spec_rcp4 * inten * att * f->spec_gain;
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
