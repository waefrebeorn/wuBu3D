/* wu_raster implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_raster.h"

/* Rasteriser constants (values unchanged): both entry points share the near reject,
   the shared-edge tolerance and the RGB stride. */
#define RASTER_NEAR_Z   0.05f
#define RASTER_EDGE_EPS 0.0025f /* barycentric edge tolerance (~0.2 px at 540 wide) */
#define RASTER_CH       3       /* RGB channels per pixel */
#include "wu_tex.h"
#include <stdlib.h>
#include <stdio.h>

/* WU_PICK for the MESH path. The parser and the state live in wu_tex.c (wu_pick_xy): a second copy of it here was an
   identical body -- dupcheck scored it 13 tokens, Jaccard 1.00 -- and two copies of a lazily-parsed variable can
   disagree about whether a pick is active. */
#include <string.h>


void shade_tri_x(Frame *f, Cam *cam, V3 wa, V3 wb, V3 wc, V3 nrm, const uint8_t col[3], int alpha,
                        int two_sided, int flat)
{
    V3 va = cam_view(cam, wa), vb = cam_view(cam, wb), vc = cam_view(cam, wc);
    if (va.z <= RASTER_NEAR_Z && vb.z <= RASTER_NEAR_Z && vc.z <= RASTER_NEAR_Z) return;
    float ax, ay, bx, by, cx, cy, az, bz, cz;
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx, &cy, &cz);
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;

    /* same backface rule as the deferred path: culling only one of two pipelines makes them
       disagree at silhouettes, which is exactly what the A/B check caught (101 levels on 425 px).
       A two-sided card has no back face to cull — that was a regression the probe caught: a card
       facing away rendered 0 px after culling went in. */
    V3 centroid_f = vmul(vadd(vadd(wa, wb), wc), 1.0f / 3.0f);
    if (!two_sided && vdot(nrm, vsub(cam->eye, centroid_f)) <= 0.0f) return;
    /* alpha test: foliage, hair cards and chain-link are "a quad with holes". Without the discard every
       one of them renders as a sheet of paper. alpha_ref 0 disables it. */
    if (f->alpha_ref > 0 && alpha < f->alpha_ref) return;
    /* NON-FINITE SCREEN COORDS. A degenerate quad -- a box with a 1.4 cm half-height did it -- can produce inf or NaN
       through a w division, and (int)floorf(NaN) is undefined: the scanline bounds become arbitrary ints and the inner loop
       writes outside the framebuffer. That is a SIGSEGV from a prop, which is how this was found. Reject the triangle
       before the bounds are cast, in both rasterisers. */
    if (!isfinite(ax) || !isfinite(ay) || !isfinite(bx) || !isfinite(by) || !isfinite(cx) || !isfinite(cy)) return;
    float inv = 1.0f / area;

    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < band_y0(f)) y0 = band_y0(f);
    if (x1 > f->w - 1) x1 = f->w - 1;
    if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
    if (y0 > y1) return;

    float iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    int pkx = 0, pky = 0;
    const int have_pk = wu_pick_xy(&pkx, &pky);   /* resolved once per triangle: the pick point cannot move mid-triangle */
    /* INCREMENTAL EDGES: w0 and w1 are affine in (px, py), so the step along a row is a constant — two adds per pixel
       instead of two multiplies, two subtracts and a multiply by inv. Each row is SEEDED with the original expression
       at x0, so the first pixel of every row is bit-identical to the old code; only the drift accumulated along a row
       (a few ULP over at most a few hundred pixels) can differ, and the image hash says whether it did. */
    /* ROW-INVARIANT TERMS HOISTED. (cy - py), (by - py) and (ay - py) do not change across a row, so they are computed
       once per row instead of once per pixel: four subtractions per pixel become none. Unlike incremental
       accumulation this is BIT-EXACT — the same values are multiplied in the same order, so the product rounds
       identically. The incremental version was tried first and changed the image (hash 4b769e29 -> ca499b66, with
       coverage intact); a gate that demands max channel diff 0 rules it out, and the queue's gate is the right one. */
    for (int y = y0; y <= y1; ++y) {
        const float py = (float)y + 0.5f;
        const float kc = cy - py, kb = by - py, ka = ay - py;
        for (int x = x0; x <= x1; ++x) {
            const float px = (float)x + 0.5f;
            float w0 = ((bx - px) * kc - (cx - px) * kb) * inv;
            float w1 = ((cx - px) * ka - (ax - px) * kc) * inv;
            /* w2 IS COMPUTED, NOT SUBTRACTED. It used to be 1 - w0 - w1, which is the complement rather than the edge
               function: roundoff lands it a hair negative on pixels that are genuinely inside, and the neighbouring
               triangle rounds the other way, so both reject the same pixel and a one-pixel crack opens between adjacent
               quads. Through that crack the surface BEHIND shows -- on the character that was a column of torso colour
               between two sleeve pixels, and through the head it read as the shirt being transparent. Same formula as the
               other two weights, plus a tolerance of 1e-6 so a shared edge is covered once from both sides instead of
               falling between them. */
            float w2 = ((ax - px) * kb - (bx - px) * ka) * inv;
            float eps = RASTER_EDGE_EPS;   /* sub-pixel: at 540 px wide this is ~0.2 px of overlap, invisibly small, but it covers the
                                     dashed 1-px crack that a bit-exact `>= 0` leaves along every near-vertical shared edge --
                                     the dashes are the rows where the two adjacent quads round the edge the same way. */
            if (w0 < -eps || w1 < -eps || w2 < -eps) continue;
            float iz = w0 * iza + w1 * izb + w2 * izc;
            if (iz <= 0.0f) continue;
            /* ONE DIVISION PER PIXEL, replaced by an approximate reciprocal + one Newton step. divss costs ~11-13
               cycles and is not pipelined; rcpss is 4 and the step brings it back to within an ulp of the same value.
               At 518k pixels a frame this is the raster's single most repeated expensive instruction. */
            float z = wu_rcp(iz);
            int i = y * f->w + x;
            if (z >= f->zb[i]) continue;
            f->zb[i] = z;
            if (have_pk && x == pkx && y == pky)
                fprintf(stderr, "PICK mesh col %d %d %d z %.3f world %.2f %.2f %.2f\n",
                        col[0], col[1], col[2], (double)z,
                        (double)((wa.x + wb.x + wc.x) / 3.0f), (double)((wa.y + wb.y + wc.y) / 3.0f),
                        (double)((wa.z + wb.z + wc.z) / 3.0f));
            if (f->nbuf) { f->nbuf[i * RASTER_CH] = nrm.x; f->nbuf[i * RASTER_CH + 1] = nrm.y; f->nbuf[i * RASTER_CH + 2] = nrm.z; }

            float pw = w0 * iza * z, qw = w1 * izb * z, rw = w2 * izc * z;
            V3 wp = v3(pw * wa.x + qw * wb.x + rw * wc.x, pw * wa.y + qw * wb.y + rw * wc.y,
                       pw * wa.z + qw * wb.z + rw * wc.z);
            if (flat) {                     /* signs and captions: no lighting term at all */
                f->rgb[i * RASTER_CH] = col[0];
                f->rgb[i * RASTER_CH + 1] = col[1];
                f->rgb[i * RASTER_CH + 2] = col[2];
                continue;
            }
            float o[3];
            shade_pixel(f, cam, wp, nrm, col, z, o);
            f->rgb[i * RASTER_CH] = to8(o[0]);
            f->rgb[i * RASTER_CH + 1] = to8(o[1]);
            f->rgb[i * RASTER_CH + 2] = to8(o[2]);
        }
    }
}

