/* wu_glow — see wu_glow.h for why emission is not a bright albedo. */
#include <stdio.h>
#include <stdlib.h>
#include "wu_glow.h"

/* Glow constants (values unchanged). */
#define GLOW_CH     3     /* RGB channels / per-vertex emission stride */
#define GLOW_NEAR_Z 0.05f /* near-plane reject for glow triangles */
#define GLOW_SPAN_INF 1e30   /* per-row span sentinel */

void glow_clear(Frame *f)
{
    if (f && f->emis) {
        size_t n = (size_t)f->w * (size_t)f->h * GLOW_CH;
        for (size_t i = 0; i < n; ++i) f->emis[i] = 0.0f;
    }
}

/* One triangle of an emitting quad: same coverage as the geometry pass, but additive and depth-read only. */
/* `excl` is the barycentric index that this triangle must NOT own when a pixel lands exactly on it, because the
   pixel is on the edge shared with the other half of the quad. Without it both triangles claim the diagonal, the
   emission there is added twice (a visible brighter seam across a glowing board) and the pixel count exceeds the
   number of pixels. One triangle keeps the edge, the other yields it. */
/* `const float e[3][3]` takes a `const float (*)[3]`, and passing a `float (*)[3]` to it adds const at the second
   level — disallowed before C23 (gcc says so under -pedantic: "invalid use of pointers to arrays with different
   qualifiers"). A flat nine-float parameter has no second level to disagree about. */
static void glow_tri(Frame *f, Cam *cam, const V3 w[3], const float *e, int excl, int *pixels)
{
    float ax, ay, az, bx, by, bz, cx2, cy2, cz;
    V3 va = cam_view(cam, w[0]), vb = cam_view(cam, w[1]), vc = cam_view(cam, w[2]);
    if (va.z <= GLOW_NEAR_Z || vb.z <= GLOW_NEAR_Z || vc.z <= GLOW_NEAR_Z) return;
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx2, &cy2, &cz);
    float area = (bx - ax) * (cy2 - ay) - (cx2 - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;
    int gx0 = (int)floorf(fminf(ax, fminf(bx, cx2))), gx1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx2)));
    int gy0 = (int)floorf(fminf(ay, fminf(by, cy2))), gy1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy2)));
    if (gx1 < 0 || gy1 < 0 || gx0 > f->w - 1 || gy0 > f->h - 1) return;
    int x0 = gx0 < 0 ? 0 : gx0, x1 = gx1 > f->w - 1 ? f->w - 1 : gx1;
    int y0 = gy0 < 0 ? 0 : gy0, y1 = gy1 > f->h - 1 ? f->h - 1 : gy1;
    if (y0 < band_y0(f)) y0 = band_y0(f);
    if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
    if (x0 > x1 || y0 > y1) return;

    float inv = 1.0f / area, iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    for (int y = y0; y <= y1; ++y) {
        /* Per-row span restriction (item 42 pattern): true row interval in double, widened 1px --
           a superset of every pixel the strict-inside test below can accept, so writes are identical
           and bbox-corner waste (half of every quad triangle) is not scanned. */
        int sx0 = x0, sx1 = x1;
        {
            double py = (double)y + 0.5, lo = GLOW_SPAN_INF, hi = -GLOW_SPAN_INF;
            const double exx[3] = { ax, bx, cx2 }, eyy[3] = { ay, by, cy2 };
            int nv = (int)(sizeof(exx) / sizeof(exx[0]));
            for (int e = 0; e < nv; ++e) {
                double X0 = exx[e], Y0 = eyy[e], X1 = exx[(e + 1) % nv], Y1 = eyy[(e + 1) % nv];
                if (Y0 == Y1) continue;
                double tt = (py - Y0) / (Y1 - Y0);
                if (tt < 0.0 || tt > 1.0) continue;
                double xi = X0 + tt * (X1 - X0);
                if (xi < lo) lo = xi;
                if (xi > hi) hi = xi;
            }
            if (lo > hi) continue;
            sx0 = (int)floor(lo) - 1;
            sx1 = (int)ceil(hi) + 1;
            if (sx0 < x0) sx0 = x0;
            if (sx1 > x1) sx1 = x1;
        }
        for (int x = sx0; x <= sx1; ++x) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float b0 = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
            float b1 = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
            float b2 = 1.0f - b0 - b1;
            if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;
            /* eps, not zero: the two halves compute the shared edge in opposite vertex order, so they disagree by
               an ULP and a pixel lying on the line was claimed by both — two pixels emitted twice (4.0 + 4.0) in the
               first version of this rule. 1e-6 of a triangle is far below a pixel, so no gap opens. */
            if (excl == 0 ? (b0 <= 1e-6f) : excl == 1 ? (b1 <= 1e-6f) : excl == 2 ? (b2 <= 1e-6f) : 0) continue;
            float iz = b0 * iza + b1 * izb + b2 * izc;
            if (iz <= 0.0f) continue;
            float z = 1.0f / iz;
            int i = y * f->w + x;
            /* depth-TESTED (a board behind a wall must not glow through it) but the tolerance lets the board's
               own surface pass, since the geometry pass has already written this exact z. */
            if (z > f->zb[i] + 1e-3f) continue;
            for (int k = 0; k < GLOW_CH; ++k) f->emis[i * GLOW_CH + k] += b0 * e[k] + b1 * e[GLOW_CH + k] + b2 * e[2 * GLOW_CH + k];
            (*pixels)++;
        }
    }
}

