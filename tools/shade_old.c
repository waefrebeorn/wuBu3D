/* shade_old -- the shader exactly as it stood before item 11, frozen as its own translation unit.

   tools/shadeab.c links this next to the engine's wu_shade.c and runs both over the same pixels, alternating, so
   "the new shader is faster" measures two real modules instead of a copy inlined into a benchmark.

   Why a whole frozen module and not a copy inside the tool: identical source compiled in another TU measured
   2.8 ns/px apart (the copy at 36.1 against the engine's 33.3). Codegen noise across TUs is larger than the change
   being measured, so the baseline has to sit in the same kind of TU, with the same linkage, as what it is compared
   against. Every symbol here is suffixed _old so both modules can live in one link.

   This is a baseline, not a library: it stops being maintained the moment item 11 closes, and the only thing it is
   for is being beaten by the shader in src/. Do not "fix" it.
*/
/* wu_shade implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_f16.h"
#include "wu_shade.h"

/* Frozen-copy constants (values unchanged, mirroring src/wu_shade.c). */
#define SHADE_EXP_N_OLD      256
#define SHADE_EXP_SCALE_OLD  32.0f
#define SHADE_EXP_RANGE_OLD  8.0f
#define SHADE_CHMAX_OLD      255.0f
#include <string.h>
#include <time.h>


/* exp(-t) for fog, from a 257-entry table over [0,8]. expf costs ~30 cycles and the shade pass calls
   it twice per pixel; the table costs two loads and a lerp. Error under 1e-4, and because both pipelines
   use this one function the A/B check still demands a bit-identical image. */
float g_exp_lut_old[SHADE_EXP_N_OLD + 1];
int g_exp_lut_ready_old;

void exp_lut_init_old(void)
{
    if (g_exp_lut_ready_old) return;
    for (int i = 0; i <= SHADE_EXP_N_OLD; ++i) g_exp_lut_old[i] = expf(-(float)i / SHADE_EXP_SCALE_OLD);
    g_exp_lut_ready_old = 1;
}

float fast_exp_neg_old(float t)
{
    /* lazy: wu3d's main() initialised this table, but the host has a different main(), so a scene
       rendered through wuapi.c saw an all-zero table and turned every fog term into opaque black.
       A table that only one entry point initialises is a bug with a delay on it. */
    if (!g_exp_lut_ready_old) exp_lut_init_old();
    if (t <= 0.0f) return 1.0f;
    if (t >= SHADE_EXP_RANGE_OLD) return g_exp_lut_old[SHADE_EXP_N_OLD];
    float f = t * SHADE_EXP_SCALE_OLD;
    int i = (int)f;
    float u = f - (float)i;
    return g_exp_lut_old[i] + (g_exp_lut_old[i + 1] - g_exp_lut_old[i]) * u;
}

/* a zero-initialised Frame means "the whole image": y1 == 0 is not an empty band, it is an unset one.
   Without this every test that builds a Frame by hand silently renders nothing — which is exactly what
   the raster tests did when the bands went in. */
/* Shadow lookup. One tap is a hard threshold: the nearest texel either passes the depth test or
   fails it, so the silhouette is a stair-stepped binary boundary. 3x3 PCF averages that same test
   over the neighbouring texels, which turns the step into a three-level ramp: the shadow keeps its
   footprint, only the pixels on the silhouette change. taps <= 1 is the old single tap, bit for bit;
   spacing is the tap pitch in texels, 1.0 = the immediate neighbours. */
float shadow_at_taps_old(Frame *f, V3 p, int taps, float spacing)
{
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
    int lit = 0, n = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int ix = (int)(su + (float)dx * spacing_used);
            int iy = (int)(sv + (float)dy * spacing_used);
            n++;
            /* off the map is lit, matching the single tap's edge behaviour */
            if (ix < 0 || iy < 0 || ix >= f->shadow.ssize || iy >= f->shadow.ssize) { lit++; continue; }
            /* the bias must scale with the FILTER WIDTH: a tap six texels away sits over a different piece of surface,
               so a constant bias sized for one texel fails there and the surface shadows itself — which is what turned
               the box faces into a screen-door dither the moment the radius widened the taps. spacing 1 (the old path,
               and radius 0) leaves the bias exactly as it was. */
            float bias_eff = f->shadow_radius > 0.0f ? f->shadow.bias * spacing_used : f->shadow.bias;
            if (f->shadow.smap[iy * f->shadow.ssize + ix] + bias_eff > z) lit++;
        }
    return (float)lit / (float)n;
}

float shadow_at_old(Frame *f, V3 p) { return shadow_at_taps_old(f, p, f->shadow.pcf, f->shadow.pcf_texels); }

/* the lighting model, once, for a surface point. Forward mode calls it per fragment (so overdraw pays
   for it several times); deferred calls it once per visible pixel. Keeping it one function is what makes
   "deferred equals forward" a checkable claim instead of two shaders that drift. */
