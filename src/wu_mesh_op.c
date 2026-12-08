/* wu_mesh simplification — split out of the 461-line wu_mesh.c.

   Split by job, not by line count: topology, OBJ I/O, simplification and primitive construction were four unrelated
   pieces of code sharing one translation unit, so editing a constructor rebuilt the QEM solver and a reader of
   mesh_weld scrolled past six primitives. Declarations stay in wu_mesh.h (the mesh module's contract); each unit
   includes only what it uses.

   The QEM helpers (`SVtx`, `quadric_plane`, `quadric_error`, `tri_quadric`) moved here with `mesh_simplify`: they were
   file-static in the middle of the core, which is exactly why the first attempt at this split failed to compile — the
   solver was never self-contained, it only looked that way from inside one file. */
#define _POSIX_C_SOURCE 200809L
#include "wu_mesh.h"

/* Default alpha for emitted quads (value unchanged). */
#define MESH_OP_ALPHA 255
#include <string.h>
#include <stdio.h>

typedef struct { V3 p; double q[10]; int alive; } SVtx;      /* quadric: symmetric 4x4, 10 unique terms */
typedef struct { int a, b, c; int alive; } STri;

static void quadric_plane(double *q, V3 n, double d)
{
    double a = n.x, b = n.y, c = n.z;
    q[0] += a * a; q[1] += a * b; q[2] += a * c; q[3] += a * d;
    q[4] += b * b; q[5] += b * c; q[6] += b * d;
    q[7] += c * c; q[8] += c * d;
    q[9] += d * d;
}

static double quadric_error(const double *q, V3 p)
{
    double x = p.x, y = p.y, z = p.z;
    return q[0] * x * x + 2 * q[1] * x * y + 2 * q[2] * x * z + 2 * q[3] * x +
           q[4] * y * y + 2 * q[5] * y * z + 2 * q[6] * y +
           q[7] * z * z + 2 * q[8] * z + q[9];
}

static double tri_quadric(const SVtx *v, int a, int b, int c, double *out)
{
    V3 u = vsub(v[b].p, v[a].p), w = vsub(v[c].p, v[a].p);
    V3 n = vcross(u, w);
    double len = (double)vlen(n);
    if (len < 1e-12) return 0.0;
    n = vmul(n, (float)(1.0 / len));
    double d = -((double)n.x * v[a].p.x + (double)n.y * v[a].p.y + (double)n.z * v[a].p.z);
    memset(out, 0, sizeof(double) * 10);
    quadric_plane(out, n, d);
    return 1.0;
}

