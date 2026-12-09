/* wu_tet — volumetric tetrahedral elastic body (see wu_tet.h).

Lattice of particles, 6 Kuhn tets per cell around the main diagonal.
Stable Neo-Hookean constraint pair per tet (Macklin & Muller 2021):
  C_H = det(F) - gamma        (gamma = 1 + mu/lambda, rest-stable shift)
  C_D = sqrt(tr(F^T F))       (||F||_F)
  alpha_H = 1/(lambda V), alpha_D = 1/(mu V)   (0 = hard/incompressible)
solved XPBD local Gauss-Seidel. Gradients (supplementary derivation):
with Ds = deformed edge matrix (columns e1..e3) and F = Ds DmInv,
  dC_H/dDs = cof(Ds) * det(DmInv),  cof(Ds) columns = [e2xe3, e3xe1, e1xe2]
  dC_D/dDs = (F/||F||) DmInv^T
corner gradients are the columns of those products; corner 0 takes the
negative sum. Ground truncation interleaves per iteration.
*/
#include "wu_tet.h"

/* structural constants: a Kuhn tet has TET_VERTS vertices in TET_DIM space;
   dminv stores two TET_DIM-wide column sets (TET_DIM + c and 2*TET_DIM + c) */
#define TET_VERTS 4
#define TET_DIM   3

/* ---- 3x3 helpers (row-major m[3*r+c], columns are the edge vectors) ---- */
static float m3_det(const float m[9])
{
    return m[0] * (m[4] * m[8] - m[5] * m[7])
         - m[1] * (m[3] * m[8] - m[5] * m[6])
         + m[2] * (m[3] * m[7] - m[4] * m[6]);
}

static int m3_inv(const float m[9], float out[9])
{
    const float det = m3_det(m);
    if (det == 0.0f) return -1;
    const float inv = 1.0f / det;
    out[0] =  (m[4] * m[8] - m[5] * m[7]) * inv;
    out[1] = -(m[1] * m[8] - m[2] * m[7]) * inv;
    out[2] =  (m[1] * m[5] - m[2] * m[4]) * inv;
    out[3] = -(m[3] * m[8] - m[5] * m[6]) * inv;
    out[4] =  (m[0] * m[8] - m[2] * m[6]) * inv;
    out[5] = -(m[0] * m[5] - m[2] * m[3]) * inv;
    out[6] =  (m[3] * m[7] - m[4] * m[6]) * inv;
    out[7] = -(m[0] * m[7] - m[1] * m[6]) * inv;
    out[8] =  (m[0] * m[4] - m[1] * m[3]) * inv;
    return 0;
}

/* G = Acols * DmInv^T expressed per column: gcol_c = sum_k dminv[c*3+k] * acol_k. */
static void grad_cols(const V3 acol[3], const float dminv[9], V3 gcol[3])
{
    for (int c = 0; c < 3; ++c) {
        V3 g = v3(0, 0, 0);
        for (int k = 0; k < 3; ++k)
            g = vadd(g, vmul(acol[k], dminv[c * 3 + k]));
        gcol[c] = g;
    }
}

/* One XPBD constraint projection. g = gradients for corners 1..3, corner 0
   gets -(g0+g1+g2). Returns the applied dlambda. */
static float xpbd_project(const V3 gcol[3], TetPoint *p0, TetPoint *p1,
                          TetPoint *p2, TetPoint *p3, float C,
                          float alpha_tilde, float *lam)
{
    const V3 g0 = vsub(v3(0, 0, 0), vadd(vadd(gcol[0], gcol[1]), gcol[2]));
    const V3 gv[4] = { g0, gcol[0], gcol[1], gcol[2] };
    TetPoint *pp[4] = { p0, p1, p2, p3 };
    float denom = alpha_tilde;
    for (int i = 0; i < TET_VERTS; ++i)
        denom += pp[i]->inv_mass * vdot(gv[i], gv[i]);
    if (denom <= 0.0f) return 0.0f;
    const float dl = (-C - alpha_tilde * (*lam)) / denom;
    for (int i = 0; i < TET_VERTS; ++i)
        pp[i]->x = vadd(pp[i]->x, vmul(gv[i], pp[i]->inv_mass * dl));
    *lam += dl;
    return dl;
}