void shade_pixel_old(Frame *f, Cam *cam, V3 wp, V3 nrm, const uint8_t col[3], float z,
                               float o[3])
{
    /* Per-channel since the light rig arrived: a warm key and a cool fill are the whole of art direction at this
       level, and a scalar sum could not carry them. With the default white lights (frame_alloc sets every lcol white)
       the three channels stay equal and every earlier render is bit-for-bit what it was. */
    float sr = 0.22f, sg = 0.22f, sb = 0.22f;
    for (int l = 0; l < 8; ++l) {
        float inten = f->lint[l];
        if (inten <= 0.0f) continue;
        V3 d = vsub(f->lights[l], wp);
        float d2 = vdot(d, d);
        float dist = sqrtf(d2);
        float ndl = vdot(nrm, d) / (dist + 1e-6f);
        if (ndl <= 0.0f) continue;
        float k = ndl * inten / (1.0f + d2);
        sr += k * f->lcol[l].x;
        sg += k * f->lcol[l].y;
        sb += k * f->lcol[l].z;
    }
    float sh = 0.35f + 0.65f * shadow_at_old(f, wp);
    sr *= sh; sg *= sh; sb *= sh;
    V3 vd = vsub(cam->eye, wp);
    /* measured: the bit-trick rsqrt with two Newton steps is SLOWER than a pipelined sqrtss on this CPU
       (lighting 8.83 -> 12.73 ms), so the reciprocal stays hardware. Leave the note, not the code. */
    V3 ev = vmul(vd, 1.0f / sqrtf(vdot(vd, vd) + 1e-9f));
    float rim = 1.0f - fabsf(vdot(nrm, ev));
    rim = rim * rim * rim * 0.18f;
    float r = col[0] * sr + SHADE_CHMAX_OLD * rim;
    float g = col[1] * sg + SHADE_CHMAX_OLD * rim;
    float bl = col[2] * sb + SHADE_CHMAX_OLD * rim;
    if (f->fogd > 0.0f) {
        float hz = fast_exp_neg_old(f->fogh * fmaxf(0.0f, wp.y));
        float t = clampf(1.0f - fast_exp_neg_old(f->fogd * z * hz), 0.0f, 1.0f);
        r = r * (1 - t) + SHADE_CHMAX_OLD * f->fogc.x * t;
        g = g * (1 - t) + SHADE_CHMAX_OLD * f->fogc.y * t;
        bl = bl * (1 - t) + SHADE_CHMAX_OLD * f->fogc.z * t;
    }
    o[0] = r; o[1] = g; o[2] = bl;
}

/* one triangle, perspective-correct, with the barycentric operand order that matters:
   w0 = cross(B-P, C-P) / area. The other order evaluates negative for interior points. */
void shade_pass_old(Frame *f, Cam *cam)
{
    int start = band_y0(f) * f->w, end = band_y1(f) * f->w;
    for (int i = start; i < end; ++i) {
        if (f->zb[i] >= 1e30f) continue;
        V3 wp = v3(f->gwp[i * 3], f->gwp[i * 3 + 1], f->gwp[i * 3 + 2]);
        V3 nr = v3(wu_f16_decode(f->gnrm[i * 3]), wu_f16_decode(f->gnrm[i * 3 + 1]), wu_f16_decode(f->gnrm[i * 3 + 2]));
        uint8_t col[3] = {f->alb[i * 3], f->alb[i * 3 + 1], f->alb[i * 3 + 2]};
        float o[3];
        shade_pixel_old(f, cam, wp, nr, col, f->zb[i], o);
        if (f->hdr) {                       /* the value to8 is about to truncate, kept at full precision */
            f->hdr[i * 3] = o[0] / 255.0f;
            f->hdr[i * 3 + 1] = o[1] / 255.0f;
            f->hdr[i * 3 + 2] = o[2] / 255.0f;
        }
        f->rgb[i * 3] = to8(o[0]);
        f->rgb[i * 3 + 1] = to8(o[1]);
        f->rgb[i * 3 + 2] = to8(o[2]);
    }
}


/* ---------------------------------------------------------------- text in world */

/* A 5x7 bitmap font for A-Z, 0-9, space and a few marks. Stellan's films are built out of readable
   type INSIDE the scene — billboards, price signs, shop fronts — and world-embedded text is also the
   cheapest way to tell a story with no voice-over. Each glyph is 7 rows of 5 bits, high bit leftmost. */

/* ---------------------------------------------------------------- material terms */

float shade_wrap_old(float ndl, float k)
{
    float w = clampf(k, 0.0f, 0.95f);
    /* the wrap is on the LAMBERT term: (ndl + k) / (1 + k) keeps a lit surface's peak at 1.0 instead of
       brightening the whole body as k rises */
    float d = (ndl + w) / (1.0f + w);
    return d > 0.0f ? d : 0.0f;
}

V3 shade_sss_tint_old(float ndl, float k, V3 tint)
{
    if (ndl >= 0.0f) return v3(0, 0, 0);         /* front-lit: ordinary shading already covers it */
    float w = clampf(k, 0.0f, 0.95f);
    /* transmission falls off as the surface turns fully away; -0.6 is the knee where skin stops glowing */
    float t = clampf((0.6f - fabsf(ndl)) / 0.6f, 0.0f, 1.0f) * w;
    return vmul(tint, t);
}

float shade_fog_amount_old(float depth, float density, float height_falloff, float y)
{
    if (density <= 0.0f || depth <= 0.0f) return 0.0f;
    float d = density;
    if (height_falloff > 0.0f) {
        /* fog thins with height; the exponent is clamped so a high camera cannot invert the sign */
        float hf = expf(-height_falloff * (y > 0.0f ? y : 0.0f));
        d *= hf;
    }
    float a = 1.0f - expf(-d * depth);
    return clampf(a, 0.0f, 1.0f);
}
