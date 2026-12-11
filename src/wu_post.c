/* wu_post implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_f16.h"
#include "wu_post.h"

/* Post constants (values unchanged): Rec.709 luma, sRGB transfer pieces shared by
   encode/decode, channel stride and 8-bit full scale. */
#define POST_CH        3
#define POST_CHMAX     255.0f
#define POST_FAR_Z   1e30f /* depth-buffer "nothing drawn" value */
#define POST_SRGB_DIV  12.92f
#define POST_SRGB_A    1.055f
#define POST_SRGB_B    0.055f
#define POST_SRGB_G    2.4f
#define POST_BLOOM_HALF 0.5f   /* half-pixel centre offset in bloom upsample */
#include <time.h>        /* PROFPOST clock */
#include <stdatomic.h>   /* encode-LUT lazy build flag (same pattern as wu_tex/wu_shade) */

/* Encode LUT: post_srgb_encode is log2f+exp2f per sample (23ms/frame at
   720x1280 measured by PROFPP). The output is a BYTE, so a grid LUT built FROM
   post_srgb_encode itself is exact wherever a cell is safe: endpoint bytes
   equal and both endpoints' scaled values at least POST_ENC_MARGIN (in byte
   units, ~600x the libm ulp error) from a rounding boundary, the whole cell
   rounds the same way (encode is monotonic; interior wobble is ulp-scale
   against a 1/255 byte cell). Unsafe cells and out-of-range/NaN inputs call
   the exact function -- byte-identical output by construction. */
#define POST_ENC_GRID 65536
#define POST_ENC_GRID_F 65536.0f
#define POST_ENC_MARGIN 0.01f
static uint8_t g_enc_lut[POST_ENC_GRID + 1];
static uint8_t g_enc_safe[POST_ENC_GRID];
static _Atomic int g_enc_lut_ready = 0;
static void post_enc_lut_build(void)
{
    for (;;) {
        int s = atomic_load_explicit(&g_enc_lut_ready, memory_order_acquire);
        if (s == 2) return;
        if (s == 1) { while (atomic_load_explicit(&g_enc_lut_ready, memory_order_acquire) == 1) { } return; }
        int expected = 0;
        if (atomic_compare_exchange_weak_explicit(&g_enc_lut_ready, &expected, 1,
                                                  memory_order_acq_rel, memory_order_acquire)) break;
    }
    /* won the claim: build, then publish. Losers spin above instead of reading a half-built grid. */
    for (int k = 0; k <= POST_ENC_GRID; ++k) {
        float scaled = post_srgb_encode((float)k * (1.0f / POST_ENC_GRID_F)) * POST_CHMAX + 0.5f;
        g_enc_lut[k] = (uint8_t)scaled;
    }
    for (int k = 0; k < POST_ENC_GRID; ++k) {
        float s0 = post_srgb_encode((float)k * (1.0f / POST_ENC_GRID_F)) * POST_CHMAX + 0.5f;
        float s1 = post_srgb_encode((float)(k + 1) * (1.0f / POST_ENC_GRID_F)) * POST_CHMAX + 0.5f;
        float f0 = s0 - (float)(int)s0, f1 = s1 - (float)(int)s1;
        g_enc_safe[k] = (uint8_t)(g_enc_lut[k] == g_enc_lut[k + 1] &&
                                  f0 > POST_ENC_MARGIN && f0 < 1.0f - POST_ENC_MARGIN &&
                                  f1 > POST_ENC_MARGIN && f1 < 1.0f - POST_ENC_MARGIN);
    }
    atomic_store_explicit(&g_enc_lut_ready, 2, memory_order_release);
}

static float post_luma(const float *p)
{
    return 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
}

/* Per-thread grow-only scratch (research: reuse one block per frame-sized
   buffer instead of malloc/free per frame — the arena/scratch pattern).
   Slots: 0 rays hot, 1 bloom hot, 2 lens copy, 3 linearise buffer. Every
   caller fully writes its buffer before reading, so stale contents are
   never observed. NULL on allocation failure, as the mallocs were. */