static int tet_index_off(int i, int j, int k, int nx1, int ny1)
{
    (void)ny1;
    return (k * ny1 + j) * nx1 + i;
}

int tet_body_init(TetBody *b, int nx, int ny, int nz, float spacing,
                  float mu, float lambda)
{
    if (!b || nx <= 0 || ny <= 0 || nz <= 0 || spacing <= 0.0f || mu < 0.0f || lambda < 0.0f)
        return -1;
    memset(b, 0, sizeof(*b));
    const int nx1 = nx + 1, ny1 = ny + 1, nz1 = nz + 1;
    b->n = nx1 * ny1 * nz1;
    b->nt = 6 * nx * ny * nz;
    b->mu = mu;
    b->lambda = lambda;
    b->gamma = lambda > 0.0f ? 1.0f + mu / lambda : 1.0f;
    b->p = (TetPoint *)calloc((size_t)b->n, sizeof(TetPoint));
    b->t = (Tet *)calloc((size_t)b->nt, sizeof(Tet));
    b->lam_h = (float *)calloc((size_t)b->nt, sizeof(float));
    b->lam_d = (float *)calloc((size_t)b->nt, sizeof(float));
    if (!b->p || !b->t || !b->lam_h || !b->lam_d) { tet_body_free(b); return -1; }
    float *mass = (float *)calloc((size_t)b->n, sizeof(float));
    if (!mass) { tet_body_free(b); return -1; }
    for (int k = 0; k < nz1; ++k)
        for (int j = 0; j < ny1; ++j)
            for (int i = 0; i < nx1; ++i) {
                TetPoint *pt = &b->p[tet_index_off(i, j, k, nx1, ny1)];
                pt->x = v3((float)i * spacing, (float)j * spacing, (float)k * spacing);
                pt->prev = pt->x;
                pt->inv_mass = 1.0f;
            }
    /* Kuhn 6-tet split around the (0,0,0)-(1,1,1) diagonal. */
    static const int co[8][3] = {
        {0,0,0},{1,0,0},{0,1,0},{1,1,0},{0,0,1},{1,0,1},{0,1,1},{1,1,1}
    };
    static const int tt[6][4] = {
        {0,1,3,7},{0,1,5,7},{0,2,3,7},{0,2,6,7},{0,4,5,7},{0,4,6,7}
    };
    int ti = 0;
    for (int k = 0; k < nz; ++k)
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                int corner[8];
                for (int c = 0; c < 8; ++c)
                    corner[c] = tet_index_off(i + co[c][0], j + co[c][1], k + co[c][2], nx1, ny1);
                for (int s = 0; s < 6; ++s, ++ti) {
                    Tet *t = &b->t[ti];
                    V3 X[4];
                    for (int q = 0; q < TET_VERTS; ++q) {
                        t->v[q] = corner[tt[s][q]];
                        X[q] = b->p[t->v[q]].x;
                    }
                    const V3 e1 = vsub(X[1], X[0]), e2 = vsub(X[2], X[0]), e3 = vsub(X[3], X[0]);
                    const float dm[9] = { e1.x, e2.x, e3.x, e1.y, e2.y, e3.y, e1.z, e2.z, e3.z };
                    const float det = m3_det(dm);
                    t->rest_vol = fabsf(det) / 6.0f;
                    if (m3_inv(dm, t->dminv) != 0) { free(mass); tet_body_free(b); return -1; }
                    for (int q = 0; q < TET_VERTS; ++q) mass[t->v[q]] += t->rest_vol * 0.25f;
                }
            }
    for (int i = 0; i < b->n; ++i)
        b->p[i].inv_mass = mass[i] > 0.0f ? 1.0f / mass[i] : 0.0f;
    free(mass);
    b->remesh_key = -1;
    return 0;
}

void tet_body_free(TetBody *b)
{
    if (!b) return;
    free(b->p); free(b->t); free(b->lam_h); free(b->lam_d); free(b->broken);
    memset(b, 0, sizeof(*b));
}

