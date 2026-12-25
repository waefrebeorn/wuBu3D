/* wu_skin_heat — heat-diffusion skin weights (Pinocchio 2007), split out of wu_skin.c by the
   size gate: the equilibrium solver is one coherent algorithm, not a skinning utility. */

#include "wu_skin.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define HD_CH 3
#define SKIN_CORNERS 4
#define HD_EPS_LEN 1e-9f

static float hd_seg_distance(V3 p, V3 a, V3 b, V3 *nearest)
{
    V3 ab = vsub(b, a);
    float len2 = vdot(ab, ab);
    float t = len2 > 1e-12f ? vdot(vsub(p, a), ab) / len2 : 0.0f;
    t = clampf(t, 0.0f, 1.0f);
    V3 q = vadd(a, vmul(ab, t));
    if (nearest) *nearest = q;
    return vlen(vsub(p, q));
}

/* ------------------------------------------------ heat-diffusion weights (Pinocchio 2007).
   The equilibrium over the surface for bone i is  -L w + H w = H p  with H_jj = c/d(j)^2 the
   bone-proximity conduction (d(j) = distance to the nearest bone segment) and p the bone's own
   heat. Solved per bone by conjugate gradients on the SPD matrix (L + H); the factor-once
   back-substitute-per-bone of TAUCS collapses to one CG run per bone here because the cast is
   bound once, not per frame. */
static void hd_matvec(const float *x, float *y, int n, const int *off, const int *adj,
                      const float *Hd)
{
    for (int i = 0; i < n; ++i) {
        float lap = (float)(off[i + 1] - off[i]) * x[i];
        for (int j = off[i]; j < off[i + 1]; ++j) lap -= x[adj[j]];
        y[i] = Hd[i] * x[i] + lap;
    }
}

/* Möller–Trumbore segment q->r vs triangle abc; 1 hit with t in (0,1) strictly interior. */
static int hd_seg_tri(V3 q, V3 r, V3 A, V3 B, V3 C)
{
    V3 e1 = vsub(B, A), e2 = vsub(C, A);
    V3 d = vsub(r, q);
    V3 pv = vcross(d, e2);
    float det = vdot(e1, pv);
    if (fabsf(det) < 1e-14f) return 0;
    float inv = 1.0f / det;
    V3 tv = vsub(q, A);
    float u = vdot(tv, pv) * inv;
    if (u < -1e-6f || u > 1.0f + 1e-6f) return 0;
    V3 qv = vcross(tv, e1);
    float v = vdot(d, qv) * inv;
    if (v < -1e-6f || u + v > 1.0f + 1e-6f) return 0;
    float t = vdot(e2, qv) * inv;
    if (t <= 1e-6f || t >= 1.0f - 1e-6f) return 0;
    return 1;
}

/* Surface crossings along the segment q->r: even (0) = the segment stays inside the volume,
   odd = it leaves the character, so the bone is not visible from the vertex (Pinocchio).
   qlo/qhi are per-quad AABB bounds precomputed once per bind so far quads reject in six compares
   instead of two triangle tests. */
static int hd_crossings(V3 q, V3 r, const Mesh *m, const float *qlo, const float *qhi)
{
    int hits = 0;
    float slo[3] = {fminf(q.x, r.x), fminf(q.y, r.y), fminf(q.z, r.z)};
    float shi[3] = {fmaxf(q.x, r.x), fmaxf(q.y, r.y), fmaxf(q.z, r.z)};
    for (int i = 0; i < m->n; ++i) {
        const float *lo = qlo + (size_t)i * 3, *hi = qhi + (size_t)i * 3;
        if (lo[0] > shi[0] || hi[0] < slo[0] || lo[1] > shi[1] || hi[1] < slo[1] ||
            lo[2] > shi[2] || hi[2] < slo[2]) continue;
        Quad *qd = mesh_at(m, i);
        hits += hd_seg_tri(q, r, qd->v[0], qd->v[1], qd->v[2]);
        hits += hd_seg_tri(q, r, qd->v[0], qd->v[2], qd->v[3]);
    }
    return hits;
}

