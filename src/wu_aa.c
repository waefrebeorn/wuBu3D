/* wu_aa implementation. */
#include "wu_aa.h"

/* AA constants (values unchanged). */
#define AA_CH    3      /* RGB byte stride / channel count */
#define AA_CHMAX 255.0f /* 8-bit full scale */
#include <string.h>
#include <stdlib.h>

static float lum8(const uint8_t *p)
{
    return (0.299f * (float)p[0] + 0.587f * (float)p[1] + 0.114f * (float)p[2]) / AA_CHMAX;
}

float aa_coverage(float edge_sd, int samples)
{
    static const float grid4[4] = {-0.375f, -0.125f, 0.125f, 0.375f};
    static const float grid8[8] = {-0.4375f, -0.3125f, -0.1875f, -0.0625f,
                                    0.0625f,  0.1875f,  0.3125f,  0.4375f};
    int n = samples >= 8 ? 8 : (samples >= 4 ? 4 : 1);
    const float *g = n == 8 ? grid8 : grid4;
    int inside = 0;
    for (int i = 0; i < n; ++i) {
        float o = (n == 1) ? 0.0f : g[i];
        if (edge_sd + o > 0.0f) inside++;
    }
    return (float)inside / (float)n;
}

void aa_fxaa(Frame *f, float thresh)
{
    if (!f || !f->rgb || f->w < 3 || f->h < 3) return;
    int w = f->w, h = f->h;
    uint8_t *src = (uint8_t *)malloc((size_t)w * h * AA_CH);
    if (!src) return;
    memcpy(src, f->rgb, (size_t)w * h * AA_CH);
    float gate = 0.08f * (thresh > 0.0f ? thresh : 1.0f);
    for (int y = 1; y < h - 1; ++y)
        for (int x = 1; x < w - 1; ++x) {
            const uint8_t *p = src + ((size_t)y * w + x) * AA_CH;
            float lc = lum8(p);
            float ln = lum8(src + ((size_t)(y - 1) * w + x) * AA_CH);
            float ls = lum8(src + ((size_t)(y + 1) * w + x) * AA_CH);
            float lw = lum8(src + ((size_t)y * w + x - 1) * AA_CH);
            float le = lum8(src + ((size_t)y * w + x + 1) * AA_CH);
            float mn = fminf(lc, fminf(fminf(ln, ls), fminf(lw, le)));
            float mx = fmaxf(lc, fmaxf(fmaxf(ln, ls), fmaxf(lw, le)));
            if (mx - mn < gate) continue;                       /* flat: untouched */
            /* A vertical edge (left black, right white) has SMALL vertical difference and LARGE horizontal
               difference, so the small one identifies the edge's own direction — and you must blend ACROSS
               it, not along it. The legacy named this `horizontal` and blended along the vertical when the
               edge was vertical, which averaged every pixel with two pixel-identical neighbours and left
               the seam exactly as it found it. Measured: left 0 | edge 255 | right 255, unchanged. */
            int edge_is_vertical = fabsf(ln - ls) < fabsf(lw - le);
            uint8_t *o = f->rgb + ((size_t)y * w + x) * AA_CH;
            for (int c = 0; c < AA_CH; ++c) {
                int a = edge_is_vertical ? src[((size_t)y * w + x - 1) * AA_CH + c]
                                         : src[((size_t)(y - 1) * w + x) * AA_CH + c];
                int b = edge_is_vertical ? src[((size_t)y * w + x + 1) * AA_CH + c]
                                         : src[((size_t)(y + 1) * w + x) * AA_CH + c];
/* 4/6 own, 1/6 each neighbour, not 2/4 + 1/4 + 1/4. An even blend made every silhouette pixel half its
                   neighbour's colour, so a teal torso against a bright sky got a 1-pixel CYAN bar along its top edge —
                   the "weird line over everything" — and a dark object against a light wall got a pale rim.
                   Weighting the pixel's own colour keeps the edge soft without inventing a lighter contour. */
                o[c] = (uint8_t)((p[c] * 4 + a + b) / 6);
            }
        }
    free(src);
}

void aa_taa(Frame *out, const Frame *cur, const Frame *prev, const float *mv,
            float feedback, float clamp_col)
{
    if (!out || !cur || !prev || !out->rgb || !cur->rgb || !prev->rgb) return;
    if (out->w != cur->w || out->h != cur->h || prev->w != cur->w || prev->h != cur->h) return;
    int w = cur->w, h = cur->h;
    float lim = clampf(clamp_col, 0.0f, 1.0f) * AA_CHMAX;
    float fb = clampf(feedback, 0.0f, 0.95f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            int sx = x, sy = y;
            if (mv) {
                sx = (int)((float)x - mv[i * 2] + 0.5f);
                sy = (int)((float)y - mv[i * 2 + 1] + 0.5f);
                sx = sx < 0 ? 0 : (sx >= w ? w - 1 : sx);
                sy = sy < 0 ? 0 : (sy >= h ? h - 1 : sy);
            }
            const uint8_t *c = cur->rgb + (size_t)i * AA_CH;
            const uint8_t *p = prev->rgb + ((size_t)sy * w + sx) * AA_CH;
            uint8_t *o = out->rgb + (size_t)i * AA_CH;
            for (int k = 0; k < AA_CH; ++k) {
                float d = fabsf((float)c[k] - (float)p[k]);
                float hist = d > lim ? (float)c[k] : (float)p[k];    /* reject stale history */
                float v = (float)c[k] * (1.0f - fb) + hist * fb;
                o[k] = (uint8_t)(clampf(v, 0.0f, AA_CHMAX) + 0.5f);
            }
        }
}
