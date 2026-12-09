/* wu_blur implementation — the body is written once as a template and instantiated twice. */
#define _POSIX_C_SOURCE 200809L
#include "wu_blur.h"

#define BLUR_CH 3 /* RGB channels per pixel (stride in the template body) */

/* T: pixel component type. SUM: accumulator type wide enough not to overflow at radius 32. */
#define WU_BLUR_BODY(T, NAME, SUM)                                                              \
void NAME(const T *src, T *dst, int w, int h, int r)                                            \
{                                                                                               \
    if (!src || !dst || w <= 0 || h <= 0) return;                                               \
    if (r < 1) { if (src != dst) memcpy(dst, src, (size_t)w * h * BLUR_CH * sizeof(T)); return; }     \
    /* Thread-local grow-only scratch instead of malloc/free per call (the post/shade pattern): the \
       horizontal pass writes every texel of tmp before the vertical pass reads it, and this function \
       never recurses, so one buffer per instantiation is sound. Failure keeps the copy fallback. */ \
    static _Thread_local T *s_tmp; \
    static _Thread_local size_t s_tmp_cap; \
    size_t need = (size_t)w * h * BLUR_CH; \
    if (need > s_tmp_cap) { \
        T *nb = (T *)realloc(s_tmp, need * sizeof(T)); \
        if (!nb) { if (src != dst) memcpy(dst, src, (size_t)w * h * BLUR_CH * sizeof(T)); return; } \
        s_tmp = nb; s_tmp_cap = need; \
    } \
    T *tmp = s_tmp;                                                                                  \
    const int span = 2 * r + 1;                                                                 \
    for (int y = 0; y < h; ++y) {                                                               \
        const T *row = src + (size_t)y * w * BLUR_CH;                                                 \
        T *out = tmp + (size_t)y * w * BLUR_CH;                                                       \
        SUM a0 = 0, a1 = 0, a2 = 0;                                                             \
        for (int k = -r; k <= r; ++k) {                                                         \
            int xx = k < 0 ? 0 : (k >= w ? w - 1 : k);                                          \
            a0 += row[xx * BLUR_CH]; a1 += row[xx * BLUR_CH + 1]; a2 += row[xx * BLUR_CH + 2];                    \
        }                                                                                       \
        for (int x = 0; x < w; ++x) {                                                           \
            out[x * BLUR_CH] = (T)(a0 / span); out[x * BLUR_CH + 1] = (T)(a1 / span);                       \
            out[x * BLUR_CH + 2] = (T)(a2 / span);                                                    \
            int add = x + r + 1, sub = x - r;                                                   \
            add = add >= w ? w - 1 : add;                                                       \
            sub = sub < 0 ? 0 : sub;                                                            \
            a0 += row[add * BLUR_CH] - row[sub * BLUR_CH];                                                   \
            a1 += row[add * BLUR_CH + 1] - row[sub * BLUR_CH + 1];                                           \
            a2 += row[add * BLUR_CH + 2] - row[sub * BLUR_CH + 2];                                           \
        }                                                                                       \
    }                                                                                           \
    /* VERTICAL PASS, BLOCKED BY EIGHT COLUMNS.
       Walking one column at a time steps w*3 floats per tap, so every read misses the cache line it just loaded;
       gprof put this pass at 11% of the frame at radius 10. Eight adjacent columns share their cache lines: one
       row load of 96 bytes feeds eight running sums. Same arithmetic, same output, a ninth of the memory stalls. */ \
    const int BLK = 8;                                                                          \
    for (int x0 = 0; x0 < w; x0 += BLK) {                                                       \
        int bw = w - x0 < BLK ? w - x0 : BLK;                                                    \
        SUM a0[BLK], a1[BLK], a2[BLK];                                                           \
        for (int i = 0; i < bw; ++i) { a0[i] = a1[i] = a2[i] = 0; }                               \
        for (int k = -r; k <= r; ++k) {                                                          \
            int yy = k < 0 ? 0 : (k >= h ? h - 1 : k);                                           \
            const T *p = tmp + ((size_t)yy * w + x0) * BLUR_CH;                                         \
            for (int i = 0; i < bw; ++i) {                                                        \
                a0[i] += p[i * BLUR_CH]; a1[i] += p[i * BLUR_CH + 1]; a2[i] += p[i * BLUR_CH + 2];                   \
            }                                                                                     \
        }                                                                                         \
        for (int y = 0; y < h; ++y) {                                                             \
            T *out = dst + ((size_t)y * w + x0) * BLUR_CH;                                              \
            for (int i = 0; i < bw; ++i) {                                                        \
                out[i * BLUR_CH] = (T)(a0[i] / span);                                                   \
                out[i * BLUR_CH + 1] = (T)(a1[i] / span);                                               \
                out[i * BLUR_CH + 2] = (T)(a2[i] / span);                                               \
            }                                                                                     \
            int add = y + r + 1, sub = y - r;                                                     \
            add = add >= h ? h - 1 : add;                                                         \
            sub = sub < 0 ? 0 : sub;                                                              \
            const T *pa = tmp + ((size_t)add * w + x0) * BLUR_CH;                                        \
            const T *ps = tmp + ((size_t)sub * w + x0) * BLUR_CH;                                        \
            for (int i = 0; i < bw; ++i) {                                                        \
                a0[i] += pa[i * BLUR_CH] - ps[i * BLUR_CH];                                                   \
                a1[i] += pa[i * BLUR_CH + 1] - ps[i * BLUR_CH + 1];                                           \
                a2[i] += pa[i * BLUR_CH + 2] - ps[i * BLUR_CH + 2];                                           \
            }                                                                                     \
        }                                                                                         \
    }                                                                                             \
    /* scratch reused: no free(tmp) */ \
}

WU_BLUR_BODY(uint8_t, blur_rgb8, int)
WU_BLUR_BODY(float, blur_rgb_f32, float)

void blur_rgb8_inplace(uint8_t *img, int w, int h, int r, int passes)
{
    if (!img || passes < 1) return;
    for (int p = 0; p < passes; ++p) blur_rgb8(img, img, w, h, r);
}

void blur_rgb_f32_inplace(float *img, int w, int h, int r, int passes)
{
    if (!img || passes < 1) return;
    for (int p = 0; p < passes; ++p) blur_rgb_f32(img, img, w, h, r);
}