int mesh_simplify(Mesh *m, int target_quads)
{
    if (!m || !m->head || m->n < 2 || target_quads < 1) return -1;
    int maxv = m->n * 4, maxt = m->n * 2;
    SVtx *v = (SVtx *)calloc((size_t)maxv, sizeof(SVtx));
    STri *t = (STri *)calloc((size_t)maxt, sizeof(STri));
    if (!v || !t) { free(v); free(t); return -2; }

    /* weld by position so the solve sees a surface, not a soup */
    int nv = 0;
    int *idx = (int *)malloc((size_t)maxv * sizeof(int));
    if (!idx) { free(v); free(t); return -2; }
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) {
            V3 p = (*mesh_at(m, i)).v[k];
            int hit = -1;
            for (int s = 0; s < nv; ++s) {
                V3 d = vsub(p, v[s].p);
                if (vdot(d, d) < 1e-9f) { hit = s; break; }
            }
            if (hit < 0) { v[nv].p = p; v[nv].alive = 1; hit = nv++; }
            idx[i * 4 + k] = hit;
        }

    int nt = 0;
    for (int i = 0; i < m->n; ++i) {
        int a = idx[i * 4], b = idx[i * 4 + 1], c = idx[i * 4 + 2], d = idx[i * 4 + 3];
        if (a == b || b == c) continue;
        t[nt].a = a; t[nt].b = b; t[nt].c = c; t[nt].alive = 1; nt++;
        if (c != d && a != c) { t[nt].a = a; t[nt].b = c; t[nt].c = d; t[nt].alive = 1; nt++; }
    }
    for (int i = 0; i < nt; ++i) {
        double q[10];
        if (tri_quadric(v, t[i].a, t[i].b, t[i].c, q) > 0.0)
            for (int k = 0; k < 10; ++k) {
                v[t[i].a].q[k] += q[k];
                v[t[i].b].q[k] += q[k];
                v[t[i].c].q[k] += q[k];
            }
    }

    /* The budget is in OUTPUT FACES: each surviving triangle is emitted as one degenerate quad, so asking
       for 300 faces means 300 triangles. Counting "quads in" against "triangles out" made the number mean
       two different things depending on which side of the function you stood on.
       Asking for at least what exists is a no-op — without it the function re-tessellates a mesh nobody
       asked it to touch, silently changing its topology. */
    if (target_quads >= nt) { free(v); free(t); free(idx); return m->n; }
    int alive_tris = nt;
    while (alive_tris > target_quads) {
        double best = 1e30;
        int bi = -1, bj = -1;
        for (int i = 0; i < nt; ++i) {
            if (!t[i].alive) continue;
            int e[3][2] = {{t[i].a, t[i].b}, {t[i].b, t[i].c}, {t[i].c, t[i].a}};
            for (int k = 0; k < 3; ++k) {
                int a = e[k][0], b = e[k][1];
                if (!v[a].alive || !v[b].alive) continue;
                V3 mid = vmul(vadd(v[a].p, v[b].p), 0.5f);
                double q[10];
                for (int z = 0; z < 10; ++z) q[z] = v[a].q[z] + v[b].q[z];
                double err = quadric_error(q, mid);
                if (err < best) { best = err; bi = a; bj = b; }
            }
        }
        if (bi < 0 || bj < 0) break;
        V3 mid = vmul(vadd(v[bi].p, v[bj].p), 0.5f);
        v[bi].p = mid;
        for (int z = 0; z < 10; ++z) v[bi].q[z] += v[bj].q[z];
        v[bj].alive = 0;
        for (int i = 0; i < nt; ++i) {
            if (!t[i].alive) continue;
            if (t[i].a == bj) t[i].a = bi;
            if (t[i].b == bj) t[i].b = bi;
            if (t[i].c == bj) t[i].c = bi;
            if (t[i].a == t[i].b || t[i].b == t[i].c || t[i].c == t[i].a) {
                t[i].alive = 0;
                alive_tris--;
            }
        }
        if (alive_tris < 1) break;
    }

    /* emit back: each surviving triangle becomes a degenerate quad */
    Mesh out;
    mesh_init(&out);
    for (int i = 0; i < nt; ++i) {
        if (!t[i].alive) continue;
        Quad q;
        q.v[0] = v[t[i].a].p; q.v[1] = v[t[i].b].p; q.v[2] = v[t[i].c].p; q.v[3] = v[t[i].c].p;
        q.n = v3(0, 0, 1);
        q.col[0] = (*mesh_at(m, 0)).col[0]; q.col[1] = (*mesh_at(m, 0)).col[1]; q.col[2] = (*mesh_at(m, 0)).col[2];
        q.alpha = MESH_OP_ALPHA;
        mesh_push(&out, q);
    }
    mesh_normals(&out);
    mesh_free(m);
    *m = out;
    free(v); free(t); free(idx);
    return m->n;
}

Quad quad_make(V3 a, V3 b, V3 c, V3 d, V3 n, uint8_t r, uint8_t g, uint8_t bl)
{
    Quad q;
    q.v[0] = a; q.v[1] = b; q.v[2] = c; q.v[3] = d;
    q.n = n;
    q.col[0] = r; q.col[1] = g; q.col[2] = bl;
    q.alpha = MESH_OP_ALPHA;
    return q;
}

/* ---- primitives: each one is checked against its own defining equation in the test suite ---- */