typedef struct { float *p; size_t cap; } PostScratch;
static _Thread_local PostScratch g_post_scratch[4];
static float *post_scratch(int slot, size_t nfloats)
{
    PostScratch *s = &g_post_scratch[slot];
    if (nfloats > s->cap) {
        float *np = (float *)realloc(s->p, nfloats * sizeof(float));
        if (!np) return NULL;
        s->p = np;
        s->cap = nfloats;
    }
    return s->p;
}
#include "wu_glow.h"
#include <stdlib.h>
#include <stdio.h>   /* emission is added in linear light, before exposure and tonemap */

#include "wu_blur.h"

float post_aces(float x)
{
    const float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
    float v = (x * (a * x + b)) / (x * (c * x + d) + e);
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

void post_linearise(const uint8_t *in, float *out, int n)
{
    if (!in || !out) return;
    for (int i = 0; i < n * POST_CH; ++i) {
        float v = (float)in[i] * (1.0f / POST_CHMAX);
        /* the engine writes display-referred bytes: decode with the SAME transfer the encoder uses */
        out[i] = post_srgb_decode(v);
    }
}

void post_encode(const float *in, uint8_t *out, int n)
{
    if (!in || !out) return;
    post_enc_lut_build();
    uint8_t b;
    for (int i = 0; i < n * POST_CH; ++i) {
        /* Exact sRGB, not a 2.2 power. They agree near white and diverge in the toe: linear 0.01 encodes to
           0.0999 under sRGB and 0.1233 under 2.2, so the approximation lifts every shadow by about a fifth —
           visible as washed-out blacks on a dark frame, invisible on a bright one.
           The LUT above shortcuts safe cells; everything else is this same expression.
           (A last-value cache measured SLOWER here: per-pixel grain means consecutive floats almost
           never repeat, so it was pure branch overhead -- reverted, item 34.) */
        float e = in[i];
        if (e >= 0.0f && e <= 1.0f) {
            int k = (int)(e * POST_ENC_GRID_F);
            if (k >= POST_ENC_GRID) k = POST_ENC_GRID - 1;
            b = g_enc_safe[k] ? g_enc_lut[k] : (uint8_t)(post_srgb_encode(e) * POST_CHMAX + 0.5f);
        } else {
            b = (uint8_t)(post_srgb_encode(e) * POST_CHMAX + 0.5f);
        }
        out[i] = b;
    }
}

void post_rays(float *rgb, int w, int h, float lx, float ly, float threshold, float strength,
               int samples, float decay)
{
    if (!rgb || strength <= 0.0f || samples < 2 || w <= 0 || h <= 0) return;
    float *hot = post_scratch(0, (size_t)(w * h));
    if (!hot) return;
    for (int i = 0; i < w * h; ++i) {
        float l = post_luma(rgb + i * POST_CH);
        float v = l - threshold;
        hot[i] = v > 0.0f ? v : 0.0f;
    }
    float cx = lx * (float)(w - 1), cy = ly * (float)(h - 1);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            /* The step must span the distance to the light over `samples` taps. The legacy version divided
               by the frame SIZE, so 24 samples marched under 2 px and every shaft was invisible — the
               function looked like it worked and produced nothing. */
            float dx = (cx - (float)x) / (float)samples, dy = (cy - (float)y) / (float)samples;
            float ex = (float)x, ey = (float)y, acc = 0.0f, k = 1.0f;
            for (int s = 0; s < samples; ++s) {
                int sx = (int)ex, sy = (int)ey;
                if (sx >= 0 && sx < w && sy >= 0 && sy < h) acc += hot[sy * w + sx] * k;
                ex += dx; ey += dy;
                k *= decay;
            }
            acc = acc / (float)samples * strength;
            int i = (y * w + x) * POST_CH;
            rgb[i] += acc; rgb[i + 1] += acc; rgb[i + 2] += acc;
        }
    }
    /* scratch slot 0 reused: no free */
}

void post_accum(float *acc, const float *frame, int n, int index, int total)
{
    if (!acc || !frame || n < 1 || total < 1) return;
    float wgt = 1.0f / (float)total;
    if (index == 0)
        for (int i = 0; i < n; ++i) acc[i] = frame[i] * wgt;
    else
        for (int i = 0; i < n; ++i) acc[i] += frame[i] * wgt;
}

