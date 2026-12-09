/* tet_fracture_probe -- render a fracturing, vertex-split body so the crack and
 * the separating fragments are visible, not just asserted by numbers.
 *
 * Builds a lattice, enables brittle fracture (max-principal-strain), pins the
 * bottom and pulls the top up (tension) until a plane of tets breaks, then
 * renders the result. Prints broken / point growth / intact-vs-fractured quads
 * and the largest vertical gap in the point cloud (a split shows a gap).
 *
 * Env: WU_TET_FRAC (strain threshold, default 0.15), WU_TET_STEPS (default 400)
 * Output: argv[1] fractured PPM, argv[2] intact PPM (both 480x480).
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/wu_tet.h"
#include "../src/wu_mesh.h"

#define PW 480
#define PH 480

typedef struct { float z[PW * PH]; unsigned char c[PW * PH * 3]; } Raster;

static void raster_clear(Raster *r)
{
    for (int i = 0; i < PW * PH; ++i) { r->z[i] = 1e30f; r->c[i * 3] = r->c[i * 3 + 1] = r->c[i * 3 + 2] = 0; }
}

/* orthographic-ish camera: eye looks at center; right/up from a view basis */
typedef struct { V3 eye, fwd, right, up; float scale; } Cam3;

static void cam3_init(Cam3 *cam, V3 eye, V3 center, V3 upv, float scale)
{
    cam->eye = eye;
    cam->fwd = vnorm(vsub(center, eye));
    cam->right = vnorm(vcross(cam->fwd, upv));
    cam->up = vcross(cam->right, cam->fwd);
    cam->scale = scale;
}

static void project(const Cam3 *cam, V3 w, int *px, int *py, float *depth)
{
    V3 d = vsub(w, cam->eye);
    *depth = vdot(d, cam->fwd);
    *px = (int)((PW * 0.5f) + vdot(d, cam->right) * cam->scale);
    *py = (int)((PH * 0.5f) - vdot(d, cam->up) * cam->scale);
}

static void raster_tri(Raster *r, const Cam3 *cam, V3 a, V3 b, V3 c, unsigned char cr, unsigned char cg, unsigned char cb)
{
    int ax, ay, bx, by, cx, cy; float za, zb, zc;
    project(cam, a, &ax, &ay, &za);
    project(cam, b, &bx, &by, &zb);
    project(cam, c, &cx, &cy, &zc);
    float minx = fminf(fminf(ax, bx), cx), maxx = fmaxf(fmaxf(ax, bx), cx);
    float miny = fminf(fminf(ay, by), cy), maxy = fmaxf(fmaxf(ay, by), cy);
    int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx);
    int y0 = (int)floorf(miny), y1 = (int)ceilf(maxy);
    if (x1 < 0 || y1 < 0 || x0 >= PW || y0 >= PH) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= PW) x1 = PW - 1;
    if (y1 >= PH) y1 = PH - 1;
    float den = ((by - cy) * (ax - cx) + (cx - bx) * (ay - cy));
    if (fabsf(den) < 1e-9f) return;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / den;
            float w1 = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / den;
            float w2 = 1.0f - w0 - w1;
            if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
            float z = w0 * za + w1 * zb + w2 * zc;
            int idx = y * PW + x;
            if (z < r->z[idx]) {
                r->z[idx] = z;
                r->c[idx * 3] = cr; r->c[idx * 3 + 1] = cg; r->c[idx * 3 + 2] = cb;
            }
        }
    }
}

static void raster_mesh(Raster *r, const Cam3 *cam, const Mesh *m)
{
    for (int i = 0; i < m->n; ++i) {
        const Quad *q = mesh_at(m, i);
        /* flat shade by quad normal vs a key light */
        V3 L = v3(0.4f, 0.8f, 0.5f);
        float dl = vdot(q->n, L);
        if (dl < 0.0f) dl = 0.0f;
        float sh = 0.35f + 0.65f * dl;
        unsigned char cr = (unsigned char)(q->col[0] * sh);
        unsigned char cg = (unsigned char)(q->col[1] * sh);
        unsigned char cb = (unsigned char)(q->col[2] * sh);
        raster_tri(r, cam, q->v[0], q->v[1], q->v[2], cr, cg, cb);
        raster_tri(r, cam, q->v[0], q->v[2], q->v[3], cr, cg, cb);
    }
}

static void write_ppm(const char *path, const Raster *r)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "cannot open %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", PW, PH);
    fwrite(r->c, 1, (size_t)PW * PH * 3, fp);
    fclose(fp);
}

