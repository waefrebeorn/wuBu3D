/* wu_dof implementation: separable running-sum blur at three radii, composited by CoC. */
#define _POSIX_C_SOURCE 200809L
#include "wu_dof.h"
#include "wu_num.h"
#include "wu_blur.h"

#include <string.h>

#define FAR_Z 1e29f
#define DOF_CH 3 /* RGB stride: pixel copy and blend passes */

/* copy one pixel unchanged (both early-outs in the gather pass) */
static void dof_copy_px(uint8_t *out, const uint8_t *rgb, int i)
{
    out[i * DOF_CH] = rgb[i * DOF_CH];
    out[i * DOF_CH + 1] = rgb[i * DOF_CH + 1];
    out[i * DOF_CH + 2] = rgb[i * DOF_CH + 2];
}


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
    return wu_clamp01(fabsf(z - p.focus_z) / band);
}

int dof_pass(Frame *f, DofParams p)
{
    return dof_pass_stats(f, p, NULL);
}

int dof_pass_stats(Frame *f, DofParams p, DofStats *st)
{
    if (st) {
        st->px = 0;
        st->coc_mean = 0.0f;
        st->coc_max = 0.0f;
        st->px_frame = (f && f->w > 0 && f->h > 0) ? (long)f->w * (long)f->h : 0;
    }
    if (!f->rgb || !f->zb || f->w <= 0 || f->h <= 0) return 0;
    int w = f->w, h = f->h, n = w * h * DOF_CH;
    int levels = p.levels < 1 ? 1 : (p.levels > WU_DOF_LEVELS ? WU_DOF_LEVELS : p.levels);

    /* Thread-local grow-only level/output buffers instead of malloc/free per call (the post/shade
       pattern): every level is fully written by blur_rgb8 before the composite reads it, and the
       composite writes every byte of out before the memcpy back. Grow failure returns 0 with the
       frame untouched, exactly as the malloc version did. */
    static _Thread_local uint8_t *s_lvl[WU_DOF_LEVELS];
    static _Thread_local uint8_t *s_out;
    static _Thread_local size_t s_cap;
    if ((size_t)n > s_cap) {
        for (int i = 0; i < WU_DOF_LEVELS; ++i) {
            uint8_t *nb = (uint8_t *)realloc(s_lvl[i], (size_t)n);
            if (!nb) return 0;
            s_lvl[i] = nb;
        }
        uint8_t *nb = (uint8_t *)realloc(s_out, (size_t)n);
        if (!nb) return 0;
        s_out = nb;
        s_cap = (size_t)n;
    }
    uint8_t **lvl = s_lvl;
    uint8_t *out = s_out;
    for (int i = 0; i < levels; ++i)
        blur_rgb8(f->rgb, lvl[i], w, h, dof_level_radius(p, i));

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float coc = dof_coc(f, x, y, p);
            int i = y * w + x;
            /* A blur narrower than a pixel is not a blur: without this, a CoC of 0.01 blended 1.6% of a
               radius-3 buffer and moved edge pixels by 19 levels — visible as a shimmer on a surface that
               is supposed to be in focus. */
            if (coc * p.max_radius < 0.75f) {
                dof_copy_px(out, f->rgb, i);
                continue;
            }
            if (levels == 1 || coc <= 0.0f) {
                dof_copy_px(out, f->rgb, i);
                continue;
            }
            /* counted only where the pass rewrote the pixel, which is what makes the printed fraction mean what it says:
               the early-outs above are the pixels the lens left alone. */
            if (st) {
                st->px++;
                st->coc_mean += coc;
                if (coc > st->coc_max) st->coc_max = coc;
            }
            /* place the CoC on the level ladder and lerp the two neighbours */
            float t = coc * (float)(levels - 1);
            int li = (int)t;
            if (li >= levels - 1) li = levels - 2;
            float f2 = t - (float)li;
            const uint8_t *a = (li < 0) ? f->rgb : lvl[li];
            const uint8_t *b = lvl[li + 1];
            for (int c = 0; c < 3; ++c) {
                float va = (float)a[i * DOF_CH + c], vb = (float)b[i * DOF_CH + c];
                out[i * DOF_CH + c] = (uint8_t)(va + (vb - va) * f2 + 0.5f);
            }
        }
    }

    memcpy(f->rgb, out, (size_t)n);
    if (st && st->px > 0) st->coc_mean /= (float)st->px;
    /* scratch reused: no free(out)/free(lvl) */
    return 1;
}