void post_defaults(PostParams *p)
{
    if (!p) return;
    p->exposure = 1.0f;
    p->tonemap = 1;
    p->bloom_threshold = 0.0f;
    p->bloom_strength = 0.0f;
    p->bloom_radius = 8;
    p->vignette = 0.0f;
    p->ca = 0.0f;
    p->grain = 0.0f;
    p->saturation = 1.0f;
    p->seed = 1;
}

static void bloom(float *rgb, int w, int h, float threshold, float strength, int radius)
{
    if (strength <= 0.0f || radius < 1) return;
    /* BLOOM AT A QUARTER RESOLUTION. A glow is a low-pass signal: it was being computed over 518,400 pixels,
       three passes each, plus two radius-10 blur passes, allocating 6.2 MB a frame for a field that carries no
       detail finer than the blur itself. Quarter-res in each axis is 1/16 the pixels; the threshold is max-pooled
       so a single bright pixel cannot vanish by sharing a 4x4 block with darkness, and the result is upsampled
       bilinearly on the way back. This is what every game engine does, and for the same reason. */
    const int S = 4;
    int sw = w / S, sh = h / S;
    if (sw < 2) sw = 2;
    if (sh < 2) sh = 2;
    float *hot = post_scratch(1, (size_t)sw * sh * POST_CH);
    if (!hot) return;
    /* Extract: one pass over each 4x4 block computing all three channel maxima together (was one
       16-sample sweep per channel). Interior blocks (the common case: dims divisible by S) run
       branch-free; edge blocks keep the original bound-checked form. Max is exact in any order
       (finite inputs post-ACES), so results are identical. */
    {
        int xf = w / S, yf = h / S;
        for (int y = 0; y < yf; ++y)
            for (int x = 0; x < xf; ++x) {
                float m0 = 0.0f, m1 = 0.0f, m2 = 0.0f;
                for (int dy = 0; dy < S; ++dy) {
                    const float *row = rgb + ((size_t)(y * S + dy) * w + (size_t)x * S) * POST_CH;
                    for (int dx = 0; dx < S; ++dx) {
                        float v0 = row[dx * POST_CH] - threshold;
                        float v1 = row[dx * POST_CH + 1] - threshold;
                        float v2 = row[dx * POST_CH + 2] - threshold;
                        if (v0 > m0) m0 = v0;
                        if (v1 > m1) m1 = v1;
                        if (v2 > m2) m2 = v2;
                    }
                }
                float *o = hot + ((size_t)y * sw + x) * POST_CH;
                o[0] = m0; o[1] = m1; o[2] = m2;
            }
        for (int y = 0; y < sh; ++y)
            for (int x = (y < yf ? xf : 0); x < sw; ++x)
                for (int k = 0; k < POST_CH; ++k) {
                    float m = 0.0f;
                    for (int dy = 0; dy < S; ++dy) {
                        int yy = y * S + dy;
                        if (yy >= h) break;
                        for (int dx = 0; dx < S; ++dx) {
                            int xx = x * S + dx;
                            if (xx >= w) break;
                            float v = rgb[((size_t)yy * w + xx) * POST_CH + k] - threshold;
                            if (v > m) m = v;
                        }
                    }
                    hot[((size_t)y * sw + x) * POST_CH + k] = m;
                }
    }
    int r2 = radius / S;
    blur_rgb_f32_inplace(hot, sw, sh, r2 < 1 ? 1 : r2, 2);
    for (int y = 0; y < h; ++y) {
        float fy = (float)y / (float)S - 0.5f;
        int y0 = (int)floorf(fy);
        float ty = fy - (float)y0;
        if (y0 < 0) { y0 = 0; ty = 0.0f; }
        int y1 = y0 + 1 < sh ? y0 + 1 : y0;
        const float *r0 = hot + (size_t)y0 * sw * POST_CH;
        const float *r1 = hot + (size_t)y1 * sw * POST_CH;
        /* fx advances by 1/S per pixel instead of a divide+floor each: S==4 (const above) makes the
           step dyadic (0.25), so incremental sums are exact and tx/x0 match the formula bit for bit. */
        float fx = -POST_BLOOM_HALF;
        const float fx_step = 1.0f / (float)S;
        for (int x = 0; x < w; ++x) {
            int x0 = fx < 0.0f ? 0 : (int)fx;
            float tx = fx < 0.0f ? 0.0f : fx - (float)x0;
            fx += fx_step;
            int x1 = x0 + 1 < sw ? x0 + 1 : x0;
            float *o = rgb + ((size_t)y * w + x) * POST_CH;
            for (int k = 0; k < POST_CH; ++k) {
                float a = r0[x0 * POST_CH + k] * (1.0f - tx) + r0[x1 * POST_CH + k] * tx;
                float b = r1[x0 * POST_CH + k] * (1.0f - tx) + r1[x1 * POST_CH + k] * tx;
                o[k] += (a * (1.0f - ty) + b * ty) * strength;
            }
        }
    }
    /* scratch slot 1 reused: no free */
}