int glow_quad(Frame *f, Cam *cam, const V3 c[4], V3 n, V3 colour, float gain, int two_sided)
{
    if (!f || !f->emis || !f->zb || !cam || !c) return 0;
    V3 nn = vnorm(n);
    V3 cen = vmul(vadd(vadd(c[0], c[1]), vadd(c[2], c[3])), 0.25f);
    if (!two_sided && vdot(nn, vsub(cam->eye, cen)) <= 0.0f) return 0;
    V3 em = vmul(colour, gain);
    float e[9];
    for (int i = 0; i < GLOW_CH; ++i) { e[i * GLOW_CH] = em.x; e[i * GLOW_CH + 1] = em.y; e[i * GLOW_CH + 2] = em.z; }
    static const int tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    int pixels = 0;
    for (int k = 0; k < 2; ++k) {
        V3 w[3];
        for (int j = 0; j < 3; ++j) w[j] = c[tri[k][j]];
        /* the second triangle yields the diagonal (its local barycentric 2 is opposite the shared edge 0-2) */
        glow_tri(f, cam, w, e, k == 0 ? -1 : 2, &pixels);
    }
    return pixels;
}

int glow_add(const Frame *f, float *linear, int n)
{
    if (!f || !f->emis || !linear) return 0;      /* no buffer means this step does not exist, byte for byte */
    int touched = 0, skipped = 0;
    /* Per-PIXEL loop (was per-float with pi = i/3): the occlusion test reads emis_z[pi]/zb[pi] once per pixel
       instead of three times, and no divide remains. Adds and zeroing are per channel in the same order, so the
       composited buffer is byte-identical; touched/skipped still count floats. */
    int npix = n / GLOW_CH;
    for (int pi = 0; pi < npix; ++pi) {
        /* RE-TEST AGAINST THE FINISHED DEPTH BUFFER. The set is drawn before the cast, so a glow drawn behind an actor had
           already passed its depth test before the actor existed and was then composited over him -- a sign's lettering
           across a character's chest. Anything now nearer than the emitter kills the glow at that pixel. */
        if (f->emis_z && f->emis_z[pi] != 0.0f && f->emis_z[pi] > f->zb[pi] + 1e-3f) {
            f->emis[pi * GLOW_CH] = 0.0f; f->emis[pi * GLOW_CH + 1] = 0.0f; f->emis[pi * GLOW_CH + 2] = 0.0f;
            skipped += GLOW_CH;
            continue;
        }
        for (int c = 0; c < GLOW_CH; ++c) {
            int i = pi * GLOW_CH + c;
            if (f->emis[i] != 0.0f) {
                linear[i] += f->emis[i];
                touched++;
            }
        }
    }
    if (getenv("WU_GLOW_DBG")) printf("glow: added %d px, occluded %d px, emis_z %s\n", touched / GLOW_CH, skipped, f->emis_z ? "on" : "NULL");
    return touched / GLOW_CH;
}
