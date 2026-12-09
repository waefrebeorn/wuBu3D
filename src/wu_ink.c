/* wu_ink implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_f16.h"
#include "wu_ink.h"

/* 8-bit full scale for the reflected-ink clamp (value unchanged). */
#define INK_CHMAX 255.0f
#define INK_SPAN_INF 1e30   /* per-row span sentinel */
#define INK_CH    3 /* RGB/XYZ stride: G-buffer writes and ink reads */
#define INK_FAR_Z 1e30f
#include <string.h>


/* ---------------------------------------------------------------- ink (/outline) pass */

/* A cartoon engine without an outline is a renderer wearing a hat. The G-buffer already holds depth
   and normal, so the ink is a detection problem, not a modelling one: a pixel is ink when a neighbour
   differs in depth (silhouette against the background or a hard step), or in normal (a crease), or is
   part of the background edge where an object ends. Runs once, after shading, over the whole image. */
/* One global strength made a close-up and a wide shot carry the same line: a rim two metres from the
   lens and a rim thirty metres out were both multiplied by 0.70. In a frame, distance thins the line
   the same way it lifts the surface toward the fog — the ink's own contrast is what aerial perspective
   eats. Weight is a smoothstep from 1 at ink_near to ink_far_scale at ink_far, and it holds that floor
   past ink_far: a silhouette that fades to nothing reads as a hole in the object, not as depth.
   Fading toward the fog colour is what attenuating the darkening does — at weight 0 the pixel keeps its
   shaded value, and the shade pass has already pushed that toward f->fogc. */
/* One triangle of the hull, already extruded and known back-facing. Kept separate so the pass reads as a loop
   over triangles rather than as a rasteriser with a culling rule buried in it. */
static void hull_tri(Frame *f, Cam *cam, V3 wa, V3 wb, V3 wc, V3 n, const uint8_t col[3], int *painted)
{
    float ax, ay, az, bx, by, bz, cx2, cy2, cz;
    V3 va = cam_view(cam, wa), vb = cam_view(cam, wb), vc = cam_view(cam, wc);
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
            double py = (double)y + 0.5, lo = INK_SPAN_INF, hi = -INK_SPAN_INF;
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
            float w0 = ((bx - px) * (cy2 - py) - (cx2 - px) * (by - py)) * inv;
            float w1 = ((cx2 - px) * (ay - py) - (ax - px) * (cy2 - py)) * inv;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
            float iz = w0 * iza + w1 * izb + w2 * izc;
            if (iz <= 0.0f) continue;
            float z = 1.0f / iz;
            int i = y * f->w + x;
            if (z >= f->zb[i]) continue;              /* the object itself wins wherever it exists */
            f->zb[i] = z;
            f->alb[i * INK_CH] = col[0]; f->alb[i * INK_CH + 1] = col[1]; f->alb[i * INK_CH + 2] = col[2];
            if (f->gnrm) {
                f->gnrm[i * INK_CH] = wu_f16_encode(n.x); f->gnrm[i * INK_CH + 1] = wu_f16_encode(n.y); f->gnrm[i * INK_CH + 2] = wu_f16_encode(n.z);
            }
            if (f->gwp) {
                float pw = w0 * iza * z, qw = w1 * izb * z, rw = w2 * izc * z;
                f->gwp[i * INK_CH] = pw * wa.x + qw * wb.x + rw * wc.x;
                f->gwp[i * INK_CH + 1] = pw * wa.y + qw * wb.y + rw * wc.y;
                f->gwp[i * INK_CH + 2] = pw * wa.z + qw * wb.z + rw * wc.z;
            }
            (*painted)++;
        }
    }
}

int ink_hull(Frame *f, Cam *cam, const Mesh *m, float width_px, V3 colour)
{
    if (!f || !f->zb || !f->alb || !cam || !m || !(width_px > 0.0f)) return 0;
    const uint8_t col[3] = { to8(colour.x), to8(colour.y), to8(colour.z) };
    static const int tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    int painted = 0;
    for (int qi = 0; qi < m->n; ++qi) {
        const Quad *q = mesh_at(m, qi);
        V3 n = vnorm(q->n);
        for (int t = 0; t < 2; ++t) {
            V3 pw[3], pv[3], pe[3];
            for (int k = 0; k < 3; ++k) pw[k] = q->v[tri[t][k]];
            V3 cen = vmul(vadd(vadd(pw[0], pw[1]), pw[2]), 1.0f / 3.0f);
            /* The inversion: keep the faces pointing AWAY from the eye. Their extrusion is what pokes out. */
            if (vdot(n, vsub(cam->eye, cen)) > 0.0f) continue;
            int near_clip = 0;
            for (int k = 0; k < 3; ++k) {
                pv[k] = cam_view(cam, pw[k]);
                if (pv[k].z <= 0.05f) near_clip = 1;
            }
            if (near_clip) continue;                  /* a fringe, not a surface: no near-plane clipping here */
            for (int k = 0; k < 3; ++k) {
                float sc = width_px * pv[k].z / (cam->f > 1e-6f ? cam->f : 1e-6f);
                pe[k] = vadd(pw[k], vmul(n, sc));
            }
            hull_tri(f, cam, pe[0], pe[1], pe[2], n, col, &painted);
        }
    }
    return painted;
}