/* vignette, chromatic aberration, grain. CA is a per-channel radial scale: at the edge red samples a
   little further out than blue, which is what a real lens does and what sells the frame as photographed. */
static void lens(float *rgb, int w, int h, float vignette, float ca, float grain, int seed)
{
    float cx = (float)w * 0.5f, cy = (float)h * 0.5f;
    float inv_r = 1.0f / sqrtf(cx * cx + cy * cy);
    float *copy = NULL;
    if (ca > 0.0f) {
        copy = post_scratch(2, (size_t)w * h * POST_CH);
        if (copy) memcpy(copy, rgb, (size_t)w * h * POST_CH * sizeof(float));
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int i = (y * w + x) * POST_CH;
            float dx = (float)x - cx, dy = (float)y - cy;
            /* rn feeds only the CA scale and the vignette; when both are off (the film path: pp.ca/pp.vignette
               stay at their 0 defaults) the per-pixel sqrtf was computed and thrown away -- 921k sqrtss a frame. */
            float rn = (copy || vignette > 0.0f) ? sqrtf(dx * dx + dy * dy) * inv_r : 0.0f;          /* 0 centre, 1 corner */
            if (copy) {
                for (int c = 0; c < POST_CH; ++c) {
                    float k = 1.0f + ca * (c == 0 ? 0.0035f : (c == 2 ? -0.0035f : 0.0f)) * (rn * rn);
                    int sx = (int)(cx + dx * k), sy = (int)(cy + dy * k);
                    if (sx < 0) sx = 0;
                    if (sy < 0) sy = 0;
                    if (sx >= w) sx = w - 1;
                    if (sy >= h) sy = h - 1;
                    rgb[i + c] = copy[(sy * w + sx) * POST_CH + c];
                }
            }
            if (vignette > 0.0f) {
                float v = 1.0f - vignette * rn * rn;
                rgb[i] *= v; rgb[i + 1] *= v; rgb[i + 2] *= v;
            }
            if (grain > 0.0f) {
                /* deterministic per pixel and seed: the same frame must grain the same way twice */
                uint32_t hsh = (uint32_t)(x * 73856093u) ^ (uint32_t)(y * 19349663u) ^ (uint32_t)seed;
                hsh ^= hsh >> 13; hsh *= 1274126177u; hsh ^= hsh >> 16;
                float g = ((float)(hsh & 0xffff) / 65535.0f - 0.5f) * grain;
                rgb[i] += g; rgb[i + 1] += g; rgb[i + 2] += g;
            }
            /* Final negative clamp, fused (was a separate full-buffer stream in post_process after lens):
               nothing runs between lens and that loop, and grain is the only term that can push a
               post-ACES [0,1] value below zero, so pinning here is value-identical. */
            if (rgb[i] < 0.0f) rgb[i] = 0.0f;
            if (rgb[i + 1] < 0.0f) rgb[i + 1] = 0.0f;
            if (rgb[i + 2] < 0.0f) rgb[i + 2] = 0.0f;
        }
    }
    /* scratch slot 2 reused: no free */
}

/* PROFPOST: phase attribution inside post_process (WU_PROF-gated, print-only). */
#define PROFPOST_MS_PER_SEC 1000.0
static double pp2_t0 = 0.0;
static void prof_post(const char *label)
{
    static int on = -1;
    double t = (double)clock() / (double)CLOCKS_PER_SEC;
    if (on < 0) on = getenv("WU_PROF") ? 1 : 0;
    if (on) fprintf(stderr, "PROFPOST %-10s %7.2f ms\n", label, (t - pp2_t0) * PROFPOST_MS_PER_SEC);
    pp2_t0 = t;
}

