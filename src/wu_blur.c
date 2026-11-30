/* wu_blur implementation — the body is written once as a template and instantiated twice. */
#define _POSIX_C_SOURCE 200809L
#include "wu_blur.h"

/* T: pixel component type. SUM: accumulator type wide enough not to overflow at radius 32. */
#define WU_BLUR_BODY(T, NAME, SUM)                                                              \
void NAME(const T *src, T *dst, int w, int h, int r)                                            \
{                                                                                               \
    if (!src || !dst || w <= 0 || h <= 0) return;                                               \
    if (r < 1) { if (src != dst) memcpy(dst, src, (size_t)w * h * 3 * sizeof(T)); return; }     \
    T *tmp = (T *)malloc((size_t)w * h * 3 * sizeof(T));                                        \
    if (!tmp) { if (src != dst) memcpy(dst, src, (size_t)w * h * 3 * sizeof(T)); return; }      \
    const int span = 2 * r + 1;                                                                 \
    for (int y = 0; y < h; ++y) {                                                               \
        const T *row = src + (size_t)y * w * 3;                                                 \
        T *out = tmp + (size_t)y * w * 3;                                                       \
        SUM a0 = 0, a1 = 0, a2 = 0;                                                             \
        for (int k = -r; k <= r; ++k) {                                                         \
            int xx = k < 0 ? 0 : (k >= w ? w - 1 : k);                                          \
            a0 += row[xx * 3]; a1 += row[xx * 3 + 1]; a2 += row[xx * 3 + 2];                    \
        }                                                                                       \
        for (int x = 0; x < w; ++x) {                                                           \
            out[x * 3] = (T)(a0 / span); out[x * 3 + 1] = (T)(a1 / span);                       \
            out[x * 3 + 2] = (T)(a2 / span);                                                    \
            int add = x + r + 1, sub = x - r;                                                   \
            add = add >= w ? w - 1 : add;                                                       \
            sub = sub < 0 ? 0 : sub;                                                            \
            a0 += row[add * 3] - row[sub * 3];                                                   \
            a1 += row[add * 3 + 1] - row[sub * 3 + 1];                                           \
            a2 += row[add * 3 + 2] - row[sub * 3 + 2];                                           \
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
            const T *p = tmp + ((size_t)yy * w + x0) * 3;                                         \
            for (int i = 0; i < bw; ++i) {                                                        \
                a0[i] += p[i * 3]; a1[i] += p[i * 3 + 1]; a2[i] += p[i * 3 + 2];                   \
            }                                                                                     \
        }                                                                                         \
        for (int y = 0; y < h; ++y) {                                                             \
            T *out = dst + ((size_t)y * w + x0) * 3;                                              \
            for (int i = 0; i < bw; ++i) {                                                        \
                out[i * 3] = (T)(a0[i] / span);                                                   \
                out[i * 3 + 1] = (T)(a1[i] / span);                                               \
                out[i * 3 + 2] = (T)(a2[i] / span);                                               \
            }                                                                                     \
            int add = y + r + 1, sub = y - r;                                                     \
            add = add >= h ? h - 1 : add;                                                         \
            sub = sub < 0 ? 0 : sub;                                                              \
            const T *pa = tmp + ((size_t)add * w + x0) * 3;                                        \
            const T *ps = tmp + ((size_t)sub * w + x0) * 3;                                        \
            for (int i = 0; i < bw; ++i) {                                                        \
                a0[i] += pa[i * 3] - ps[i * 3];                                                   \
                a1[i] += pa[i * 3 + 1] - ps[i * 3 + 1];                                           \
                a2[i] += pa[i * 3 + 2] - ps[i * 3 + 2];                                           \
            }                                                                                     \
        }                                                                                         \
    }                                                                                             \
    free(tmp);                                                                                  \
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
