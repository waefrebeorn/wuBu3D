/* wu_dof implementation: separable running-sum blur at three radii, composited by CoC. */
#define _POSIX_C_SOURCE 200809L
#include "wu_dof.h"

#include <stdio.h>
#include <string.h>

#define FAR_Z 1e29f

static inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

int dof_level_radius(DofParams p, int level)
{
    if (p.levels <= 0) return 0;
    if (level <= 0) return 1;
    int n = p.levels > WU_DOF_LEVELS ? WU_DOF_LEVELS : p.levels;
    if (level >= n) return (int)(p.max_radius + 0.5f);
    /* geometric spacing: each level is roughly twice the previous radius */
    float t = (float)level / (float)(n - 1);
    return (int)(1.0f + powf(p.max_radius, t) + 0.5f);
}

float dof_coc(const Frame *f, int x, int y, DofParams p)
{
    if (!f->zb) return 0.0f;
    if (x < 0 || y < 0 || x >= f->w || y >= f->h) return 0.0f;   /* off-frame has no circle of confusion */
    float z = f->zb[y * f->w + x];
    if (z >= FAR_Z || z <= 0.0f) return 1.0f;   /* nothing there: the sky is always at infinity */
    float band = p.band > 1e-4f ? p.band : 1e-4f;
    return clamp01(fabsf(z - p.focus_z) / band);
}

/* one separable box blur of `src` into `dst`, radius r, both w*h*3. Horizontal then vertical. */
static void box_blur(const uint8_t *src, uint8_t *dst, int w, int h, int r)
{
    if (r < 1) { memcpy(dst, src, (size_t)w * h * 3); return; }
    uint8_t *tmp = malloc((size_t)w * h * 3);
    if (!tmp) { memcpy(dst, src, (size_t)w * h * 3); return; }
    int span = 2 * r + 1;

    /* horizontal */
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = src + (size_t)y * w * 3;
        uint8_t *out = tmp + (size_t)y * w * 3;
        int sr = 0, sg = 0, sb = 0;
        for (int k = -r; k <= r; ++k) {
            int xx = k < 0 ? 0 : (k >= w ? w - 1 : k);
            sr += row[xx * 3]; sg += row[xx * 3 + 1]; sb += row[xx * 3 + 2];
        }
        for (int x = 0; x < w; ++x) {
            out[x * 3] = (uint8_t)(sr / span);
            out[x * 3 + 1] = (uint8_t)(sg / span);
            out[x * 3 + 2] = (uint8_t)(sb / span);
            int add = x + r + 1, sub = x - r;
            add = add >= w ? w - 1 : add;
            sub = sub < 0 ? 0 : sub;
            sr += row[add * 3] - row[sub * 3];
            sg += row[add * 3 + 1] - row[sub * 3 + 1];
            sb += row[add * 3 + 2] - row[sub * 3 + 2];
        }
    }
    /* vertical */
    for (int x = 0; x < w; ++x) {
        int sr = 0, sg = 0, sb = 0;
        for (int k = -r; k <= r; ++k) {
            int yy = k < 0 ? 0 : (k >= h ? h - 1 : k);
            const uint8_t *p = tmp + ((size_t)yy * w + x) * 3;
            sr += p[0]; sg += p[1]; sb += p[2];
        }
        for (int y = 0; y < h; ++y) {
            uint8_t *out = dst + ((size_t)y * w + x) * 3;
            out[0] = (uint8_t)(sr / span);
            out[1] = (uint8_t)(sg / span);
            out[2] = (uint8_t)(sb / span);
            int add = y + r + 1, sub = y - r;
            add = add >= h ? h - 1 : add;
            sub = sub < 0 ? 0 : sub;
            const uint8_t *pa = tmp + ((size_t)add * w + x) * 3;
            const uint8_t *ps = tmp + ((size_t)sub * w + x) * 3;
            sr += pa[0] - ps[0];
            sg += pa[1] - ps[1];
            sb += pa[2] - ps[2];
        }
    }
    free(tmp);
}

int dof_pass(Frame *f, DofParams p)
{
    if (!f->rgb || !f->zb || f->w <= 0 || f->h <= 0) return 0;
    int w = f->w, h = f->h, n = w * h * 3;
    int levels = p.levels < 1 ? 1 : (p.levels > WU_DOF_LEVELS ? WU_DOF_LEVELS : p.levels);

    uint8_t *lvl[WU_DOF_LEVELS] = {0};
    for (int i = 0; i < levels; ++i) {
        lvl[i] = malloc((size_t)n);
        if (!lvl[i]) {
            for (int k = 0; k < i; ++k) free(lvl[k]);
            return 0;
        }
        box_blur(f->rgb, lvl[i], w, h, dof_level_radius(p, i));
    }

    uint8_t *out = malloc((size_t)n);
    if (!out) {
        for (int i = 0; i < levels; ++i) free(lvl[i]);
        return 0;
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float coc = dof_coc(f, x, y, p);
            int i = y * w + x;
            /* A blur narrower than a pixel is not a blur: without this, a CoC of 0.01 blended 1.6% of a
               radius-3 buffer and moved edge pixels by 19 levels — visible as a shimmer on a surface that
               is supposed to be in focus. */
            if (coc * p.max_radius < 0.75f) {
                out[i * 3] = f->rgb[i * 3];
                out[i * 3 + 1] = f->rgb[i * 3 + 1];
                out[i * 3 + 2] = f->rgb[i * 3 + 2];
                continue;
            }
            if (levels == 1 || coc <= 0.0f) {
                out[i * 3] = f->rgb[i * 3];
                out[i * 3 + 1] = f->rgb[i * 3 + 1];
                out[i * 3 + 2] = f->rgb[i * 3 + 2];
                continue;
            }
            /* place the CoC on the level ladder and lerp the two neighbours */
            float t = coc * (float)(levels - 1);
            int li = (int)t;
            if (li >= levels - 1) li = levels - 2;
            float f2 = t - (float)li;
            const uint8_t *a = (li < 0) ? f->rgb : lvl[li];
            const uint8_t *b = lvl[li + 1];
            for (int c = 0; c < 3; ++c) {
                float va = (float)a[i * 3 + c], vb = (float)b[i * 3 + c];
                out[i * 3 + c] = (uint8_t)(va + (vb - va) * f2 + 0.5f);
            }
        }
    }

    memcpy(f->rgb, out, (size_t)n);
    free(out);
    for (int i = 0; i < levels; ++i) free(lvl[i]);
    return 1;
}