int skin_weights_heatdiff(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                          const int *off, const int *adj, const Mesh *m, float c, float *W)
{
    if (!a || !b || !pos || !W || bones < 1 || n < 1 || !off || !adj) return -1;
    int vis = (m != NULL) ? 1 : 0;
    if (getenv("WU_HEAT_DBG")) for (int k = 0; k < bones && k < 20; ++k)
        fprintf(stderr, "bone %d seg (%.2f %.2f %.2f)->(%.2f %.2f %.2f)\n", k,
                (double)a[k].x,(double)a[k].y,(double)a[k].z,(double)b[k].x,(double)b[k].y,(double)b[k].z);
    const float ch = c > 0.0f ? c : 1.0f;
    float *cbon = (float *)malloc((size_t)bones * sizeof(float));
    {
        float mean_r = 0.0f; int nr = 0;
        for (int k = 0; k < bones; ++k) {
            float r = 1e30f;
            for (int i = 0; i < n; ++i) {
                V3 q = v3(pos[(size_t)i * HD_CH], pos[(size_t)i * HD_CH + 1], pos[(size_t)i * HD_CH + 2]);
                float d = vlen(vsub(q, b[k]));
                if (d < r) r = d;
            }
            cbon[k] = r > 1e-6f ? r : 1e-6f;
            mean_r += cbon[k]; nr++;
        }
        mean_r = nr ? mean_r / (float)nr : 1.0f;
        for (int k = 0; k < bones; ++k) {
            float s = mean_r / cbon[k];
            if (s < 0.25f) s = 0.25f;
            if (s > 4.0f) s = 4.0f;
            cbon[k] = ch * s;      /* transition width ~ joint-to-surface distance: thinner limb, sharper heat */
        }
    }
    float *qlo = NULL, *qhi = NULL;
    if (vis) {
        qlo = (float *)malloc((size_t)m->n * 3 * sizeof(float));
        qhi = (float *)malloc((size_t)m->n * 3 * sizeof(float));
        if (!qlo || !qhi) { free(qlo); free(qhi); qlo = NULL; qhi = NULL; vis = 0; }
        else for (int i = 0; i < m->n; ++i) {
            Quad *qd = mesh_at(m, i);
            float lx = qd->v[0].x, hx = qd->v[0].x, ly = qd->v[0].y, hy = qd->v[0].y, lz = qd->v[0].z, hz = qd->v[0].z;
            for (int c = 1; c < 4; ++c) {
                if (qd->v[c].x < lx) lx = qd->v[c].x;
                if (qd->v[c].x > hx) hx = qd->v[c].x;
                if (qd->v[c].y < ly) ly = qd->v[c].y;
                if (qd->v[c].y > hy) hy = qd->v[c].y;
                if (qd->v[c].z < lz) lz = qd->v[c].z;
                if (qd->v[c].z > hz) hz = qd->v[c].z;
            }
            qlo[i*3]=lx; qlo[i*3+1]=ly; qlo[i*3+2]=lz; qhi[i*3]=hx; qhi[i*3+1]=hy; qhi[i*3+2]=hz;
        }
    }
    float *Hd = (float *)malloc((size_t)n * sizeof(float));
    int *nb = (int *)malloc((size_t)n * sizeof(int));
    unsigned char *tie = (unsigned char *)calloc((size_t)n * bones, 1);
    int *kt = (int *)malloc((size_t)n * sizeof(int));
    if (!Hd || !nb || !tie || !kt) { free(cbon); free(qlo); free(qhi); free(Hd); free(nb); free(tie); free(kt); return -2; }
    for (int i = 0; i < n; ++i) {
        V3 p = v3(pos[(size_t)i * HD_CH], pos[(size_t)i * HD_CH + 1], pos[(size_t)i * HD_CH + 2]);
        float best = 1e30f; int bk = -1;
        for (int k = 0; k < bones; ++k) {
            V3 near; float d = hd_seg_distance(p, a[k], b[k], &near);
            if (d <= 0.0f) continue;              /* degenerate: zero-length segment, nothing to measure */
            if (vis && (hd_crossings(p, near, m, qlo, qhi) & 1)) continue;   /* segment leaves the volume: not visible */
            if (d < best) { best = d; bk = k; }
        }
        nb[i] = bk;
        if (bk < 0) { Hd[i] = 0.0f; continue; }   /* no visible bone: no heat, row falls back to root */
        int ktie = 0;
        for (int k = 0; k < bones; ++k) {
            V3 near; float d = hd_seg_distance(p, a[k], b[k], &near);
            if (d <= 0.0f) continue;
            if (vis && (hd_crossings(p, near, m, qlo, qhi) & 1)) continue;
            if (fabsf(d - best) <= 1e-3f * best) { tie[(size_t)i * bones + k] = 1; ktie++; }
        }
        kt[i] = ktie;
        float dd = best * best;
        float h = (float)ktie * cbon[bk] / (dd > 1e-12f ? dd : 1e-12f);
        Hd[i] = h < 1e6f ? h : 1e6f;
    }
    float *x = (float *)calloc((size_t)n, sizeof(float));
    float *r = (float *)malloc((size_t)n * sizeof(float));
    float *q = (float *)malloc((size_t)n * sizeof(float));
    float *pv = (float *)calloc((size_t)n, sizeof(float));
    if (!x || !r || !q || !pv) { free(cbon); free(qlo); free(qhi); free(Hd); free(nb); free(tie); free(kt); free(x); free(r); free(q); free(pv); return -2; }
    for (int k = 0; k < bones; ++k) {
        for (int i = 0; i < n; ++i) { x[i] = 0.0f; pv[i] = 0.0f; r[i] = (tie[(size_t)i * bones + k] && kt[i] > 0) ? Hd[i] / (float)kt[i] : 0.0f; }
        float rr = 0.0f;
        for (int i = 0; i < n; ++i) rr += r[i] * r[i];
        if (rr <= 1e-14f) continue;              /* no vertex claims this bone */
        float rr_init = rr;
        float prev = -1.0f;
        for (int it = 0; it < 2000; ++it) {
            if (prev < 0.0f) { for (int i = 0; i < n; ++i) pv[i] = r[i]; }
            else {
                float beta = rr / prev;
                for (int i = 0; i < n; ++i) pv[i] = r[i] + beta * pv[i];
            }
            hd_matvec(pv, q, n, off, adj, Hd);
            float pq = 0.0f;
            for (int i = 0; i < n; ++i) pq += pv[i] * q[i];
            if (pq <= 1e-16f) break;
            float alpha = rr / pq;
            float rrnew = 0.0f;
            for (int i = 0; i < n; ++i) {
                x[i] += alpha * pv[i];
                r[i] -= alpha * q[i];
                rrnew += r[i] * r[i];
            }
            prev = rr;
            rr = rrnew;
            if (rrnew <= 1e-10f * rr_init) break;
        }
        for (int i = 0; i < n; ++i) W[(size_t)i * bones + k] = x[i];
    }
    free(x); free(r); free(q); free(pv);
    /* a bone nobody claimed is a failure, not a style: outside the volume its segments all cross the
       surface odd times, H=0 everywhere and the limb rides the root frozen (Blender's bone-heat
       'failed to find solution'). Warn instead of silently binding it to nothing. Limbs posed as
       separate meshes with centerline torso joints (the cast arms) false-positive here by design —
       read the indices against the rig before chasing them. */
    {
        int dead = 0; int deadidx[16]; int ndead = 0;
        for (int k2 = 0; k2 < bones; ++k2) {
            int claimed = 0;
            for (int i = 0; i < n; ++i) if (tie[(size_t)i * bones + k2]) { claimed = 1; break; }
            if (!claimed) { dead++; if (ndead < 16) deadidx[ndead++] = k2; }
        }
        if (dead) {
            fprintf(stderr, "wu_skin_heat dead-bones warning: %d of %d bones claimed no vertex, indices", dead, bones);
            for (int q = 0; q < ndead; ++q) fprintf(stderr, " %d", deadidx[q]);
            fprintf(stderr, "\n");
            if (getenv("WU_HEAT_DBG")) for (int q = 0; q < ndead; ++q) { int k2 = deadidx[q];
                fprintf(stderr, "dead %d seg (%.2f %.2f %.2f)->(%.2f %.2f %.2f)\n", k2,
                        (double)a[k2].x,(double)a[k2].y,(double)a[k2].z,(double)b[k2].x,(double)b[k2].y,(double)b[k2].z); }
        }
    }
    /* rows renormalised; an all-zero row rides bone 0 like every other bind here */
    for (int i = 0; i < n; ++i) {
        float *w = W + (size_t)i * bones;
        float s = 0.0f;
        for (int k = 0; k < bones; ++k) s += w[k];
        if (s > 1e-6f) { float inv = 1.0f / s; for (int k = 0; k < bones; ++k) w[k] *= inv; }
        else { for (int k = 0; k < bones; ++k) w[k] = 0.0f; w[0] = 1.0f; }
    }
    free(cbon); free(qlo); free(qhi); free(Hd); free(nb); free(tie); free(kt);
    return 0;
}