float tet_body_volume(const TetBody *b)
{
    if (!b) return 0.0f;
    float vol = 0.0f;
    for (int ti = 0; ti < b->nt; ++ti) {
        const Tet *t = &b->t[ti];
        const V3 a = b->p[t->v[0]].x, c1 = b->p[t->v[1]].x, c2 = b->p[t->v[2]].x, c3 = b->p[t->v[3]].x;
        vol += fabsf(vdot(vsub(c1, a), vcross(vsub(c2, a), vsub(c3, a)))) / 6.0f;
    }
    return vol;
}

/* ---- fracture: brittle max-principal-strain fracture with vertex splitting ---- */

static int uf_find(int *uf, int x)
{
    while (uf[x] != x) { uf[x] = uf[uf[x]]; x = uf[x]; }
    return x;
}

static void uf_union(int *uf, int a, int b)
{
    a = uf_find(uf, a); b = uf_find(uf, b);
    if (a != b) uf[b] = a;
}

static float tet_comp(const V3 v, int r) { return r == 0 ? v.x : (r == 1 ? v.y : v.z); }

/* Max principal Green-Lagrange strain 0.5(sigma_max^2 - 1) of F (row-major,
   F[r*3+c], F = Ds*DmInv).  Power iteration on F^T F for sigma_max; tensile
   only so pure rotation/compression never fractures. 0 at F=I. */
float tet_max_principal_strain(const float F[9])
{
    float G[9] = { 0.0f };
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            G[r*3+c] = F[0*3+r]*F[0*3+c] + F[1*3+r]*F[1*3+c] + F[2*3+r]*F[2*3+c];
    float v[3] = { 1.0f, 1.0f, 1.0f };
    for (int it = 0; it < 64; ++it) {
        const float w0 = G[0]*v[0] + G[1]*v[1] + G[2]*v[2];
        const float w1 = G[3]*v[0] + G[4]*v[1] + G[5]*v[2];
        const float w2 = G[6]*v[0] + G[7]*v[1] + G[8]*v[2];
        const float n = sqrtf(w0*w0 + w1*w1 + w2*w2);
        if (n < 1e-12f) { v[0] = v[1] = v[2] = 0.0f; break; }
        v[0] = w0/n; v[1] = w1/n; v[2] = w2/n;
    }
    const float lam = v[0]*(G[0]*v[0]+G[1]*v[1]+G[2]*v[2])
                    + v[1]*(G[3]*v[0]+G[4]*v[1]+G[5]*v[2])
                    + v[2]*(G[6]*v[0]+G[7]*v[1]+G[8]*v[2]);
    if (lam <= 0.0f) return 0.0f;
    const float smax = sqrtf(lam);
    return 0.5f * (smax*smax - 1.0f);
}

void tet_body_set_fracture(TetBody *b, float strain)
{
    if (!b) return;
    if (strain <= 0.0f) { b->fracture_on = 0; b->fracture_strain = 0.0f; return; }
    b->fracture_on = 1;
    b->fracture_strain = strain;
    if (!b->broken) b->broken = (unsigned char *)calloc((size_t)b->nt, 1);
    else memset(b->broken, 0, (size_t)b->nt);
}

int tet_body_broken_count(const TetBody *b)
{
    if (!b || !b->broken) return 0;
    int n = 0;
    for (int i = 0; i < b->nt; ++i) n += b->broken[i] ? 1 : 0;
    return n;
}

/* After new tets break: split the body into the connected components of the
   unbroken tets (connectivity through vertices that no broken tet touches),
   then duplicate every crack vertex once per fragment so the pieces can
   actually separate.  Sticky: only adds points and remaps unbroken tets;
   broken tets stay out of the solve and the mesh. */
