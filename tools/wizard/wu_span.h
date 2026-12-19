/* wu_span.h -- exact fixed-point triangle spans + per-span flat fill (C11, no deps).
 *
 * Gap filled (docs/RENDERER_BEST_FASTEST.md Need 1, survey 2026-12-19):
 * src/wu_raster.c still tests every pixel in the bounding box with float
 * barycentrics and a RASTER_EDGE_EPS tolerance, so shared edges are covered
 * twice (overlap ~0.2px) and the inner loop pays edge stepping per pixel.
 * This is the opt-in replacement primitive, NOT flipped into wu_raster.c:
 * the survey scopes raster ports behind the re-bless workflow because they
 * change pixel-exact output. Graduate it once a re-bless is scheduled.
 *
 * Method (tiny-software-renderer class, as surveyed): snap screen coords to
 * 24.8 fixed point, integer edge functions, top-left fill rule. A pixel
 * centre exactly on a shared edge belongs to exactly one of the two
 * triangles: no cracks, no double-draw, no epsilon. Per row the three edge
 * inequalities are solved once for the covered x-span, so flat-shaded spans
 * fill with a plain store loop (Jet fillSpan class) instead of per-pixel
 * edge evaluation + shading.
 *
 * Coordinates: screen space, y down, pixel centres at (x+0.5, y+0.5).
 * Winding is normalised internally; either input order works.
 */
#ifndef WU_SPAN_H
#define WU_SPAN_H
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

#define WU_SPAN_SUB 8                 /* subpixel bits: 24.8 fixed point */
#define WU_SPAN_ONE (1 << WU_SPAN_SUB)

typedef struct {
    int32_t x[3], y[3];               /* snapped vertices, area2 > 0 */
    int32_t tl[3];                    /* top-left flag per edge i: v[i]->v[i+1] */
} WuSpanTri;

static inline int32_t wu_span_snap(float v) { return (int32_t)lrintf(v * (float)WU_SPAN_ONE); }

/* Top-left in y-down with inside = edge > 0 (survey formula). Antisymmetric:
 * tl(a,b) != tl(b,a), which is exactly what makes shared edges partition. */
static inline int wu_span_is_top_left(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    int32_t dx = bx - ax, dy = by - ay;
    return dy < 0 || (dy == 0 && dx > 0);
}

/* Returns 0 ok, -1 degenerate / non-finite / out of fixed-point range. */
static inline int wu_span_tri_init(WuSpanTri *t, float ax, float ay,
                                   float bx, float by, float cx, float cy) {
    float v[6] = {ax, ay, bx, by, cx, cy};
    for (int i = 0; i < 6; i++)
        if (!isfinite(v[i]) || v[i] < -4194304.0f || v[i] > 4194304.0f) return -1;
    t->x[0] = wu_span_snap(ax); t->y[0] = wu_span_snap(ay);
    t->x[1] = wu_span_snap(bx); t->y[1] = wu_span_snap(by);
    t->x[2] = wu_span_snap(cx); t->y[2] = wu_span_snap(cy);
    int64_t area2 = (int64_t)(t->x[1] - t->x[0]) * (t->y[2] - t->y[0])
                  - (int64_t)(t->x[2] - t->x[0]) * (t->y[1] - t->y[0]);
    if (area2 == 0) return -1;
    if (area2 < 0) {                  /* normalise winding so inside is edge > 0 */
        int32_t tx = t->x[1], ty = t->y[1];
        t->x[1] = t->x[2]; t->y[1] = t->y[2]; t->x[2] = tx; t->y[2] = ty;
    }
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        t->tl[i] = wu_span_is_top_left(t->x[i], t->y[i], t->x[j], t->y[j]);
    }
    return 0;
}

/* Edge function at a pixel centre, fixed-point units squared. */
static inline int64_t wu_span_edge(const WuSpanTri *t, int i, int px, int py) {
    int j = (i + 1) % 3;
    int64_t cxp = (int64_t)px * WU_SPAN_ONE + WU_SPAN_ONE / 2;
    int64_t cyp = (int64_t)py * WU_SPAN_ONE + WU_SPAN_ONE / 2;
    return (int64_t)(t->x[j] - t->x[i]) * (cyp - t->y[i])
         - (int64_t)(t->y[j] - t->y[i]) * (cxp - t->x[i]);
}