/* ---------------------------------------------------------------- weight field cleanup */

static int skin_int_cmp(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static int skin_cell_hash(int x, int y, int z, int hsize)
{
    uint64_t h = ((uint64_t)(uint32_t)x * 73856093ull) ^ ((uint64_t)(uint32_t)y * 19349663ull) ^
                 ((uint64_t)(uint32_t)z * 83492791ull);
    h ^= h >> 33;
    return (int)(h & (uint64_t)(hsize - 1));
}

/* Appends the neighbours of corner i: the other three corners of its quad, plus every corner whose
   position is within 1e-5 (squared 1e-10) of it. The old loop compared i against all n corners twice
   (degree, then fill), which is O(n^2): a 40x30 sphere is 4,800 corners and 23M distance tests per
   pass. The hash grid finds the same coincident set in O(n); the list is sorted and de-duplicated so
   the adjacency the diffusion sees is byte-for-byte the same as the scan produced. */
static int skin_gather_neighbors(const V3 *pos, int i, const int *head, const int *next, int hsize,
                                 float cell, int **tmp, int *tcap, int *tlen)
{
    int len = 0;
    int quad = i / SKIN_CORNERS;
    for (int k = 0; k < SKIN_CORNERS; ++k) {
        int j = quad * SKIN_CORNERS + k;
        if (j == i) continue;
        if (len == *tcap) {
            int ncap = *tcap ? *tcap * 2 : 16;
            int *nt = (int *)realloc(*tmp, (size_t)ncap * sizeof(int));
            if (!nt) return -2;
            *tmp = nt; *tcap = ncap;
        }
        (*tmp)[len++] = j;
    }
    const int cx = (int)floorf(pos[i].x / cell), cy = (int)floorf(pos[i].y / cell), cz = (int)floorf(pos[i].z / cell);
    for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy) for (int dz = -1; dz <= 1; ++dz) {
        int h = skin_cell_hash(cx + dx, cy + dy, cz + dz, hsize);
        for (int j = head[h]; j >= 0; j = next[j]) {
            if (j == i) continue;
            V3 d = vsub(pos[i], pos[j]);
            if (vdot(d, d) >= 1e-10f) continue;
            if (len == *tcap) {
                int ncap = *tcap ? *tcap * 2 : 16;
                int *nt = (int *)realloc(*tmp, (size_t)ncap * sizeof(int));
                if (!nt) return -2;
                *tmp = nt; *tcap = ncap;
            }
            (*tmp)[len++] = j;
        }
    }
    /* Sorted + deduped: the caller needs ascending corner order (the old j-loop's order) so the
       float sums in the diffusion keep their exact operand order, and a coincident corner that is
       also in the same quad appears once. */
    qsort(*tmp, (size_t)len, sizeof(int), skin_int_cmp);
    int u = 0;
    for (int k = 0; k < len; ++k) if (u == 0 || (*tmp)[k] != (*tmp)[u - 1]) (*tmp)[u++] = (*tmp)[k];
    *tlen = u;
    return 0;
}

