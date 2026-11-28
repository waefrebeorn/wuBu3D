/* wu_mesh implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_mesh.h"
#include <string.h>   /* memset in the QEM solver */
#include <stdio.h>


/* ---------------------------------------------------------------- mesh */





void mesh_init(Mesh *m) { m->q = NULL; m->n = 0; m->cap = 0; }
void mesh_free(Mesh *m) { free(m->q); m->q = NULL; m->n = m->cap = 0; }

void mesh_push(Mesh *m, Quad q)
{
    if (m->n == m->cap) {
        m->cap = m->cap ? m->cap * 2 : 64;
        m->q = (Quad *)realloc(m->q, (size_t)m->cap * sizeof(Quad));
        if (!m->q) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    m->q[m->n++] = q;
}

/* Weld: snap every corner within eps of an earlier corner onto it. O(n^2) on purpose — a mesh that needs
   welding is one that came from a file, and files are read once, not per frame. */
int mesh_weld(Mesh *m, float eps)
{
    if (!m || !m->q || m->n < 1) return 0;
    float e2 = (eps > 1e-6f ? eps : 1e-6f);
    e2 *= e2;
    int merged = 0;
    V3 *seen = (V3 *)malloc((size_t)m->n * 4 * sizeof(V3));
    if (!seen) return 0;
    int nseen = 0;
    for (int i = 0; i < m->n; ++i) {
        V3 *c[4] = {&m->q[i].v[0], &m->q[i].v[1], &m->q[i].v[2], &m->q[i].v[3]};
        for (int k = 0; k < 4; ++k) {
            V3 p = *c[k];
            int hit = -1;
            for (int s = 0; s < nseen; ++s) {
                V3 d = vsub(p, seen[s]);
                if (vdot(d, d) <= e2) { hit = s; break; }
            }
            if (hit >= 0) { *c[k] = seen[hit]; merged++; }
            else if (nseen < m->n * 4) seen[nseen++] = p;
        }
    }
    free(seen);
    return merged;
}

/* Flat normals from the corners: the engine stores a normal per quad, so a mesh that arrives without one
   (or with a wrong one) is unusable by the shade pass. */
void mesh_normals(Mesh *m)
{
    if (!m || !m->q) return;
    for (int i = 0; i < m->n; ++i) {
        Quad *q = &m->q[i];
        V3 u = vsub(q->v[1], q->v[0]), v = vsub(q->v[3], q->v[0]);
        V3 n = vcross(u, v);
        float l = vlen(n);
        q->n = l > 1e-9f ? vmul(n, 1.0f / l) : v3(0, 0, 1);
    }
}

/* ---------------------------------------------------------------- asset IO */

/* Minimal, honest OBJ: `v` and `f` lines, faces as `a`, `a/b`, `a//c` or `a/b/c`, polygons fanned into
   triangles. Anything else is skipped rather than guessed at — a parser that invents geometry is worse than
   one that reports it could not read the file. */
int mesh_load_obj(Mesh *m, const char *path)
{
    if (!m || !path) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -2;
    V3 *verts = NULL;
    int nv = 0, capv = 0;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == 'v' && (line[1] == ' ' || line[1] == '\t')) {
            float x, y, z;
            if (sscanf(line + 1, "%f %f %f", &x, &y, &z) == 3) {
                if (nv == capv) {
                    capv = capv ? capv * 2 : 64;
                    V3 *nv2 = (V3 *)realloc(verts, (size_t)capv * sizeof(V3));
                    if (!nv2) { free(verts); fclose(f); return -2; }
                    verts = nv2;
                }
                verts[nv++] = v3(x, y, z);
            }
        } else if (line[0] == 'f' && (line[1] == ' ' || line[1] == '\t')) {
            int idx[16], n = 0;
            char *p = line + 1;
            while (n < 16) {
                while (*p == ' ' || *p == '\t') ++p;
                if (*p < '0' || *p > '9') break;
                idx[n++] = atoi(p) - 1;
                while (*p && *p != ' ' && *p != '\t' && *p != '\n') ++p;   /* skip /uv/normal */
            }
            /* a 4-gon stays one quad — fanning it into two triangles would double the count on every
               round trip and turn the engine's one primitive into two */
            if (n == 4 && idx[0] >= 0 && idx[1] >= 0 && idx[2] >= 0 && idx[3] >= 0 &&
                idx[0] < nv && idx[1] < nv && idx[2] < nv && idx[3] < nv) {
                Quad q;
                q.v[0] = verts[idx[0]]; q.v[1] = verts[idx[1]];
                q.v[2] = verts[idx[2]]; q.v[3] = verts[idx[3]];
                q.n = v3(0, 0, 1);
                q.col[0] = 200; q.col[1] = 200; q.col[2] = 200;
                q.alpha = 255;
                mesh_push(m, q);
            } else {
                for (int k = 1; k + 1 < n; ++k) {
                    int a = idx[0], b = idx[k], c = idx[k + 1];
                    if (a < 0 || b < 0 || c < 0 || a >= nv || b >= nv || c >= nv) continue;
                    Quad q;
                    q.v[0] = verts[a]; q.v[1] = verts[b]; q.v[2] = verts[c]; q.v[3] = verts[c];
                    q.n = v3(0, 0, 1);
                    q.col[0] = 200; q.col[1] = 200; q.col[2] = 200;
                    q.alpha = 255;
                    mesh_push(m, q);
                }
            }
        }
    }
    free(verts);
    fclose(f);
    mesh_normals(m);
    return 0;
}

