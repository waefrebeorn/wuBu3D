/* wu_denoise implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_denoise.h"

/* Defaults shared by denoise_defaults() and denoise_frame()'s fallbacks (values unchanged). */
#define DEN_DEFAULT_SIGMA  10.0f
#define DEN_DEFAULT_SCALES 3
#define DEN_DEFAULT_CHROMA 1.8f
#define DEN_CHMAX          255.0f
#define DEN_CH             3 /* RGB stride in the denoise passes */

static const float K5[5] = {1.0f / 16.0f, 4.0f / 16.0f, 6.0f / 16.0f, 4.0f / 16.0f, 1.0f / 16.0f};

void denoise_defaults(DenoiseParams *p)
{
    if (!p) return;
    p->sigma = DEN_DEFAULT_SIGMA;
    p->scales = DEN_DEFAULT_SCALES;
    p->chroma_sigma = DEN_DEFAULT_CHROMA;
    p->keep = 0.15f;
}

/* one à-trous pass, separable, with a bilateral weight driven by the luma guide */
static void atrous(float *plane, const float *guide, int w, int h, int step, float sigma)
{
    float *tmp = (float *)malloc((size_t)w * h * sizeof(float));
    if (!tmp) return;
    float inv2s = 1.0f / (2.0f * sigma * sigma + 1e-6f);

    for (int y = 0; y < h; ++y)                       /* horizontal */
        for (int x = 0; x < w; ++x) {
            float acc = 0.0f, wsum = 0.0f;
            float gc = guide[y * w + x];
            for (int t = -2; t <= 2; ++t) {
                int sx = x + t * step;
                if (sx < 0) sx = 0;
                if (sx >= w) sx = w - 1;
                float gd = guide[y * w + sx] - gc;
                float wgt = K5[t + 2] * expf(-gd * gd * inv2s);
                acc += plane[y * w + sx] * wgt;
                wsum += wgt;
            }
            tmp[y * w + x] = wsum > 1e-8f ? acc / wsum : plane[y * w + x];
        }
    for (int y = 0; y < h; ++y)                       /* vertical */
        for (int x = 0; x < w; ++x) {
            float acc = 0.0f, wsum = 0.0f;
            float gc = guide[y * w + x];
            for (int t = -2; t <= 2; ++t) {
                int sy = y + t * step;
                if (sy < 0) sy = 0;
                if (sy >= h) sy = h - 1;
                float gd = guide[sy * w + x] - gc;
                float wgt = K5[t + 2] * expf(-gd * gd * inv2s);
                acc += tmp[sy * w + x] * wgt;
                wsum += wgt;
            }
            plane[y * w + x] = wsum > 1e-8f ? acc / wsum : tmp[y * w + x];
        }
    free(tmp);
}

int denoise_frame(Frame *f, DenoiseParams p)
{
    if (!f || !f->rgb || f->w < 3 || f->h < 3) return -1;
    int n = f->w * f->h;
    float *Y = (float *)malloc((size_t)n * sizeof(float));
    float *Cb = (float *)malloc((size_t)n * sizeof(float));
    float *Cr = (float *)malloc((size_t)n * sizeof(float));
    float *Y0 = (float *)malloc((size_t)n * sizeof(float));
    if (!Y || !Cb || !Cr || !Y0) { free(Y); free(Cb); free(Cr); free(Y0); return -2; }

    for (int i = 0; i < n; ++i) {
        float r = (float)f->rgb[i * DEN_CH], g = (float)f->rgb[i * DEN_CH + 1], b = (float)f->rgb[i * DEN_CH + 2];
        Y[i] = 0.299f * r + 0.587f * g + 0.114f * b;
        Cb[i] = -0.168736f * r - 0.331264f * g + 0.5f * b;
        Cr[i] = 0.5f * r - 0.418688f * g - 0.081312f * b;
        Y0[i] = Y[i];
    }

    float sigma = p.sigma > 0.0f ? p.sigma : DEN_DEFAULT_SIGMA;
    int scales = p.scales > 0 ? p.scales : DEN_DEFAULT_SCALES;
    if (scales > 6) scales = 6;
    for (int s = 0; s < scales; ++s) {
        int step = 1 << s;
        atrous(Y, Y0, f->w, f->h, step, sigma);
        atrous(Cb, Y0, f->w, f->h, step, sigma * (p.chroma_sigma > 0.0f ? p.chroma_sigma : DEN_DEFAULT_CHROMA));
        atrous(Cr, Y0, f->w, f->h, step, sigma * (p.chroma_sigma > 0.0f ? p.chroma_sigma : DEN_DEFAULT_CHROMA));
    }

    float keep = clampf(p.keep, 0.0f, 1.0f);
    for (int i = 0; i < n; ++i) {
        float y = Y0[i] * keep + Y[i] * (1.0f - keep);
        float cb = Cb[i], cr = Cr[i];
        float r = y + 1.402f * cr;
        float g = y - 0.344136f * cb - 0.714136f * cr;
        float b = y + 1.772f * cb;
        f->rgb[i * DEN_CH] = (uint8_t)(clampf(r, 0.0f, DEN_CHMAX) + 0.5f);
        f->rgb[i * DEN_CH + 1] = (uint8_t)(clampf(g, 0.0f, DEN_CHMAX) + 0.5f);
        f->rgb[i * DEN_CH + 2] = (uint8_t)(clampf(b, 0.0f, DEN_CHMAX) + 0.5f);
    }
    free(Y); free(Cb); free(Cr); free(Y0);
    return 0;
}