/* Brute per-pixel coverage: the reference wu_span_row must agree with. */
static inline int wu_span_covers(const WuSpanTri *t, int px, int py) {
    for (int i = 0; i < 3; i++) {
        int64_t e = wu_span_edge(t, i, px, py);
        if (e < 0 || (e == 0 && !t->tl[i])) return 0;
    }
    return 1;
}

static inline int64_t wu_span_ceil_div(int64_t a, int64_t b) { /* b != 0 */
    int64_t q = a / b, r = a % b;
    if (r != 0 && ((r < 0) == (b < 0))) q++;   /* trunc toward 0 -> ceil */
    return q;
}
static inline int64_t wu_span_floor_div(int64_t a, int64_t b) { /* b != 0 */
    int64_t q = a / b, r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) q--;
    return q;
}

/* Covered span on row py, clipped to [clip_x0, clip_x1] inclusive.
 * Returns 1 and sets *x0..*x1 inclusive, or 0 for an empty row.
 * Each edge gives E(px) = E(0) - dy*ONE*px >= bias, bias 0 top-left else 1:
 * one integer divide per edge per row, none per pixel. */
static inline int wu_span_row(const WuSpanTri *t, int py, int clip_x0, int clip_x1,
                              int *x0, int *x1) {
    int64_t lo = clip_x0, hi = clip_x1;
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        int64_t bias = t->tl[i] ? 0 : 1;
        int64_t e0 = wu_span_edge(t, i, 0, py);            /* E at px = 0 */
        int64_t step = -(int64_t)(t->y[j] - t->y[i]) * WU_SPAN_ONE; /* dE/dpx */
        if (step == 0) {
            if (e0 < bias) return 0;                       /* row outside this edge */
        } else if (step > 0) {                             /* e0 + step*px >= bias */
            int64_t need = wu_span_ceil_div(bias - e0, step);
            if (need > lo) lo = need;
        } else {
            int64_t need = wu_span_floor_div(bias - e0, step);
            if (need < hi) hi = need;
        }
        if (lo > hi) return 0;
    }
    *x0 = (int)lo; *x1 = (int)hi;
    return 1;
}

/* Row range a triangle can cover, clipped to [0,h). Returns 0 if none. */
static inline int wu_span_rows(const WuSpanTri *t, int h, int *y0, int *y1) {
    int32_t mn = t->y[0], mx = t->y[0];
    for (int i = 1; i < 3; i++) { if (t->y[i] < mn) mn = t->y[i]; if (t->y[i] > mx) mx = t->y[i]; }
    int a = (int)wu_span_floor_div(mn, WU_SPAN_ONE);
    int b = (int)wu_span_floor_div(mx, WU_SPAN_ONE);
    if (a < 0) a = 0;
    if (b > h - 1) b = h - 1;
    if (a > b) return 0;
    *y0 = a; *y1 = b;
    return 1;
}

/* Per-span constant fill: flat colour (and constant depth when zb != NULL,
 * z < zb wins, matching wu_raster.c). No per-pixel edge or shade work.
 * Returns pixels written. rgb is w*h*3, zb is w*h or NULL. */
static inline long wu_span_fill_flat(uint8_t *rgb, float *zb, int w, int h,
                                     const WuSpanTri *t, const uint8_t col[3], float z) {
    int y0, y1;
    if (!rgb || w <= 0 || h <= 0 || !wu_span_rows(t, h, &y0, &y1)) return 0;
    long written = 0;
    for (int y = y0; y <= y1; y++) {
        int x0, x1;
        if (!wu_span_row(t, y, 0, w - 1, &x0, &x1)) continue;
        uint8_t *row = rgb + ((size_t)y * (size_t)w + (size_t)x0) * 3;
        if (!zb) {
            if (col[0] == col[1] && col[1] == col[2]) {
                memset(row, col[0], (size_t)(x1 - x0 + 1) * 3);
            } else {
                for (int x = x0; x <= x1; x++, row += 3) {
                    row[0] = col[0]; row[1] = col[1]; row[2] = col[2];
                }
            }
            written += x1 - x0 + 1;
        } else {
            float *zrow = zb + (size_t)y * (size_t)w + (size_t)x0;
            for (int x = x0; x <= x1; x++, row += 3, zrow++) {
                if (z < *zrow) {
                    *zrow = z;
                    row[0] = col[0]; row[1] = col[1]; row[2] = col[2];
                    written++;
                }
            }
        }
    }
    return written;
}

#endif /* WU_SPAN_H */
