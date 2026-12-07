/* wu_vis implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_vis.h"

/* OIT weight clamps and stride (values unchanged). */
#define VIS_CH     3 /* RGB channels per pixel */
#define OIT_W_MIN  0.01f
#define OIT_W_MAX  3000.0f

/* ---------------------------------------------------------------- visibility buffer */

static inline float edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

int vis_raster(const VisTri *tris, int ntris, int w, int h, int32_t *out_id, float *out_z)
{
    if (!tris || !out_id || !out_z || w <= 0 || h <= 0) return -1;
    for (int i = 0; i < w * h; ++i) { out_id[i] = -1; out_z[i] = WU_VIS_FAR; }
    int covered = 0;
    for (int t = 0; t < ntris; ++t) {
        const VisTri *q = &tris[t];
        float minx = fminf(q->x0, fminf(q->x1, q->x2));
        float maxx = fmaxf(q->x0, fmaxf(q->x1, q->x2));
        float miny = fminf(q->y0, fminf(q->y1, q->y2));
        float maxy = fmaxf(q->y0, fmaxf(q->y1, q->y2));
        int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx);
        int y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= w) x1 = w - 1;
        if (y1 >= h) y1 = h - 1;
        float area = edge(q->x0, q->y0, q->x1, q->y1, q->x2, q->y2);
        if (fabsf(area) < 1e-9f) continue;
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                float px = (float)x + 0.5f, py = (float)y + 0.5f;
                float w0 = edge(q->x1, q->y1, q->x2, q->y2, px, py) / area;
                float w1 = edge(q->x2, q->y2, q->x0, q->y0, px, py) / area;
                float w2 = 1.0f - w0 - w1;
                if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
                float z = w0 * q->z0 + w1 * q->z1 + w2 * q->z2;
                int idx = y * w + x;
                if (z < out_z[idx]) { out_z[idx] = z; out_id[idx] = q->id; covered++; }
            }
        }
    }
    return covered;
}

/* ---------------------------------------------------------------- occlusion */

int vis_box_visible(const float *zb, int w, int h, float x0, float y0, float x1, float y1, float near_z)
{
    if (!zb || w <= 0 || h <= 0) return 1;
    int ix0 = (int)floorf(x0), ix1 = (int)ceilf(x1);
    int iy0 = (int)floorf(y0), iy1 = (int)ceilf(y1);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 >= w) ix1 = w - 1;
    if (iy1 >= h) iy1 = h - 1;
    if (ix0 > ix1 || iy0 > iy1) return 1;             /* off-screen: let the clip decide, not this test */
    /* visible if ANY texel is farther than the box's near plane: one hole is enough */
    for (int y = iy0; y <= iy1; ++y)
        for (int x = ix0; x <= ix1; ++x)
            if (zb[y * w + x] > near_z) return 1;
    return 0;
}

int vis_cull(const float *zb, int w, int h, const float *boxes, const float *near_z, int n,
             uint8_t *out_visible)
{
    if (!zb || !boxes || !near_z || !out_visible || n < 0) return -1;
    int visible = 0;
    for (int i = 0; i < n; ++i) {
        const float *b = boxes + (size_t)i * 4;
        out_visible[i] = (uint8_t)vis_box_visible(zb, w, h, b[0], b[1], b[2], b[3], near_z[i]);
        visible += out_visible[i];
    }
    return visible;
}

/* ---------------------------------------------------------------- OIT */

int oit_init(OitBuffer *b, int w, int h)
{
    if (!b || w <= 0 || h <= 0) return -1;
    b->w = w; b->h = h;
    b->acc = (float *)calloc((size_t)w * h * VIS_CH, sizeof(float));
    b->rev = (float *)calloc((size_t)w * h, sizeof(float));
    if (!b->acc || !b->rev) { oit_free(b); return -2; }
    return 0;
}

void oit_free(OitBuffer *b)
{
    if (!b) return;
    free(b->acc); free(b->rev);
    b->acc = NULL; b->rev = NULL; b->w = b->h = 0;
}

void oit_clear(OitBuffer *b)
{
    if (!b || !b->acc || !b->rev) return;
    memset(b->acc, 0, (size_t)b->w * b->h * 3 * sizeof(float));
    memset(b->rev, 0, (size_t)b->w * b->h * sizeof(float));
}

float oit_weight(float alpha, float z, float scale)
{
    float s = scale > 0.0f ? scale : 0.2f;
    float d = z * s, d2 = d * d;
    float f = d * 0.04f, f3 = f * f * f, f6 = f3 * f3;
    float w = 10.0f / (1e-5f + d2 + f6);
    if (w < OIT_W_MIN) w = OIT_W_MIN;
    if (w > OIT_W_MAX) w = OIT_W_MAX;
    return alpha * w;
}

void oit_add(OitBuffer *b, int x, int y, V3 premul, float alpha, float z, float scale)
{
    if (!b || !b->acc || x < 0 || y < 0 || x >= b->w || y >= b->h) return;
    if (alpha <= 0.0f) return;
    /* McGuire's weight: near fragments are cheap to see through, far ones matter less, and alpha counts.
       This replaced a linear ramp (alpha * clamp(1 - z*scale)) which hit zero at a fixed depth and made
       everything beyond it invisible rather than merely faint. */
    float wgt = oit_weight(alpha, z, scale);
    int i = y * b->w + x;
    b->acc[i * VIS_CH] += premul.x * wgt;
    b->acc[i * VIS_CH + 1] += premul.y * wgt;
    b->acc[i * VIS_CH + 2] += premul.z * wgt;
    b->rev[i] += wgt;
}

int oit_resolve(const OitBuffer *b, Frame *f)
{
    if (!b || !b->acc || !f || !f->rgb || b->w != f->w || b->h != f->h) return -1;
    for (int i = 0; i < b->w * b->h; ++i) {
        float rev = b->rev[i];
        if (rev <= 1e-6f) continue;                    /* nothing transparent here */
        float cov = clampf(rev, 0.0f, 1.0f);
        for (int c = 0; c < VIS_CH; ++c) {
            float bg = (float)f->rgb[i * VIS_CH + c] * (1.0f - cov);
            float fg = b->acc[i * VIS_CH + c] / rev;
            float v = bg + fg * cov;
            f->rgb[i * VIS_CH + c] = (uint8_t)(clampf(v, 0.0f, 255.0f) + 0.5f);
        }
    }
    return 0;
}
