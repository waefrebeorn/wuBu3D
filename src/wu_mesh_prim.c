/* wu_mesh primitives — split out of the 461-line wu_mesh.c.

   Split by job, not by line count: topology, OBJ I/O, simplification and primitive construction were four unrelated
   pieces of code sharing one translation unit, so editing a constructor rebuilt the QEM solver and a reader of
   mesh_weld scrolled past six primitives. Declarations stay in wu_mesh.h (the mesh module's contract); each unit
   includes only what it uses.

   The QEM helpers (`SVtx`, `quadric_plane`, `quadric_error`, `tri_quadric`) moved here with `mesh_simplify`: they were
   file-static in the middle of the core, which is exactly why the first attempt at this split failed to compile — the
   solver was never self-contained, it only looked that way from inside one file. */
#define _POSIX_C_SOURCE 200809L

/* Loft + rbox limits (values unchanged). */
#define MESH_LOFT_SIDES_MIN 6
#define MP_EPS_LEN 1e-7f /* degenerate-length guards (loft normal + weld) */
#define MESH_LOFT_SIDES_MAX 64
#define MESH_LOFT_RINGS_MIN 2
#define MESH_LOFT_RINGS_MAX 32
#define MESH_SMOOTH         3.0f   /* smoothstep coefficient (3 - 2t) */
#define MESH_RBOX_RADF      0.999f /* rbox corner radius cap as a fraction of the smallest half-extent */
#include "wu_mesh.h"
#include <string.h>
#include <stdio.h>