static void tet_fracture_remesh(TetBody *b)
{
    const int n0 = b->n, nt = b->nt;
    if (nt <= 0 || n0 <= 0 || !b->broken) return;
    unsigned char *is_crack = (unsigned char *)calloc((size_t)n0, 1);
    int *deg = (int *)calloc((size_t)n0, sizeof(int));
    int *start = (int *)malloc((size_t)(n0 + 1) * sizeof(int));
    int *fill = (int *)malloc((size_t)(n0 + 1) * sizeof(int));
    int *vtet = (int *)malloc((size_t)nt * TET_VERTS * sizeof(int));
    int *vcor = (int *)malloc((size_t)nt * TET_VERTS * sizeof(int));
    int *uf = (int *)malloc((size_t)nt * sizeof(int));
    int *kroot = (int *)malloc((size_t)nt * TET_VERTS * sizeof(int));
    int *kidx = (int *)malloc((size_t)nt * TET_VERTS * sizeof(int));
    if (!is_crack || !deg || !start || !fill || !vtet || !vcor || !uf || !kroot || !kidx) {
        free(is_crack); free(deg); free(start); free(fill); free(vtet); free(vcor); free(uf); free(kroot); free(kidx);
        return;
    }
    for (int ti = 0; ti < nt; ++ti)
        if (b->broken[ti])
            for (int c = 0; c < TET_VERTS; ++c) is_crack[b->t[ti].v[c]] = 1;
    for (int ti = 0; ti < nt; ++ti) {
        if (b->broken[ti]) continue;
        for (int c = 0; c < TET_VERTS; ++c) ++deg[b->t[ti].v[c]];
    }
    start[0] = 0;
    for (int v = 0; v < n0; ++v) start[v + 1] = start[v] + deg[v];
    memcpy(fill, start, (size_t)n0 * sizeof(int));
    for (int ti = 0; ti < nt; ++ti) {
        if (b->broken[ti]) continue;
        for (int c = 0; c < TET_VERTS; ++c) {
            const int v = b->t[ti].v[c];
            const int e = fill[v]++;
            vtet[e] = ti; vcor[e] = c;
        }
    }
    for (int i = 0; i < nt; ++i) uf[i] = i;
    for (int v = 0; v < n0; ++v) {
        if (is_crack[v]) continue;              /* crack vertices do not fuse fragments */
        int first = -1;
        for (int e = start[v]; e < start[v + 1]; ++e) {
            const int r = uf_find(uf, vtet[e]);
            if (first < 0) first = r; else uf_union(uf, first, r);
        }
    }
    int extra = 0;
    for (int v = 0; v < n0; ++v) {
        if (b->p[v].inv_mass <= 0.0f || !is_crack[v]) continue;
        int k = 0;
        for (int e = start[v]; e < start[v + 1]; ++e) {
            const int r = uf_find(uf, vtet[e]);
            int seen = 0;
            for (int q = 0; q < k; ++q) if (kroot[q] == r) { seen = 1; break; }
            if (!seen) kroot[k++] = r;
        }
        for (int q = 1; q < k; ++q) ++extra;
    }
    if (extra <= 0) {
        free(is_crack); free(deg); free(start); free(fill); free(vtet); free(vcor); free(uf); free(kroot); free(kidx);
        return;
    }
    TetPoint *np = (TetPoint *)realloc(b->p, (size_t)(b->n + extra) * sizeof(TetPoint));
    if (!np) {
        free(is_crack); free(deg); free(start); free(fill); free(vtet); free(vcor); free(uf); free(kroot); free(kidx);
        return;
    }
    b->p = np;
    int next = b->n;
    for (int v = 0; v < n0; ++v) {
        if (b->p[v].inv_mass <= 0.0f || !is_crack[v]) continue;
        int k = 0;
        for (int e = start[v]; e < start[v + 1]; ++e) {
            const int r = uf_find(uf, vtet[e]);
            int seen = 0;
            for (int q = 0; q < k; ++q) if (kroot[q] == r) { seen = 1; break; }
            if (!seen) kroot[k++] = r;
        }
        for (int q = 1; q < k; ++q) { b->p[next] = b->p[v]; kidx[q] = next; ++next; }
        for (int e = start[v]; e < start[v + 1]; ++e) {
            const int ti = vtet[e];
            const int r = uf_find(uf, ti);
            if (r == kroot[0]) continue;
            int di = -1;
            for (int q = 1; q < k; ++q) if (kroot[q] == r) { di = kidx[q]; break; }
            if (di >= 0) b->t[ti].v[vcor[e]] = di;
        }
    }
    b->n = next;
    free(is_crack); free(deg); free(start); free(fill); free(vtet); free(vcor); free(uf); free(kroot); free(kidx);
}