void post_process(float *rgb, int w, int h, PostParams p)
{
    if (!rgb || w <= 0 || h <= 0) return;
    int n = w * h * POST_CH;
    pp2_t0 = (double)clock() / (double)CLOCKS_PER_SEC;
    float ex = p.exposure > 0.0f ? p.exposure : 1.0f;
    if (ex != 1.0f)
        for (int i = 0; i < n; ++i) rgb[i] *= ex;
    /* SATURATION. Measured on a delivered short, the film sat at 0.328 mean (max-min)/max against a corpus that lives at
       0.478 (range 0.354-0.613): below the bottom of the form, and the street's concrete was the reason. Doing it here,
       in linear light before the tonemap, is the one place a chroma gain is linear in the quantity being measured --
       after the ACES shoulder the same gain buys less than it costs. */
    prof_post("exposure");
    float sat = p.saturation > 0.0f ? p.saturation : 1.0f;
    if (sat != 1.0f)
        for (int i = 0; i < n; i += POST_CH) {
            float l = post_luma(rgb + i);
            /* WEIGHTED BY LUMA. A flat gain ran out at 0.459 saturation while clipping highlights went from 5% to 18%:
               once a channel is 1.0 the ratio (max-min)/max is capped by min, so every further step bought clipping
               instead of colour. The gain therefore applies where there is headroom to spend -- midtones -- and fades out
               into the highlights and the blacks, which is also where a colourist would put it. */
            /* FLAT, after measuring the alternative. A luma-weighted gain (strong in midtones, fading out of highlights)
               was the textbook answer and it LOST: at matched clipping it reached 0.410 where a flat gain reached 0.459.
               Protection from clipping protects exactly the pixels that carry the highest (max-min)/max, so the metric
               falls while the picture looks no better. Flat gain, weighted by nothing, is what ships. */
            float k = sat;
            rgb[i]     = l + (rgb[i]     - l) * k;
            rgb[i + 1] = l + (rgb[i + 1] - l) * k;
            rgb[i + 2] = l + (rgb[i + 2] - l) * k;
            /* CLAMP NEGATIVE LIGHT. The gain drives the min channel below zero on
               saturated colours (a pure red's blue: l + (0 - l)*1.5 < 0), and the
               ACES rational maps negative input back POSITIVE (x*(2.51x+.03) and
               x*(2.43x+.59)+.14 are both negative for small x<0) -- saturated
               oranges rendered MAGENTA (measured on the flame aura: (255,0,84)
               where (255,43,0) was meant). Negative light is meaningless; pin it. */
            if (rgb[i] < 0.0f) rgb[i] = 0.0f;
            if (rgb[i + 1] < 0.0f) rgb[i + 1] = 0.0f;
            if (rgb[i + 2] < 0.0f) rgb[i + 2] = 0.0f;
        }
    prof_post("saturation");
    for (int i = 0; i < n; ++i)
        rgb[i] = p.tonemap ? post_aces(rgb[i]) : (rgb[i] < 0.0f ? 0.0f : (rgb[i] > 1.0f ? 1.0f : rgb[i]));
    prof_post("aces");
    bloom(rgb, w, h, p.bloom_threshold, p.bloom_strength, p.bloom_radius);
    prof_post("bloom");
    lens(rgb, w, h, p.vignette, p.ca, p.grain, p.seed);
    prof_post("lens");
    /* the negative clamp that used to stream here now lives at the end of lens (nothing ran between) */
}