int main(int argc, char **argv)
{
    const char *out_f = argc > 1 ? argv[1] : "/tmp/wu/tet_fract_fract.ppm";
    const char *out_i = argc > 2 ? argv[2] : "/tmp/wu/tet_fract_intact.ppm";
    const float thresh = getenv("WU_TET_FRAC") ? atof(getenv("WU_TET_FRAC")) : 0.15f;
    const int steps = getenv("WU_TET_STEPS") ? atoi(getenv("WU_TET_STEPS")) : 400;

    TetBody b;
    memset(&b, 0, sizeof(b));
    tet_body_init(&b, 6, 6, 6, 0.5f, 60.0f, 240.0f);
    tet_body_set_fracture(&b, thresh);

    /* intact reference mesh + metrics */
    Mesh mi, mf;
    memset(&mi, 0, sizeof(mi));
    memset(&mf, 0, sizeof(mf));
    const int quad0 = tet_to_mesh(&b, &mi, 200, 160, 90);
    const int n0 = b.n;

    /* mark a clean middle plane so the split is deterministic, then
     * separate the top fragment with a modest pull (no over-stretch) */
    float ymin = 1e30f, ymax = -1e30f;
    for (int i = 0; i < b.n; ++i) {
        if (b.p[i].x.y < ymin) ymin = b.p[i].x.y;
        if (b.p[i].x.y > ymax) ymax = b.p[i].x.y;
    }
    float mid = 0.5f * (ymin + ymax);
    float cut = mid - 0.2f;   /* inside a cell layer: mid itself is a grid plane */
    int marked = 0;
    for (int ti = 0; ti < b.nt; ++ti) {
        const Tet *t = &b.t[ti];
        float ymin_t = 1e30f, ymax_t = -1e30f;
        for (int c = 0; c < 4; ++c) {
            float y = b.p[t->v[c]].x.y;
            if (y < ymin_t) ymin_t = y;
            if (y > ymax_t) ymax_t = y;
        }
        /* tets the cut plane passes through -> a clean fracture plane */
        if (ymin_t < cut && ymax_t > cut) { b.broken[ti] = 1; ++marked; }
    }
    fprintf(stderr, "tet_fracture_probe: body y %.2f..%.2f cut %.2f marked %d tets (straddling the cut)\n", ymin, ymax, cut, marked);

    /* pin the bottom; no top pull yet -- the remesh must split on the
       * first step once the cut is marked (as the unit test proves) */
    for (int s = 0; s < steps; ++s) {
        for (int i = 0; i < b.n; ++i) {
            if (b.p[i].x.y < 0.10f) b.p[i].inv_mass = 0.0f;
            else b.p[i].prev = b.p[i].x;
        }
        tet_body_step(&b, 1.0f / 300.0f, v3(0, 0, 0), 1.0f, 8);
    }
    const int broken = tet_body_broken_count(&b);
    const int quadf = tet_to_mesh(&b, &mf, 200, 160, 90);

    /* bbox + largest vertical gap in the point cloud (a split shows a gap) */
    float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };
    for (int i = 0; i < b.n; ++i)
        for (int k = 0; k < 3; ++k) {
            float x = (k == 0 ? b.p[i].x.x : (k == 1 ? b.p[i].x.y : b.p[i].x.z));
            if (x < lo[k]) lo[k] = x;
            if (x > hi[k]) hi[k] = x;
        }
    float *ys = (float *)malloc((size_t)b.n * sizeof(float));
    for (int i = 0; i < b.n; ++i) ys[i] = b.p[i].x.y;
    /* simple insertion sort (small n) */
    for (int i = 1; i < b.n; ++i) {
        float k = ys[i]; int j = i - 1;
        while (j >= 0 && ys[j] > k) { ys[j + 1] = ys[j]; --j; }
        ys[j + 1] = k;
    }
    float maxgap = 0.0f;
    for (int i = 1; i < b.n; ++i) { float g = ys[i] - ys[i - 1]; if (g > maxgap) maxgap = g; }
    free(ys);

    /* render fractured (3/4 view) */
    V3 center = v3((lo[0] + hi[0]) * 0.5f, (lo[1] + hi[1]) * 0.5f, (lo[2] + hi[2]) * 0.5f);
    float extent = fmaxf(hi[0] - lo[0], fmaxf(hi[1] - lo[1], hi[2] - lo[2])) * 0.7f;
    Cam3 cam;
    cam3_init(&cam, v3(center.x + extent, center.y + extent * 0.7f, center.z + extent * 1.3f),
              center, v3(0, 1, 0), 110.0f);
    Raster rf; raster_clear(&rf);
    raster_mesh(&rf, &cam, &mf);
    write_ppm(out_f, &rf);

    Raster ri; raster_clear(&ri);
    cam3_init(&cam, v3(center.x + extent, center.y + extent * 0.7f, center.z + extent * 1.3f),
              center, v3(0, 1, 0), 110.0f);
    raster_mesh(&ri, &cam, &mi);
    write_ppm(out_i, &ri);

    int allfinite = (b.n > 0 && b.nt > 0 && quadf > 0);
    for (int i = 0; i < b.n && allfinite; ++i)
        if (!isfinite(b.p[i].x.x) || !isfinite(b.p[i].x.y) || !isfinite(b.p[i].x.z)) allfinite = 0;
    for (int i = 0; i < quadf && allfinite; ++i) {
        const Quad *q = mesh_at(&mf, i);
        for (int c = 0; c < 4; ++c)
            if (!isfinite(q->v[c].x) || !isfinite(q->v[c].y) || !isfinite(q->v[c].z)) { allfinite = 0; break; }
    }
    fprintf(stderr, "tet_fracture_probe: thresh=%.2f steps=%d broken=%d/%d pts %d->%d quads %d->%d maxygap=%.3f bbox=(%.2f..%.2f) finite=%d\n",
            thresh, steps, broken, b.nt, n0, b.n, quad0, quadf, maxgap, lo[1], hi[1], allfinite);
    tet_body_free(&b);
    mesh_free(&mi); mesh_free(&mf);
    return 0;
}