void shade_tri(Frame *f, Cam *cam, V3 a, V3 b, V3 c, V3 nrm, const uint8_t col[3])
{
    shade_tri_x(f, cam, a, b, c, nrm, col, 255, 0, 0);
}

/* the same rasteriser, writing a G-buffer instead of shaded colour. Deferring the shading is the
   whole point: the scene overdraws ~3.4x, so forward mode evaluates the lighting 3.4 times per visible
   pixel and this evaluates it once. */
void raster_tri(Frame *f, Cam *cam, V3 wa, V3 wb, V3 wc, V3 nrm, const uint8_t col[3], int alpha,
                       int two_sided)
{
    V3 va = cam_view(cam, wa), vb = cam_view(cam, wb), vc = cam_view(cam, wc);
    if (va.z <= RASTER_NEAR_Z && vb.z <= RASTER_NEAR_Z && vc.z <= RASTER_NEAR_Z) return;
    float ax, ay, bx, by, cx, cy, az, bz, cz;
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx, &cy, &cz);
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;

    /* backface rejection before touching a pixel: the primitives are closed and outward-facing */
    V3 centroid = vmul(vadd(vadd(wa, wb), wc), 1.0f / 3.0f);
    /* every band iterates every triangle, so a per-band increment counts each cull once per thread.
       Only the band that owns row 0 counts; the triangle is still culled by all of them. */
    if (f->alpha_ref > 0 && alpha < f->alpha_ref) return;
    if (!two_sided && vdot(nrm, vsub(cam->eye, centroid)) <= 0.0f) {
        if (band_y0(f) == 0) f->tris_culled++;
        return;
    }

    /* NON-FINITE SCREEN COORDS. A degenerate quad -- a box with a 1.4 cm half-height did it -- can produce inf or NaN
       through a w division, and (int)floorf(NaN) is undefined: the scanline bounds become arbitrary ints and the inner loop
       writes outside the framebuffer. That is a SIGSEGV from a prop, which is how this was found. Reject the triangle
       before the bounds are cast, in both rasterisers. */
    if (!isfinite(ax) || !isfinite(ay) || !isfinite(bx) || !isfinite(by) || !isfinite(cx) || !isfinite(cy)) return;
    float inv = 1.0f / area;
    int gx0 = (int)floorf(fminf(ax, fminf(bx, cx))), gx1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int gy0 = (int)floorf(fminf(ay, fminf(by, cy))), gy1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    /* cull against the IMAGE, not the band: counting a band rejection as a cull made the metric
       multiply by the thread count (27,919 "culls" at 4 threads for 5,799 real ones). A counter that
       changes meaning with the thread count is worse than no counter. */
    if (gx1 < 0 || gy1 < 0 || gx0 > f->w - 1 || gy0 > f->h - 1) { if (band_y0(f) == 0) f->tris_culled++; return; }
    int x0 = gx0 < 0 ? 0 : gx0, x1 = gx1 > f->w - 1 ? f->w - 1 : gx1;
    int y0 = gy0 < 0 ? 0 : gy0, y1 = gy1 > f->h - 1 ? f->h - 1 : gy1;
    if (y0 < band_y0(f)) y0 = band_y0(f);
    if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
    if (x0 > x1 || y0 > y1) return;                    /* outside this band, but on screen */

    float iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    int pkx = 0, pky = 0;
    const int have_pk = wu_pick_xy(&pkx, &pky);   /* resolved once per triangle: the pick point cannot move mid-triangle */
    /* incremental edges — see shade_tri_x for why the row is seeded rather than accumulated from the first row */
    /* ROW-INVARIANT TERMS HOISTED. (cy - py), (by - py) and (ay - py) do not change across a row, so they are computed
       once per row instead of once per pixel: four subtractions per pixel become none. Unlike incremental
       accumulation this is BIT-EXACT — the same values are multiplied in the same order, so the product rounds
       identically. The incremental version was tried first and changed the image (hash 4b769e29 -> ca499b66, with
       coverage intact); a gate that demands max channel diff 0 rules it out, and the queue's gate is the right one. */
    for (int y = y0; y <= y1; ++y) {
        const float py = (float)y + 0.5f;
        const float kc = cy - py, kb = by - py, ka = ay - py;
        for (int x = x0; x <= x1; ++x) {
            const float px = (float)x + 0.5f;
            float w0 = ((bx - px) * kc - (cx - px) * kb) * inv;
            float w1 = ((cx - px) * ka - (ax - px) * kc) * inv;
            /* w2 IS COMPUTED, NOT SUBTRACTED. It used to be 1 - w0 - w1, which is the complement rather than the edge
               function: roundoff lands it a hair negative on pixels that are genuinely inside, and the neighbouring
               triangle rounds the other way, so both reject the same pixel and a one-pixel crack opens between adjacent
               quads. Through that crack the surface BEHIND shows -- on the character that was a column of torso colour
               between two sleeve pixels, and through the head it read as the shirt being transparent. Same formula as the
               other two weights, plus a tolerance of 1e-6 so a shared edge is covered once from both sides instead of
               falling between them. */
            float w2 = ((ax - px) * kb - (bx - px) * ka) * inv;
            float eps = RASTER_EDGE_EPS;   /* sub-pixel: at 540 px wide this is ~0.2 px of overlap, invisibly small, but it covers the
                                     dashed 1-px crack that a bit-exact `>= 0` leaves along every near-vertical shared edge --
                                     the dashes are the rows where the two adjacent quads round the edge the same way. */
            if (w0 < -eps || w1 < -eps || w2 < -eps) continue;
            float iz = w0 * iza + w1 * izb + w2 * izc;
            if (iz <= 0.0f) continue;
            float z = 1.0f / iz;
            int i = y * f->w + x;
            if (z >= f->zb[i]) continue;
            f->zb[i] = z;
            if (have_pk && x == pkx && y == pky)
                fprintf(stderr, "PICK mesh col %d %d %d z %.3f world %.2f %.2f %.2f\n",
                        col[0], col[1], col[2], (double)z,
                        (double)((wa.x + wb.x + wc.x) / 3.0f), (double)((wa.y + wb.y + wc.y) / 3.0f),
                        (double)((wa.z + wb.z + wc.z) / 3.0f));
            f->fragments++;
            float pw = w0 * iza * z, qw = w1 * izb * z, rw = w2 * izc * z;
            f->alb[i * RASTER_CH] = col[0]; f->alb[i * RASTER_CH + 1] = col[1]; f->alb[i * RASTER_CH + 2] = col[2];
            f->gnrm[i * RASTER_CH] = nrm.x; f->gnrm[i * RASTER_CH + 1] = nrm.y; f->gnrm[i * RASTER_CH + 2] = nrm.z;
            f->gwp[i * RASTER_CH] = pw * wa.x + qw * wb.x + rw * wc.x;
            f->gwp[i * RASTER_CH + 1] = pw * wa.y + qw * wb.y + rw * wc.y;
            f->gwp[i * RASTER_CH + 2] = pw * wa.z + qw * wb.z + rw * wc.z;
        }
    }
}

/* one lighting evaluation per covered pixel — this is the pass deferred shading buys */