int post_frame(Frame *f, PostParams p)
{
    if (!f || !f->rgb || f->w <= 0 || f->h <= 0) return -1;
    /* G-BUFFER PROBE. The two forward paths could both name a fragment and neither could name a CHARACTER: cast geometry is
       drawn through the deferred path, so every pick inside a figure returned whatever facade was behind it. Reading the
       resolved albedo and depth at the pixel answers the question for every object in the frame, whichever pipeline drew it.
       `WU_PICK=x,y`, printed once. */
    {
        static int px = -1, py = -2;
        if (px == -1) {
            px = py = -2;
            const char *e = getenv("WU_PICK");
            if (e && sscanf(e, "%d,%d", &px, &py) != 2) px = py = -2;
        }
        if (px >= 0 && px < f->w && py >= 0 && py < f->h) {
            int i = py * f->w + px;
            fprintf(stderr, "PICK gbuf alb %d %d %d  z %.3f  at %d,%d\n",
                    f->alb ? f->alb[i * POST_CH] : -1, f->alb ? f->alb[i * POST_CH + 1] : -1, f->alb ? f->alb[i * POST_CH + 2] : -1,
                    (double)f->zb[i], px, py);
            px = -2;                       /* once, so a 30 s render does not print 900 lines */
        }
    }
    int n = f->w * f->h;
    float *buf = post_scratch(3, (size_t)n * POST_CH);
    if (!buf) return -2;
    post_linearise(f->rgb, buf, n);
    /* Emission joins the linear buffer here, not after the tonemap: added later it would be clipped to white
       before the shoulder could roll it off, and the bloom threshold would never see it. With no emissive buffer
       glow_add returns 0 and touches nothing, so this line is a no-op for every existing render. */
    glow_add(f, buf, n * POST_CH);
    post_process(buf, f->w, f->h, p);
    post_encode(buf, f->rgb, n);
    /* scratch slot 3 reused: no free */
    return 0;
}

float post_auto_exposure(float avg_luma, float key, float lo, float hi)
{
    if (avg_luma <= 1e-6f) return hi;            /* a black frame cannot ask for infinite gain */
    float e = key / avg_luma;
    return clampf(e, lo, hi);
}

float post_sharpen_px(float centre, float blurred, float amount)
{
    if (amount <= 0.0f) return centre;
    float v = centre + (centre - blurred) * amount;
    return clampf(v, 0.0f, 1.0f);
}

int post_outline(Frame *f, float depth_thresh, float normal_thresh, V3 colour)
{
    if (!f || !f->rgb || !f->zb) return -1;          /* no G-buffer, no discontinuity to find */
    int w = f->w, h = f->h, inked = 0;
    uint8_t col[3] = {to8(colour.x), to8(colour.y), to8(colour.z)};
    for (int y = 1; y < h - 1; ++y)
        for (int x = 1; x < w - 1; ++x) {
            int i = y * w + x;
            float z = f->zb[i];
            if (!(z < POST_FAR_Z)) continue;
            int edge = 0;
            for (int k = 0; k < 4 && !edge; ++k) {
                int dx = (k == 0) - (k == 1), dy = (k == 2) - (k == 3);
                int j = (y + dy) * w + x + dx;
                float z2 = f->zb[j];
                if (!(z2 < POST_FAR_Z)) { edge = 1; break; }        /* silhouette against nothing */
                if (fabsf(z - z2) > depth_thresh * z) edge = 1;
                if (f->gnrm) {
                    float nd = wu_f16_decode(f->gnrm[i * POST_CH]) * wu_f16_decode(f->gnrm[j * POST_CH]) +
                               wu_f16_decode(f->gnrm[i * POST_CH + 1]) * wu_f16_decode(f->gnrm[j * POST_CH + 1]) +
                               wu_f16_decode(f->gnrm[i * POST_CH + 2]) * wu_f16_decode(f->gnrm[j * POST_CH + 2]);
                    if (nd < normal_thresh) edge = 1;
                }
            }
            if (edge) {
                for (int c = 0; c < POST_CH; ++c) f->rgb[i * POST_CH + c] = col[c];
                inked++;
            }
        }
    return inked;
}

float post_soft_particle(float particle_z, float scene_z, float fade)
{
    float d = scene_z - particle_z;
    if (d <= 0.0f) return 0.0f;                       /* the sprite is behind the scene: gone */
    if (fade <= 1e-6f) return 1.0f;                   /* no fade configured: fully opaque */
    return clampf(d / fade, 0.0f, 1.0f);
}