float ink_weight_at(const Frame *f, float z)
{
    if (!(f->ink_far > f->ink_near) || !(f->ink_far_scale < 1.0f)) return 1.0f;
    if (!(z > f->ink_near)) return 1.0f;              /* also catches NaN: an unknown depth inks as near */
    float floor_w = f->ink_far_scale > 0.0f ? f->ink_far_scale : 0.0f;
    if (z >= f->ink_far) return floor_w;
    float t = (z - f->ink_near) / (f->ink_far - f->ink_near);
    t = t * t * (3.0f - 2.0f * t);                    /* smoothstep: no visible kink where the fade starts */
    float w = 1.0f - t * (1.0f - floor_w);
    return w < 0.0f ? 0.0f : (w > 1.0f ? 1.0f : w);
}

float ink_apply(const Frame *f, float v, float strength, float weight)
{
    float s = strength * weight;
    if (!(s > 0.0f)) return v;                        /* no line here: the value is the surface */
    if (s > 1.0f) s = 1.0f;
    float lit = v * (1.0f - s);
    float c = f->ink_min_contrast * weight;
    /* Normal case: subtraction already supplies the floor, or the surface is brighter than the floor
       itself — where a faint line is a deliberate choice (a far line, a low strength), not a line lost
       to blackness, and overriding it would undo the depth curve. Only when the surface is darker than
       the contrast asked for is subtraction incapable of reaching it at all. */
    if (!(c > 0.0f) || v - lit >= c || v >= c) return lit;
    /* Too dark to take the line by subtraction. Reflect it: the same contrast, above the surface.
       The floor is scaled by the depth weight, so distance may thin a line but blackness may not
       erase it — a white line on black is how ink is done when there is no black left to spend. */
    return v + c > INK_CHMAX ? INK_CHMAX : v + c;
}

int ink_pass(Frame *f, float depth_rel, float normal_cos, float strength)
{
    if (!f->alb || !f->gnrm) return 0;
    int painted = 0;
    const int W = f->w, H = f->h;
    for (int y = 1; y < H - 1; ++y) {
        for (int x = 1; x < W - 1; ++x) {
            int i = y * W + x;
            if (f->zb[i] >= INK_FAR_Z) continue;                  /* sky is not ink */
            float z = f->zb[i];
            for (int k = 0; k < 2; ++k) {                     /* right, then down */
                int j = k == 0 ? i + 1 : i + W;
                if (f->zb[j] >= INK_FAR_Z) {                      /* silhouette against the background */
                    painted++;
                    goto write;
                }
                float zz = f->zb[j];
                if (fabsf(zz - z) / z > depth_rel) { painted++; goto write; }
                float d = wu_f16_decode(f->gnrm[i * INK_CH]) * wu_f16_decode(f->gnrm[j * INK_CH]) +
                          wu_f16_decode(f->gnrm[i * INK_CH + 1]) * wu_f16_decode(f->gnrm[j * INK_CH + 1]) +
                          wu_f16_decode(f->gnrm[i * INK_CH + 2]) * wu_f16_decode(f->gnrm[j * INK_CH + 2]);
                if (d < normal_cos) { painted++; goto write; }
            }
            continue;
        write: {
            float w = ink_weight_at(f, z);                /* the same line, weighted by how far it is */
            for (int k = 0; k < 3; ++k)
                f->rgb[i * INK_CH + k] = (uint8_t)ink_apply(f, (float)f->rgb[i * INK_CH + k], strength, w);
            if (f->inkm) f->inkm[i] = 1;
        }
        }
    }
    return painted;
}

/* near-plane clipping: a quad whose vertices straddle the camera plane becomes a polygon.
   This is the bug that made every large ground plane disappear: unclipped vertices project to
   tens of thousands of pixels and the triangle covers nothing. */