void tet_body_step(TetBody *b, float dt, V3 gravity, float damping, int iters)
{
    if (!b || !b->p || dt <= 0.0f || iters <= 0) return;
    const float dt2 = dt * dt;
    if (b->fracture_on && b->broken) {
        for (int ti = 0; ti < b->nt; ++ti) {
            if (b->broken[ti]) continue;
            const Tet *t = &b->t[ti];
            const TetPoint *p0 = &b->p[t->v[0]], *p1 = &b->p[t->v[1]];
            const TetPoint *p2 = &b->p[t->v[2]], *p3 = &b->p[t->v[3]];
            const V3 e1 = vsub(p1->x, p0->x), e2 = vsub(p2->x, p0->x), e3 = vsub(p3->x, p0->x);
            V3 fc[3];
            for (int c = 0; c < 3; ++c)
                fc[c] = vadd(vadd(vmul(e1, t->dminv[c]), vmul(e2, t->dminv[TET_DIM + c])), vmul(e3, t->dminv[2 * TET_DIM + c]));
            float F[9];
            for (int r = 0; r < 3; ++r)
                for (int c = 0; c < 3; ++c) F[r*3+c] = tet_comp(fc[c], r);
            if (tet_max_principal_strain(F) > b->fracture_strain) b->broken[ti] = 1;
        }
        if (tet_body_broken_count(b) != b->remesh_key) {
            tet_fracture_remesh(b);
            b->remesh_key = tet_body_broken_count(b);
        }
    }
    for (int i = 0; i < b->n; ++i) {
        TetPoint *pt = &b->p[i];
        if (pt->inv_mass <= 0.0f) { pt->prev = pt->x; continue; }
        const V3 vel = vmul(vsub(pt->x, pt->prev), damping);
        const V3 nx = vadd(vadd(pt->x, vel), vmul(gravity, dt2));
        pt->prev = pt->x;
        pt->x = nx;
    }
    for (int i = 0; i < b->nt; ++i) { b->lam_h[i] = 0.0f; b->lam_d[i] = 0.0f; }
    const float ah_base = b->lambda > 0.0f ? 1.0f / dt2 : 0.0f;
    const float ad_base = b->mu > 0.0f ? 1.0f / dt2 : 0.0f;
    for (int it = 0; it < iters; ++it) {
        for (int ti = 0; ti < b->nt; ++ti) {
            Tet *t = &b->t[ti];
            if (b->broken && b->broken[ti]) continue;   /* fractured: no constraint */
            TetPoint *p0 = &b->p[t->v[0]], *p1 = &b->p[t->v[1]];
            TetPoint *p2 = &b->p[t->v[2]], *p3 = &b->p[t->v[3]];
            const V3 e1 = vsub(p1->x, p0->x), e2 = vsub(p2->x, p0->x), e3 = vsub(p3->x, p0->x);
            /* F columns: f_c = sum_k DmInv[k][c] * e_k */
            V3 fc[3];
            for (int c = 0; c < 3; ++c)
                fc[c] = vadd(vadd(vmul(e1, t->dminv[c]), vmul(e2, t->dminv[TET_DIM + c])), vmul(e3, t->dminv[2 * TET_DIM + c]));
            const float detF = vdot(fc[0], vcross(fc[1], fc[2]));
            if (b->lambda > 0.0f || b->mu >= 0.0f) {
                /* d(det F)/dDs = cof(Ds) / det(Dm) = cof(Ds) * det(DmInv) */
                const V3 cof[3] = { vcross(e2, e3), vcross(e3, e1), vcross(e1, e2) };
                const float sc = m3_det(t->dminv);
                V3 gc[3];
                for (int c = 0; c < 3; ++c) gc[c] = vmul(cof[c], sc);
                const float at = b->lambda > 0.0f ? ah_base / (b->lambda * t->rest_vol) : 0.0f;
                xpbd_project(gc, p0, p1, p2, p3, detF - b->gamma, at, &b->lam_h[ti]);
            }
            if (b->mu > 0.0f) {
                const float fro2 = vdot(fc[0], fc[0]) + vdot(fc[1], fc[1]) + vdot(fc[2], fc[2]);
                if (fro2 > 0.0f) {
                    const float inv = 1.0f / sqrtf(fro2);
                    const V3 fd[3] = { vmul(fc[0], inv), vmul(fc[1], inv), vmul(fc[2], inv) };
                    V3 gd[3];
                    grad_cols(fd, t->dminv, gd);
                    const float at = ad_base / (b->mu * t->rest_vol);
                    xpbd_project(gd, p0, p1, p2, p3, sqrtf(fro2), at, &b->lam_d[ti]);
                }
            }
        }
        if (b->ground_on) {
            for (int i = 0; i < b->n; ++i)
                if (b->p[i].inv_mass > 0.0f && b->p[i].x.y < b->ground_y)
                    b->p[i].x.y = b->ground_y;
        }
    }
}

