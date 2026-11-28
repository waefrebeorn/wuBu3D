/* wu_shadow implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_shadow.h"
#include <string.h>



/* ---------------------------------------------------------------- shadow map */

/* The shadow terms in Frame (smap/smat/stan/sbias) and shadow_at() already existed as a lookup with
   nothing to look at. This builds the map: a camera at the light aimed at the scene, depth rasterised
   into a square buffer. Deliberately one map and one tap first — hard edges are visible and wrong, but
   a missing shadow is worse: without it nothing is grounded. */

void shadow_raster_tri(Frame *f, V3 a, V3 b, V3 c)
{
    const float *m = f->shadow.mat;
    float av[3], bv[3], cv[3];
    V3 vs[3] = {a, b, c};
    for (int k = 0; k < 3; ++k) {
        float *o = k == 0 ? av : (k == 1 ? bv : cv);
        o[0] = m[0] * vs[k].x + m[1] * vs[k].y + m[2] * vs[k].z + m[3];
        o[1] = m[4] * vs[k].x + m[5] * vs[k].y + m[6] * vs[k].z + m[7];
        o[2] = m[8] * vs[k].x + m[9] * vs[k].y + m[10] * vs[k].z + m[11];
    }
    if (av[2] <= 0.05f || bv[2] <= 0.05f || cv[2] <= 0.05f) return;   /* no near clipping in light space */
    float inv = 1.0f / f->shadow.tan;
    float ax = (av[0] / av[2] * inv * 0.5f + 0.5f) * f->shadow.ssize;
    float ay = (0.5f - av[1] / av[2] * inv * 0.5f) * f->shadow.ssize;
    float bx = (bv[0] / bv[2] * inv * 0.5f + 0.5f) * f->shadow.ssize;
    float by = (0.5f - bv[1] / bv[2] * inv * 0.5f) * f->shadow.ssize;
    float cx = (cv[0] / cv[2] * inv * 0.5f + 0.5f) * f->shadow.ssize;
    float cy = (0.5f - cv[1] / cv[2] * inv * 0.5f) * f->shadow.ssize;
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-6f) return;
    float ia = 1.0f / area, iza = 1.0f / av[2], izb = 1.0f / bv[2], izc = 1.0f / cv[2];

    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > f->shadow.ssize - 1) x1 = f->shadow.ssize - 1;
    if (y1 > f->shadow.ssize - 1) y1 = f->shadow.ssize - 1;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float w0 = ((bx - px) * (cy - py) - (cx - px) * (by - py)) * ia;
            float w1 = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) * ia;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
            float z = 1.0f / (w0 * iza + w1 * izb + w2 * izc);
            int i = y * f->shadow.ssize + x;
            if (z < f->shadow.smap[i]) f->shadow.smap[i] = z;
        }
}

void shadow_draw(Frame *f, Node *n, M4 parent)
{
    if (!n) return;
    M4 w = m4_mul(parent, m4_trs(n->pos, n->rot_y, n->scale));
    if (n->visible && n->has_mesh)
        for (int i = 0; i < n->mesh.n; ++i) {
            Quad q = n->mesh.q[i];
            V3 p[4];
            for (int k = 0; k < 4; ++k) p[k] = m4_point(w, q.v[k]);
            shadow_raster_tri(f, p[0], p[1], p[2]);
            shadow_raster_tri(f, p[0], p[2], p[3]);
        }
    for (Node *c = n->child; c; c = c->sibling) shadow_draw(f, c, w);
}

/* returns the number of shadow texels written */
int shadow_build(Frame *f, Scene *s, V3 light, V3 centre, int size, float fov_deg, float bias)
{
    free(f->shadow.smap);
    f->shadow.ssize = size;
    f->shadow.bias = bias;
    f->shadow.tan = tanf(fov_deg * PI / 360.0f);
    f->shadow.smap = (float *)malloc((size_t)size * size * sizeof(float));
    if (!f->shadow.smap) return 0;
    for (int i = 0; i < size * size; ++i) f->shadow.smap[i] = 1e30f;

    V3 fwd = vnorm(vsub(centre, light));
    V3 ref = v3(0, 1, 0);
    V3 r = vcross(fwd, ref);
    if (vlen(r) < 1e-4f) { ref = v3(0, 0, 1); r = vcross(fwd, ref); }
    r = vnorm(r);
    V3 u = vnorm(vcross(r, fwd));
    f->shadow.mat[0] = r.x; f->shadow.mat[1] = r.y; f->shadow.mat[2] = r.z;  f->shadow.mat[3] = -vdot(r, light);
    f->shadow.mat[4] = u.x; f->shadow.mat[5] = u.y; f->shadow.mat[6] = u.z;  f->shadow.mat[7] = -vdot(u, light);
    f->shadow.mat[8] = fwd.x; f->shadow.mat[9] = fwd.y; f->shadow.mat[10] = fwd.z; f->shadow.mat[11] = -vdot(fwd, light);

    shadow_draw(f, s->root, m4_identity());
    int written = 0;
    for (int i = 0; i < size * size; ++i) written += f->shadow.smap[i] < 1e30f;
    return written;
}