int mesh_save_obj(const Mesh *m, const char *path)
{
    if (!m || !path) return -1;
    FILE *f = fopen(path, "w");
    if (!f) return -2;
    int vcount = 0;
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) {
            V3 p = m->q[i].v[k];
            fprintf(f, "v %.6f %.6f %.6f\n", p.x, p.y, p.z);
            vcount++;
        }
    for (int i = 0; i < m->n; ++i) {
        int base = i * 4 + 1;
        /* a degenerate quad (v3 == v2) is written as the triangle it is */
        if (vlen(vsub(m->q[i].v[3], m->q[i].v[2])) < 1e-9f)
            fprintf(f, "f %d %d %d\n", base, base + 1, base + 2);
        else
            fprintf(f, "f %d %d %d %d\n", base, base + 1, base + 2, base + 3);
    }
    fclose(f);
    return 0;
}

void mesh_bounds(const Mesh *m, V3 *lo, V3 *hi)
{
    V3 mn = v3(1e30f, 1e30f, 1e30f), mx = v3(-1e30f, -1e30f, -1e30f);
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) {
            V3 p = m->q[i].v[k];
            mn.x = fminf(mn.x, p.x); mn.y = fminf(mn.y, p.y); mn.z = fminf(mn.z, p.z);
            mx.x = fmaxf(mx.x, p.x); mx.y = fmaxf(mx.y, p.y); mx.z = fmaxf(mx.z, p.z);
        }
    if (lo) *lo = mn;
    if (hi) *hi = mx;
}

void mesh_transform(Mesh *m, M4 xf)
{
    if (!m) return;
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) m->q[i].v[k] = m4_point(xf, m->q[i].v[k]);
    mesh_normals(m);
}

/* ---------------------------------------------------------------- QEM simplification */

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
    if (!m || !m->q || m->n < 2 || target_quads < 1) return -1;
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
            V3 p = m->q[i].v[k];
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
        q.col[0] = m->q[0].col[0]; q.col[1] = m->q[0].col[1]; q.col[2] = m->q[0].col[2];
        q.alpha = 255;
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
    q.alpha = 255;
    return q;
}

/* ---- primitives: each one is checked against its own defining equation in the test suite ---- */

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