void mk_box(Mesh *m, V3 c, V3 half, uint8_t r, uint8_t g, uint8_t b)
{
    V3 p[8];
    for (int i = 0; i < 8; ++i) {
        p[i].x = c.x + ((i & 1) ? half.x : -half.x);
        p[i].y = c.y + ((i & 2) ? half.y : -half.y);
        p[i].z = c.z + ((i & 4) ? half.z : -half.z);
    }
    static const int f[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1},
                                {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    /* The normal array is indexed by the SAME face list as `f` above, so the order has to match it exactly:
       f[0]/f[1] are the z = -1 and z = +1 faces, f[2]/f[3] are y = -1/+1, f[4]/f[5] are x = -1/+1.
       This array used to read {(0,-1,0),(0,1,0),(0,0,-1),(0,0,1),...}, which put the y normals on the z faces and
       the z normals on the y faces: four of six quads carried a normal belonging to another plane. Culling by
       `dot(n, eye-c)` and shading by `dot(n, l)` were both wrong on those four faces, and nothing failed loudly
       because a box's wrong faces are usually the ones turned away from the camera. Found by tools/probe_box.c
       after an inverted-hull test painted a 27 px ring around a 3 px request. */
    static const V3 nn[6] = {{0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}, {-1, 0, 0}, {1, 0, 0}};
    for (int i = 0; i < 6; ++i)
        mesh_push(m, quad_make(p[f[i][0]], p[f[i][1]], p[f[i][2]], p[f[i][3]], nn[i], r, g, b));
}


/* mk_loft -- a LOFTED BODY: one continuous quad strip whose cross-section changes from bottom to top.
   This is the primitive the cast was missing. Every attempt to make a tapered torso out of stacked rounded boxes read as
   armour plating, because mk_rbox rounds each slab independently and every junction draws a ledge: a taper is a
   continuous surface, not a stack. `n = 6` superellipse gives a soft rectangle rather than an ellipse, so a torso keeps
   flat front and back faces and rounds only at the corners. `half_lo`/`half_hi` are the half-extents at the two ends;
   x and z are interpolated, y is the loft axis. */
void mk_loft(Mesh *m, V3 base, float h, V3 half_lo, V3 half_hi, int sides, int rings,
             uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1)
{
    if (sides < MESH_LOFT_SIDES_MIN) sides = MESH_LOFT_SIDES_MIN;
    if (sides > MESH_LOFT_SIDES_MAX) sides = MESH_LOFT_SIDES_MAX;
    if (rings < MESH_LOFT_RINGS_MIN) rings = MESH_LOFT_RINGS_MIN;
    if (rings > MESH_LOFT_RINGS_MAX) rings = MESH_LOFT_RINGS_MAX;
    V3 ring[MESH_LOFT_RINGS_MAX][MESH_LOFT_SIDES_MAX];
    uint8_t cr[MESH_LOFT_RINGS_MAX], cg[MESH_LOFT_RINGS_MAX], cb[MESH_LOFT_RINGS_MAX];
    for (int j = 0; j < rings; ++j) {
        float t = (float)j / (float)(rings - 1);
        float ts = t * t * (MESH_SMOOTH - 2.0f * t);                  /* smoothstep: no crease at either end */
        float hx = half_lo.x + (half_hi.x - half_lo.x) * ts;
        float hz = half_lo.z + (half_hi.z - half_lo.z) * ts;
        cr[j] = (uint8_t)(r0 + (int)((int)r1 - (int)r0) * ts);
        cg[j] = (uint8_t)(g0 + (int)((int)g1 - (int)g0) * ts);
        cb[j] = (uint8_t)(b0 + (int)((int)b1 - (int)b0) * ts);
        for (int i = 0; i < sides; ++i) {
            float a = (float)i / (float)sides * TAU;
            float ca = cosf(a), sa = sinf(a);
            /* superellipse exponent 2/n: n = 6 keeps the sides flat and the corners round */
            float px = copysignf(powf(fabsf(ca), 1.0f / 3.0f), ca) * hx;
            float pz = copysignf(powf(fabsf(sa), 1.0f / 3.0f), sa) * hz;
            ring[j][i] = v3(base.x + px, base.y + h * t, base.z + pz);
        }
    }
    for (int j = 0; j + 1 < rings; ++j) {
        for (int i = 0; i < sides; ++i) {
            int i1 = (i + 1) % sides;
            V3 a = ring[j][i], b = ring[j][i1], c = ring[j + 1][i1], d = ring[j + 1][i];
            V3 nrm = vnorm(vcross(vsub(b, a), vsub(d, a)));
            mesh_push(m, quad_make(a, b, c, d, nrm, cr[j], cg[j], cb[j]));
        }
    }
    /* caps: a fan of quads, each with one repeated corner so it rasterises as a triangle */
    for (int i = 0; i < sides; ++i) {
        int i1 = (i + 1) % sides;
        V3 cb0 = v3(base.x, base.y, base.z), ct0 = v3(base.x, base.y + h, base.z);
        mesh_push(m, quad_make(cb0, ring[0][i1], ring[0][i], cb0, v3(0, -1, 0), cr[0], cg[0], cb[0]));
        mesh_push(m, quad_make(ct0, ring[rings - 1][i], ring[rings - 1][i1], ct0, v3(0, 1, 0),
                               cr[rings - 1], cg[rings - 1], cb[rings - 1]));
    }
}

/* mk_loft_prof -- the same loft with a PROFILE instead of two ends. `prof` is a list of (t, sx, sz) control points,
   piecewise-linear in t, so a body can be narrow at the neck, widest at the chest and narrower again at the waist.
   Two ends cannot express that: a monotonic taper either flares at the shoulders or never reaches the chest, which is why
   the shoulders stayed a hard horizontal shelf after the first loft. */
void mk_loft_prof(Mesh *m, V3 base, float h, const float (*prof)[3], int nprof,
                  float hx, float hz, int sides, int rings, uint8_t r, uint8_t g, uint8_t b)
{
    if (sides < MESH_LOFT_SIDES_MIN) sides = MESH_LOFT_SIDES_MIN;
    if (sides > MESH_LOFT_SIDES_MAX) sides = MESH_LOFT_SIDES_MAX;   /* parity with mk_loft: ring is [MAX] wide */
    if (rings < MESH_LOFT_RINGS_MIN) rings = MESH_LOFT_RINGS_MIN;
    if (rings > MESH_LOFT_RINGS_MAX) rings = MESH_LOFT_RINGS_MAX;
    if (nprof < 2) return;
    V3 ring[MESH_LOFT_RINGS_MAX][MESH_LOFT_SIDES_MAX];
    for (int j = 0; j < rings; ++j) {
        float t = (float)j / (float)(rings - 1);
        int k = 0;
        while (k + 2 < nprof && t > prof[k + 1][0]) ++k;
        float t0 = prof[k][0], t1 = prof[k + 1][0];
        float f = (t1 > t0) ? (t - t0) / (t1 - t0) : 0.0f;
        if (f < 0) f = 0;
        if (f > 1) f = 1;
        /* smoothstep WITHIN each profile segment, so the curvature does not step at a knot */
        float fs = f * f * (MESH_SMOOTH - 2.0f * f);
        float sx = prof[k][1] + (prof[k + 1][1] - prof[k][1]) * fs;
        float sz = prof[k][2] + (prof[k + 1][2] - prof[k][2]) * fs;
        for (int i = 0; i < sides; ++i) {
            float a = (float)i / (float)sides * TAU;
            float ca = cosf(a), sa = sinf(a);
            float px = copysignf(powf(fabsf(ca), 1.0f / 3.0f), ca) * hx * sx;
            float pz = copysignf(powf(fabsf(sa), 1.0f / 3.0f), sa) * hz * sz;
            ring[j][i] = v3(base.x + px, base.y + h * t, base.z + pz);
        }
    }
    for (int j = 0; j + 1 < rings; ++j)
        for (int i = 0; i < sides; ++i) {
            int i1 = (i + 1) % sides;
            V3 a = ring[j][i], b2 = ring[j][i1], c = ring[j + 1][i1], d = ring[j + 1][i];
            mesh_push(m, quad_make(a, b2, c, d, vnorm(vcross(vsub(b2, a), vsub(d, a))), r, g, b));
        }
    for (int i = 0; i < sides; ++i) {
        int i1 = (i + 1) % sides;
        V3 cb0 = v3(base.x, base.y, base.z), ct0 = v3(base.x, base.y + h, base.z);
        mesh_push(m, quad_make(cb0, ring[0][i1], ring[0][i], cb0, v3(0, -1, 0), r, g, b));
        mesh_push(m, quad_make(ct0, ring[rings - 1][i], ring[rings - 1][i1], ct0, v3(0, 1, 0), r, g, b));
    }
}

void mk_sphere(Mesh *m, V3 c, float rad, int seg, int rings,
                      uint8_t cr, uint8_t cg, uint8_t cb)
{
    for (int j = 0; j < rings; ++j) {
        float p0 = (float)j / rings * PI, p1 = (float)(j + 1) / rings * PI;
        for (int i = 0; i < seg; ++i) {
            float u0 = (float)i / seg * TAU, u1 = (float)(i + 1) / seg * TAU;
            float uu[4] = {u0, u1, u1, u0}, pp[4] = {p0, p0, p1, p1};
            V3 q[4];
            for (int k = 0; k < 4; ++k) {
                V3 d = v3(sinf(pp[k]) * cosf(uu[k]), cosf(pp[k]), sinf(pp[k]) * sinf(uu[k]));
                q[k] = vadd(c, vmul(d, rad));
            }
            V3 nrm = vnorm(vsub(q[0], c));
            mesh_push(m, quad_make(q[0], q[1], q[2], q[3], nrm, cr, cg, cb));
        }
    }
}

/* capsule = cylinder + two hemispheres. y is the limb axis. */
void mk_capsule(Mesh *m, V3 c, float rad, float half_h, int seg, int rings,
                       uint8_t cr, uint8_t cg, uint8_t cb)
{
    for (int i = 0; i < seg; ++i) {
        float u0 = (float)i / seg * TAU, u1 = (float)(i + 1) / seg * TAU;
        V3 a = v3(cosf(u0) * rad, -half_h, sinf(u0) * rad);
        V3 b = v3(cosf(u1) * rad, -half_h, sinf(u1) * rad);
        V3 cc = v3(cosf(u1) * rad, half_h, sinf(u1) * rad);
        V3 d = v3(cosf(u0) * rad, half_h, sinf(u0) * rad);
        V3 nrm = vnorm(v3(cosf((u0 + u1) * 0.5f), 0, sinf((u0 + u1) * 0.5f)));
        mesh_push(m, quad_make(vadd(c, a), vadd(c, b), vadd(c, cc), vadd(c, d), nrm, cr, cg, cb));
    }
    for (int cap = 0; cap < 2; ++cap) {
        float sign = cap ? 1.0f : -1.0f;
        for (int j = 0; j < rings; ++j) {
            float p0 = (float)j / rings * (PI * 0.5f), p1 = (float)(j + 1) / rings * (PI * 0.5f);
            for (int i = 0; i < seg; ++i) {
                float u0 = (float)i / seg * TAU, u1 = (float)(i + 1) / seg * TAU;
                float uu[4] = {u0, u1, u1, u0}, pp[4] = {p0, p0, p1, p1};
                V3 q[4];
                for (int k = 0; k < 4; ++k) {
                    float rr = rad * cosf(pp[k]);
                    /* sign multiplies the whole height term, not just the cap offset */
                    float y = sign * (half_h + rad * sinf(pp[k]));
                    q[k] = vadd(c, v3(rr * cosf(uu[k]), y, rr * sinf(uu[k])));
                }
                V3 nrm = vnorm(vsub(q[0], vadd(c, v3(0, sign * half_h, 0))));
                mesh_push(m, quad_make(q[0], q[1], q[2], q[3], nrm, cr, cg, cb));
            }
        }
    }
}

void mk_cone(Mesh *m, V3 c, float rb, float rt, float half_h, int seg,
                    uint8_t cr, uint8_t cg, uint8_t cb)
{
    float slope = (rb - rt) / (2.0f * half_h);
    for (int i = 0; i < seg; ++i) {
        float u0 = (float)i / seg * TAU, u1 = (float)(i + 1) / seg * TAU;
        V3 a = v3(rb * cosf(u0), -half_h, rb * sinf(u0));
        V3 b = v3(rb * cosf(u1), -half_h, rb * sinf(u1));
        V3 cc = v3(rt * cosf(u1), half_h, rt * sinf(u1));
        V3 d = v3(rt * cosf(u0), half_h, rt * sinf(u0));
        float um = (u0 + u1) * 0.5f;
        V3 nrm = vnorm(v3(cosf(um), slope, sinf(um)));
        mesh_push(m, quad_make(vadd(c, a), vadd(c, b), vadd(c, cc), vadd(c, d), nrm, cr, cg, cb));
    }
}

/* torus: ((sqrt(x^2+z^2)-R)^2 + y^2) must equal r^2 at every vertex */
void mk_torus(Mesh *m, V3 c, float R, float r, int seg, int tube,
                     uint8_t cr, uint8_t cg, uint8_t cb)
{
    for (int i = 0; i < seg; ++i) {
        float u0 = (float)i / seg * TAU, u1 = (float)(i + 1) / seg * TAU;
        for (int j = 0; j < tube; ++j) {
            float v0 = (float)j / tube * TAU, v1 = (float)(j + 1) / tube * TAU;
            float uu[4] = {u0, u1, u1, u0}, vv[4] = {v0, v0, v1, v1};
            V3 q[4];
            for (int k = 0; k < 4; ++k) {
                float rr = R + r * cosf(vv[k]);
                q[k] = vadd(c, v3(rr * cosf(uu[k]), r * sinf(vv[k]), rr * sinf(uu[k])));
            }
            V3 mid = vmul(vadd(vadd(q[0], q[1]), vadd(q[2], q[3])), 0.25f);
            V3 ring = v3(mid.x - c.x, 0, mid.z - c.z);
            V3 nrm = vnorm(vsub(mid, vadd(c, vmul(vnorm(ring), R))));
            mesh_push(m, quad_make(q[0], q[1], q[2], q[3], nrm, cr, cg, cb));
        }
    }
}

/* lathe: revolve a profile of (radius, height) pairs. A vase, a column, a cup. */
void mk_lathe(Mesh *m, V3 c, const float *prof, int pn, int seg,
                     uint8_t cr, uint8_t cg, uint8_t cb)
{
    for (int p = 0; p < pn - 1; ++p) {
        float r0 = prof[p * 2], y0 = prof[p * 2 + 1];
        float r1 = prof[(p + 1) * 2], y1 = prof[(p + 1) * 2 + 1];
        float dr = r1 - r0, dy = y1 - y0;
        float slope = (fabsf(dr) + fabsf(dy)) > 1e-6f ? -dr / (dy + 1e-6f) : 0.0f;
        for (int i = 0; i < seg; ++i) {
            float u0 = (float)i / seg * TAU, u1 = (float)(i + 1) / seg * TAU;
            V3 a = v3(r0 * cosf(u0), y0, r0 * sinf(u0));
            V3 b = v3(r0 * cosf(u1), y0, r0 * sinf(u1));
            V3 cc = v3(r1 * cosf(u1), y1, r1 * sinf(u1));
            V3 d = v3(r1 * cosf(u0), y1, r1 * sinf(u0));
            float um = (u0 + u1) * 0.5f;
            V3 nrm = vnorm(v3(cosf(um), slope, sinf(um)));
            mesh_push(m, quad_make(vadd(c, a), vadd(c, b), vadd(c, cc), vadd(c, d), nrm, cr, cg, cb));
        }
    }
}

/* Rounded box, the shape a cartoon head actually is.
 *
 * Every primitive in this file was a box, a sphere, or a solid of revolution, and none of them is the loaf the
 * reference heads are: wider than tall, flat top, tight but visible corner radius. Starting from a sphere gives a
 * ball; starting from a box gives the blocky look the platform has and the reference does not.
 *
 * A rounded box is the Minkowski sum of a box (half - r) and a sphere of radius r, so every surface point is
 * p_inner + r * normalise(p_outer - p_inner). Sampled as a grid per face; each cell gets the normal of its centre,
 * which shades as a soft corner instead of six flat sides meeting at a crease.
 */
void mk_rbox(Mesh *m, V3 c, V3 half, float rad, int seg, uint8_t r, uint8_t g, uint8_t b)
{
    if (seg < 2) seg = 2;
    if (seg > 24) seg = 24;
    float mn = half.x < half.y ? (half.x < half.z ? half.x : half.z) : (half.y < half.z ? half.y : half.z);
    if (rad > mn * MESH_RBOX_RADF) rad = mn * MESH_RBOX_RADF;
    if (rad < 0.0f) rad = 0.0f;
    V3 inner = {half.x - rad, half.y - rad, half.z - rad};

    static const int ax[6] = {2, 2, 1, 1, 0, 0};
    static const int sg[6] = {1, -1, 1, -1, 1, -1};

    for (int f = 0; f < 6; ++f) {
        int a = ax[f], i1 = (a + 1) % 3, i2 = (a + 2) % 3;
        if (f & 1) { int t = i1; i1 = i2; i2 = t; }
        float h1 = (&half.x)[i1], h2 = (&half.x)[i2];
        for (int j = 0; j < seg; ++j) {
            for (int i = 0; i < seg; ++i) {
                V3 q[4];
                float acc[3] = {0, 0, 0};
                for (int k = 0; k < 4; ++k) {
                    float u = -1.0f + 2.0f * (float)(i + (k == 1 || k == 2)) / (float)seg;
                    float v = -1.0f + 2.0f * (float)(j + (k >= 2)) / (float)seg;
                    V3 po = c, pi, d;
                    (&po.x)[a] += (float)sg[f] * (&half.x)[a];
                    (&po.x)[i1] += u * h1;
                    (&po.x)[i2] += v * h2;
                    for (int t = 0; t < 3; ++t) {
                        float x = (&po.x)[t] - (&c.x)[t];
                        float lim = (&inner.x)[t];
                        if (x > lim) x = lim;
                        if (x < -lim) x = -lim;
                        (&pi.x)[t] = (&c.x)[t] + x;
                    }
                    d.x = po.x - pi.x; d.y = po.y - pi.y; d.z = po.z - pi.z;
                    float L = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
                    if (L > MP_EPS_LEN) {
                        q[k].x = pi.x + rad * d.x / L;
                        q[k].y = pi.y + rad * d.y / L;
                        q[k].z = pi.z + rad * d.z / L;
                        acc[0] += d.x / L; acc[1] += d.y / L; acc[2] += d.z / L;
                    } else {
                        q[k] = po;
                        acc[f / 2] += (float)sg[f];
                    }
                }
                V3 n = {acc[0], acc[1], acc[2]};
                float nl = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
                if (nl > MP_EPS_LEN) { n.x /= nl; n.y /= nl; n.z /= nl; }
                else { n = (V3){0, 0, 1}; }
                mesh_push(m, quad_make(q[0], q[1], q[2], q[3], n, r, g, b));
            }
        }
    }
}

/* Flat ellipse, for the parts of a face that are drawn rather than built: eyes, pupils, mouths.
 *
 * A box cannot make an oval and a sphere cannot make a plate. The reference faces are large white ovals with a round
 * pupil and a single thin mouth line, and every one of those was being faked with a rectangle -- at 540 px a square eye
 * is the single most "modelled toy" cue on the whole character. Emitted as a triangle fan of degenerate quads (v3 == v2),
 * which is the engine's existing one-primitive convention from the OBJ loader, so nothing downstream needs to change.
 */
void mk_ellipse(Mesh *m, V3 c, float rx, float ry, int seg, uint8_t r, uint8_t g, uint8_t b)
{
    if (seg < 6) seg = 6;
    if (seg > 64) seg = 64;
    const V3 n = {0, 0, 1};
    for (int i = 0; i < seg; ++i) {
        float a0 = TAU * (float)i / (float)seg;
        float a1 = TAU * (float)(i + 1) / (float)seg;
        V3 v0 = v3(c.x, c.y, c.z);
        V3 v1 = v3(c.x + rx * cosf(a0), c.y + ry * sinf(a0), c.z);
        V3 v2 = v3(c.x + rx * cosf(a1), c.y + ry * sinf(a1), c.z);
        mesh_push(m, quad_make(v0, v1, v2, v2, n, r, g, b));
    }
}