/* ---- boundary-face mesh emission ---- */
typedef struct { int s[3]; int f[3]; int tet; } TetFace;

static int tet_face_cmp(const void *a, const void *b_)
{
    const TetFace *x = (const TetFace *)a, *y = (const TetFace *)b_;
    for (int i = 0; i < 3; ++i) {
        if (x->s[i] != y->s[i]) return x->s[i] < y->s[i] ? -1 : 1;
    }
    return 0;
}

int tet_to_mesh(const TetBody *b, Mesh *m, uint8_t r, uint8_t g, uint8_t bl)
{
    if (!b || !m || b->nt <= 0) return -1;
    TetFace *faces = (TetFace *)malloc((size_t)b->nt * TET_VERTS * sizeof(TetFace));
    if (!faces) return -1;
    int nf = 0;
    for (int ti = 0; ti < b->nt; ++ti) {
        const Tet *t = &b->t[ti];
        for (int opp = 0; opp < TET_VERTS; ++opp) {
            TetFace *f = &faces[nf++];
            int q = 0;
            for (int c = 0; c < TET_VERTS; ++c) {
                if (c == opp) continue;
                f->f[q] = t->v[c];
                f->s[q] = t->v[c];
                ++q;
            }
            /* sort the triple for identity */
            for (int a = 0; a < 3; ++a)
                for (int c = a + 1; c < 3; ++c)
                    if (f->s[c] < f->s[a]) { const int tmp = f->s[a]; f->s[a] = f->s[c]; f->s[c] = tmp; }
            f->tet = ti;
        }
    }
    qsort(faces, (size_t)nf, sizeof(TetFace), tet_face_cmp);
    int made = 0;
    for (int i = 0; i < nf; ) {
        int j = i + 1;
        while (j < nf && tet_face_cmp(&faces[i], &faces[j]) == 0) ++j;
        if (j == i + 1 && !(b->broken && b->broken[faces[i].tet])) {
            const TetFace *f = &faces[i];
            const Tet *t = &b->t[f->tet];
            V3 A = b->p[f->f[0]].x, B = b->p[f->f[1]].x, C = b->p[f->f[2]].x;
            V3 cen = v3(0, 0, 0);
            for (int q = 0; q < TET_VERTS; ++q) cen = vadd(cen, b->p[t->v[q]].x);
            cen = vmul(cen, 0.25f);
            const V3 fc = vmul(vadd(vadd(A, B), C), 1.0f / 3.0f);
            if (vdot(vcross(vsub(B, A), vsub(C, A)), vsub(fc, cen)) < 0.0f) { const V3 tmp = B; B = C; C = tmp; }
            Quad qq = quad_make(A, B, C, C, v3(0, 1, 0), r, g, bl);
            mesh_push(m, qq);
            ++made;
        }
        i = j;
    }
    free(faces);
    mesh_normals(m);
    return made;
}