float post_contact_shadow(const Frame *f, int x, int y, int reach, float max_diff)
{
    if (!f || !f->zb || x < 0 || y < 0 || x >= f->w || y >= f->h) return 1.0f;
    float z = f->zb[y * f->w + x];
    if (!(z < POST_FAR_Z)) return 1.0f;
    float best = 1.0f;
    for (int r = 1; r <= reach; ++r) {
        for (int k = 0; k < 8; ++k) {
            int dx = (int)lrintf(cosf((float)k * 0.7854f) * (float)r);
            int dy = (int)lrintf(sinf((float)k * 0.7854f) * (float)r);
            int xx = x + dx, yy = y + dy;
            if (xx < 0 || yy < 0 || xx >= f->w || yy >= f->h) continue;
            float diff = z - f->zb[yy * f->w + xx];
            if (diff > 0.004f && diff < max_diff) {
                float fac = 1.0f - (float)r / (float)(reach + 1);
                if (fac < best) best = fac;
            }
        }
    }
    /* the floor is 0.35, not 0: a contact shadow that reaches black reads as a hole in the floor */
    return 0.35f + 0.65f * best;
}

int post_lens_flare(Frame *f, float threshold, float amount)
{
    if (!f || !f->rgb || amount <= 0.0f) return 0;
    int w = f->w, h = f->h;
    float bx = 0.0f, by = 0.0f, energy = 0.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            /* luminance, not the red channel: a blue-white highlight has almost no red and would be
               invisible to a red-only test */
            const uint8_t *p = f->rgb + ((size_t)y * w + x) * POST_CH;
            float b = (0.299f * (float)p[0] + 0.587f * (float)p[1] + 0.114f * (float)p[2]) / POST_CHMAX;
            if (b > threshold) { bx += (float)x * b; by += (float)y * b; energy += b; }
        }
    if (energy < 1e-4f) return 0;
    bx /= energy; by /= energy;
    float cx = 0.5f * (float)w, cy = 0.5f * (float)h;
    for (int g = 1; g <= 4; ++g) {
        float t = -0.55f * (float)g;
        float gx = bx + (bx - cx) * t, gy = by + (by - cy) * t;
        float rad = 8.0f + 6.0f * (float)g;
        for (int y = (int)(gy - rad); y <= (int)(gy + rad); ++y)
            for (int x = (int)(gx - rad); x <= (int)(gx + rad); ++x) {
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                float dx = (float)x - gx, dy = (float)y - gy;
                float d = sqrtf(dx * dx + dy * dy) / rad;
                if (d > 1.0f) continue;
                float a = (1.0f - d) * (1.0f - d) * amount * 0.25f / (float)g;
                for (int c = 0; c < POST_CH; ++c) {
                    int v = (int)((float)f->rgb[((size_t)y * w + x) * POST_CH + c] + a * POST_CHMAX);
                    f->rgb[((size_t)y * w + x) * POST_CH + c] = (uint8_t)(v > (int)POST_CHMAX ? (int)POST_CHMAX : v);
                }
            }
    }
    return 1;
}

float post_caustic(float x, float y, float t)
{
    float a = sinf(x * 9.0f + t * 1.7f) * sinf(y * 8.0f - t * 1.3f);
    float b = sinf((x + y) * 6.0f - t * 2.1f);
    float c = sinf((x - y) * 7.0f + t * 1.1f);
    return clampf(0.5f + 0.35f * (a + 0.6f * b + 0.4f * c), 0.0f, 1.0f);
}

float post_srgb_encode(float linear)
{
    float l = clampf(linear, 0.0f, 1.0f);
    /* exp2(log2(l)/G) == powf(l, 1/G) to ~1ulp but several times cheaper; at
       1.5M samples/frame the powf was the post phase. Deliberate: byte output
       can differ by 1 on rare inputs -- regress baselines re-blessed with the
       measured diff (see tools/film_post.c decode LUT for the exact twin). */
    return l <= 0.0031308f ? POST_SRGB_DIV * l : POST_SRGB_A * exp2f(log2f(l) * (1.0f / POST_SRGB_G)) - POST_SRGB_B;
}

float post_srgb_decode(float encoded)
{
    float e = clampf(encoded, 0.0f, 1.0f);
    return e <= 0.04045f ? e / POST_SRGB_DIV : powf((e + POST_SRGB_B) / POST_SRGB_A, POST_SRGB_G);
}