int skin_adjacency_quads(const Mesh *m, int **off, int **adj)
{
    if (!m || !off || !adj || m->n < 1) return -1;
    int n = m->n * 4;
    int *deg = (int *)calloc((size_t)n, sizeof(int));
    if (!deg) return -2;
    V3 *pos = (V3 *)malloc((size_t)n * sizeof(V3));
    int hsize = 1;
    while (hsize < n * 2) hsize <<= 1;
    int *head = (int *)malloc((size_t)hsize * sizeof(int));
    int *next = (int *)malloc((size_t)n * sizeof(int));
    if (!pos || !head || !next) { free(pos); free(head); free(next); free(deg); return -2; }
    for (int i = 0; i < n; ++i) pos[i] = (*mesh_at(m, i / SKIN_CORNERS)).v[i % SKIN_CORNERS];
    for (int b = 0; b < hsize; ++b) head[b] = -1;
    const float cell = 1e-4f;   /* 10x the 1e-5 coincidence radius, so 27 cells cannot miss a pair */
    for (int i = 0; i < n; ++i) {
        int h = skin_cell_hash((int)floorf(pos[i].x / cell), (int)floorf(pos[i].y / cell),
                               (int)floorf(pos[i].z / cell), hsize);
        next[i] = head[h]; head[h] = i;
    }
    int *tmp = NULL, tcap = 0, tlen = 0;
    for (int i = 0; i < n; ++i) {
        if (skin_gather_neighbors(pos, i, head, next, hsize, cell, &tmp, &tcap, &tlen) != 0) {
            free(tmp); free(pos); free(head); free(next); free(deg); return -2;
        }
        deg[i] = tlen;
    }
    int *o = (int *)malloc((size_t)(n + 1) * sizeof(int));
    if (!o) { free(tmp); free(pos); free(head); free(next); free(deg); return -2; }
    o[0] = 0;
    for (int i = 0; i < n; ++i) o[i + 1] = o[i] + deg[i];
    int *a = (int *)malloc((size_t)(o[n] ? o[n] : 1) * sizeof(int));
    if (!a) { free(tmp); free(pos); free(head); free(next); free(deg); free(o); return -2; }
    for (int i = 0; i < n; ++i) {
        if (skin_gather_neighbors(pos, i, head, next, hsize, cell, &tmp, &tcap, &tlen) != 0) {
            free(tmp); free(pos); free(head); free(next); free(deg); free(o); free(a); return -2;
        }
        for (int k = 0; k < tlen; ++k) a[o[i] + k] = tmp[k];
    }
    free(tmp); free(pos); free(head); free(next); free(deg);
    *off = o;
    *adj = a;
    return 0;
}
