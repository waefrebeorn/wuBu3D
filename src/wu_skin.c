/* wu_skin implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_skin.h"
#define SKIN_CORNERS 4   /* corners per quad (index -> quad/corner split) */

/* Blend-factor chains (values unchanged): arm and leg triples repeat left/right. */
#define SKIN_BF_ARM_UP  0.650f
#define SKIN_BF_ARM_MID 0.500f
#define SKIN_BF_ARM_END 0.355f
#define SKIN_BF_LEG_UP  0.325f
#define SKIN_BF_LEG_MID 0.145f
#define SKIN_BF_LEG_END 0.030f
#define SKIN_CH       3 /* XYZ stride: position reads and skin writes */
#define SKIN_EPS_LEN  1e-9f /* degenerate-length guard */
#define SKIN_EPS_WSUM 1e-8f /* weight-sum guard */
#define SKIN_EPS_W    1e-7f /* negligible-weight skip */

float skin_seg_distance(V3 p, V3 a, V3 b, V3 *nearest)
{
    V3 ab = vsub(b, a);
    float len2 = vdot(ab, ab);
    float t = len2 > 1e-12f ? vdot(vsub(p, a), ab) / len2 : 0.0f;
    t = clampf(t, 0.0f, 1.0f);
    V3 q = vadd(a, vmul(ab, t));
    if (nearest) *nearest = q;
    return vlen(vsub(p, q));
}

void skin_bone_matrix(V3 ra, V3 rb, V3 pa, V3 pb, float m[16])
{
    V3 u = vsub(rb, ra), v = vsub(pb, pa);
    float lu = vlen(u), lv = vlen(v);
    if (lu < SKIN_EPS_LEN || lv < SKIN_EPS_LEN) {
        for (int i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        return;
    }
    u = vmul(u, 1.0f / lu);
    v = vmul(v, 1.0f / lv);
    float c = vdot(u, v);
    V3 axis = vcross(u, v);
    float s = vlen(axis);
    float R[9];
    if (s < SKIN_EPS_LEN) {
        float sign = c > 0.0f ? 1.0f : -1.0f;      /* parallel or exactly reversed */
        R[0] = sign; R[1] = 0; R[2] = 0;
        R[3] = 0; R[4] = sign; R[5] = 0;
        R[6] = 0; R[7] = 0; R[8] = sign;
    } else {
        axis = vmul(axis, 1.0f / s);
        float th = atan2f(s, c), ct = cosf(th), st = sinf(th), vt = 1.0f - ct;
        float x = axis.x, y = axis.y, z = axis.z;
        R[0] = ct + x * x * vt;     R[1] = x * y * vt - z * st; R[2] = x * z * vt + y * st;
        R[3] = y * x * vt + z * st; R[4] = ct + y * y * vt;     R[5] = y * z * vt - x * st;
        R[6] = z * x * vt - y * st; R[7] = z * y * vt + x * st; R[8] = ct + z * z * vt;
    }
    for (int i = 0; i < 16; ++i) m[i] = 0.0f;
    m[15] = 1.0f;
    m[0] = R[0]; m[1] = R[1]; m[2] = R[2];
    m[4] = R[3]; m[5] = R[4]; m[6] = R[5];
    m[8] = R[6]; m[9] = R[7]; m[10] = R[8];
    /* translation that puts the rest midpoint's rotation at the posed position */
    m[3] = pa.x - (R[0] * ra.x + R[1] * ra.y + R[2] * ra.z);
    m[7] = pa.y - (R[3] * ra.x + R[4] * ra.y + R[5] * ra.z);
    m[11] = pa.z - (R[6] * ra.x + R[7] * ra.y + R[8] * ra.z);
}

void skin_normalize(float *W, int n, int bones)
{
    if (!W || n < 1 || bones < 1) return;
    for (int i = 0; i < n; ++i) {
        float *w = W + (size_t)i * bones, sum = 0.0f;
        for (int k = 0; k < bones; ++k) sum += w[k] > 0.0f ? w[k] : 0.0f;
        if (sum > SKIN_EPS_WSUM)
            for (int k = 0; k < bones; ++k) w[k] = (w[k] > 0.0f ? w[k] : 0.0f) / sum;
        else
            w[0] = 1.0f;                        /* an unweighted vertex rides the root */
    }
}

int skin_repair_weights(float *W, int n, int bones)
{
    if (!W || n < 1 || bones < 1) return 0;
    int repaired = 0;
    for (int i = 0; i < n; ++i) {
        float *w = W + (size_t)i * bones, sum = 0.0f;
        int dirty = 0;
        for (int k = 0; k < bones; ++k) {
            if (!(w[k] > 0.0f) || w[k] != w[k]) { if (w[k] != 0.0f) dirty = 1; w[k] = 0.0f; }
            else if (w[k] < 0.01f) { w[k] = 0.0f; dirty = 1; }
            sum += w[k];
        }
        if (sum <= SKIN_EPS_WSUM) { w[0] = 1.0f; repaired++; continue; }
        if (dirty) repaired++;
        for (int k = 0; k < bones; ++k) w[k] /= sum;
    }
    return repaired;
}

int skin_repair_classified(float *W, int n, int bones,
                           const V3 *a, const V3 *b, const float *pos,
                           SkinRepairReport *report)
{
    if (!W || n < 1 || bones < 1) return -1;
    SkinRepairReport r = {0, 0, 0};
    for (int i = 0; i < n; ++i) {
        float *w = W + (size_t)i * bones, sum = 0.0f;
        int invalid = 0;
        for (int k = 0; k < bones; ++k) {
            if (!(w[k] >= 0.0f) || w[k] == INFINITY) invalid = 1; /* NaN, negative, inf */
            else sum += w[k];
        }
        if (!invalid && sum > SKIN_EPS_WSUM) {
            for (int k = 0; k < bones; ++k) w[k] /= sum;
            r.clean++;
        } else if (!invalid) {          /* zero-valid: legitimate unskinned, hold bind */
            for (int k = 0; k < bones; ++k) w[k] = 0.0f;
            w[0] = 1.0f;
            r.bind_fallback++;
        } else if (a && b && pos) {     /* invalid entry: partial corruption, by distance */
            V3 p = v3(pos[i * SKIN_CH], pos[i * SKIN_CH + 1], pos[i * SKIN_CH + 2]);
            float tot = 0.0f;
            for (int k = 0; k < bones; ++k) {
                float d = skin_seg_distance(p, a[k], b[k], NULL);
                w[k] = 1.0f / (d * d + 1e-6f);
                tot += w[k];
            }
            for (int k = 0; k < bones; ++k) w[k] /= tot;
            r.by_distance++;
        } else {                        /* invalid but no geometry to repair from: bind */
            for (int k = 0; k < bones; ++k) w[k] = 0.0f;
            w[0] = 1.0f;
            r.bind_fallback++;
        }
    }
    if (report) *report = r;
    return r.bind_fallback + r.by_distance;
}

void skin_lbs(const float *pos, const float *W, int n, int bones, const float *mats, float *out)
{
    if (!pos || !W || !mats || !out) return;
    for (int i = 0; i < n; ++i) {
        const float *p = pos + (size_t)i * SKIN_CH;
        const float *w = W + (size_t)i * bones;
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        for (int k = 0; k < bones; ++k) {
            float wk = w[k];
            if (wk <= SKIN_EPS_W) continue;
            const float *m = mats + (size_t)k * 16;
            ax += wk * (m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3]);
            ay += wk * (m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7]);
            az += wk * (m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]);
        }
        out[i * SKIN_CH] = ax;
        out[i * SKIN_CH + 1] = ay;
        out[i * SKIN_CH + 2] = az;
    }
}

/* ---------------------------------------------------------------- dual quaternions */

typedef struct { float r[4], d[4]; } DQ;      /* r = rotation, d = dual part */

static void q_mul(const float *a, const float *b, float *o)
{
    o[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    o[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    o[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    o[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
}

/* rotation matrix (row-major 4x4) -> unit quaternion, via the largest diagonal term */
static int mat_to_quat(const float *m, float q[4])
{
    const float qf = 0.25f; /* standard largest-diagonal factor, one per branch */
    float tr = m[0] + m[5] + m[10];
    if (tr > 0.0f) {
        float s = sqrtf(tr + 1.0f) * 2.0f;
        q[3] = qf * s;
        q[0] = (m[6] - m[9]) / s;
        q[1] = (m[8] - m[2]) / s;
        q[2] = (m[1] - m[4]) / s;
    } else if (m[0] > m[5] && m[0] > m[10]) {
        float s = sqrtf(1.0f + m[0] - m[5] - m[10]) * 2.0f;
        q[3] = (m[6] - m[9]) / s;
        q[0] = qf * s;
        q[1] = (m[1] + m[4]) / s;
        q[2] = (m[2] + m[8]) / s;
    } else if (m[5] > m[10]) {
        float s = sqrtf(1.0f + m[5] - m[0] - m[10]) * 2.0f;
        q[3] = (m[8] - m[2]) / s;
        q[0] = (m[1] + m[4]) / s;
        q[1] = qf * s;
        q[2] = (m[6] + m[9]) / s;
    } else {
        float s = sqrtf(1.0f + m[10] - m[0] - m[5]) * 2.0f;
        q[3] = (m[1] - m[4]) / s;
        q[0] = (m[2] + m[8]) / s;
        q[1] = (m[6] + m[9]) / s;
        q[2] = qf * s;
    }
    float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n < SKIN_EPS_LEN) return 0;
    for (int i = 0; i < 4; ++i) q[i] /= n;
    return 1;
}

static void mat_to_dq(const float *m, DQ *dq)
{
    if (!mat_to_quat(m, dq->r)) {
        dq->r[0] = dq->r[1] = dq->r[2] = 0.0f;
        dq->r[3] = 1.0f;
    }
    float t[4] = {m[3], m[7], m[11], 0.0f};
    q_mul(t, dq->r, dq->d);
    for (int i = 0; i < 4; ++i) dq->d[i] *= 0.5f;
}

/* rigidly transform a point by a dual quaternion: p' = p + 2*(d x r^-1_xyz ... ) — the standard form */
static void dq_apply(const DQ *dq, const float *p, float *out)
{
    float q[4] = {dq->r[0], dq->r[1], dq->r[2], dq->r[3]};
    /* rotate */
    float pv[4] = {p[0], p[1], p[2], 0.0f};
    float qc[4] = {-q[0], -q[1], -q[2], q[3]};
    float tmp[4], rot[4];
    q_mul(q, pv, tmp);
    q_mul(tmp, qc, rot);
    /* translate: 2 * (d * conj(r)) */
    float tr[4];
    q_mul(dq->d, qc, tr);
    out[0] = rot[0] + 2.0f * tr[0];
    out[1] = rot[1] + 2.0f * tr[1];
    out[2] = rot[2] + 2.0f * tr[2];
}

void skin_dqs(const float *pos, const float *W, int n, int bones, const float *mats, float *out)
{
    if (!pos || !W || !mats || !out) return;
    /* thread-local grow-only scratch: DQS ran on every call (was malloc/free
       per skin eval); contents are rebuilt from mats at entry */
    static _Thread_local DQ *g_dqs = NULL;
    static _Thread_local int g_dqs_cap = 0;
    if (bones > g_dqs_cap) {
        DQ *np = (DQ *)realloc(g_dqs, (size_t)bones * sizeof(DQ));
        if (!np) return;
        g_dqs = np;
        g_dqs_cap = bones;
    }
    DQ *dqs = g_dqs;
    for (int k = 0; k < bones; ++k) mat_to_dq(mats + (size_t)k * 16, &dqs[k]);

    for (int i = 0; i < n; ++i) {
        const float *p = pos + (size_t)i * SKIN_CH;
        const float *w = W + (size_t)i * bones;
        DQ acc;
        float sum = 0.0f;
        int first = -1;
        int have = 0;
        for (int k = 0; k < bones; ++k) {
            if (w[k] <= SKIN_EPS_W) continue;
            if (first < 0) first = k;
            /* antipodal quaternions are the same rotation: flip so the blend does not go the long way */
            float sign = (dqs[k].r[0] * dqs[first].r[0] + dqs[k].r[1] * dqs[first].r[1] +
                          dqs[k].r[2] * dqs[first].r[2] + dqs[k].r[3] * dqs[first].r[3]) < 0.0f
                         ? -1.0f : 1.0f;
            float wk = w[k] * sign;
            if (!have) { for (int c = 0; c < 4; ++c) { acc.r[c] = dqs[k].r[c] * wk; acc.d[c] = dqs[k].d[c] * wk; } have = 1; }
            else for (int c = 0; c < 4; ++c) { acc.r[c] += dqs[k].r[c] * wk; acc.d[c] += dqs[k].d[c] * wk; }
            sum += sign * w[k];
        }
        if (!have) { out[i * SKIN_CH] = p[0]; out[i * SKIN_CH + 1] = p[1]; out[i * SKIN_CH + 2] = p[2]; continue; }
        float len = sqrtf(acc.r[0] * acc.r[0] + acc.r[1] * acc.r[1] + acc.r[2] * acc.r[2] +
                          acc.r[3] * acc.r[3]);
        if (len < SKIN_EPS_LEN) { out[i * SKIN_CH] = p[0]; out[i * SKIN_CH + 1] = p[1]; out[i * SKIN_CH + 2] = p[2]; continue; }
        for (int c = 0; c < 4; ++c) { acc.r[c] /= len; acc.d[c] /= len; }
        (void)sum;
        dq_apply(&acc, p, out + (size_t)i * SKIN_CH);
    }
    /* thread-local scratch reused: no free */
}

/* ---------------------------------------------------------------- weight field cleanup */

int skin_adjacency_quads(const Mesh *m, int **off, int **adj)
{
    if (!m || !off || !adj || m->n < 1) return -1;
    int n = m->n * 4;
    int *deg = (int *)calloc((size_t)n, sizeof(int));
    if (!deg) return -2;
    /* Two corner slots are neighbours when they belong to the same quad, or sit within a hair of each
       other. Coincident-only adjacency welds the seams but leaves each quad an island, so a weight field
       cannot diffuse across a face — which reads as a mesh that smooths nowhere. */
    for (int i = 0; i < n; ++i) {
        V3 pi = (*mesh_at(m, i / SKIN_CORNERS)).v[i % SKIN_CORNERS];
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            int same_quad = (i / SKIN_CORNERS) == (j / SKIN_CORNERS);
            V3 d = vsub(pi, (*mesh_at(m, j / SKIN_CORNERS)).v[j % SKIN_CORNERS]);
            if (same_quad || vdot(d, d) < 1e-10f) deg[i]++;
        }
    }
    int *o = (int *)malloc((size_t)(n + 1) * sizeof(int));
    if (!o) { free(deg); return -2; }
    o[0] = 0;
    for (int i = 0; i < n; ++i) o[i + 1] = o[i] + deg[i];
    int *a = (int *)malloc((size_t)(o[n] ? o[n] : 1) * sizeof(int));
    if (!a) { free(deg); free(o); return -2; }
    int *fill = (int *)calloc((size_t)n, sizeof(int));
    if (!fill) { free(deg); free(o); free(a); return -2; }
    for (int i = 0; i < n; ++i) {
        V3 pi = (*mesh_at(m, i / SKIN_CORNERS)).v[i % SKIN_CORNERS];
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            int same_quad = (i / SKIN_CORNERS) == (j / SKIN_CORNERS);
            V3 d = vsub(pi, (*mesh_at(m, j / SKIN_CORNERS)).v[j % SKIN_CORNERS]);
            if (same_quad || vdot(d, d) < 1e-10f) a[o[i] + fill[i]++] = j;
        }
    }
    free(deg); free(fill);
    *off = o;
    *adj = a;
    return 0;
}

int skin_smooth(float *W, int n, int bones, const int *off, const int *adj, int iters, float lambda)
{
    /* Was forty lines of the same Laplacian loop as skin_weights_diffuse, differing only in that one honoured a pinned
       mask and wrote `lam * acc * inv` where the other wrote `acc *= inv; lam * acc` — the same value in a different
       multiplication order, which is why nobody ever noticed the pair. Merged only after a probe showed the unpinned
       path is bit-for-bit identical (memcmp over the whole weight array), so this is a de-duplication with a proof
       rather than a refactor with a hope. */
    return skin_weights_diffuse(W, n, bones, off, adj, NULL, iters, lambda);
}

int skin_topk(float *W, int n, int bones, int k)
{
    if (!W || n < 1 || bones < 1) return -1;
    if (k < 1) k = 1;
    if (k > bones) k = bones;
    for (int v = 0; v < n; ++v) {
        float *w = W + (size_t)v * bones;
        /* Keep the k largest IN PLACE: a weight's column is its bone, so the
           row must never be permuted. (The old selection sort sorted the row
           descending and silently reassigned every weight to a different
           bone unless the row was already sorted -- its only test was.)
           Selected entries are negated as the mark, then restored; ties go
           to the earlier bone. NaN/negative entries are not keepable. */
        for (int b = 0; b < bones; ++b) if (!(w[b] > 0.0f)) w[b] = 0.0f;
        for (int i = 0; i < k; ++i) {
            int best = -1;
            for (int b = 0; b < bones; ++b)
                if (w[b] > 0.0f && (best < 0 || w[b] > w[best])) best = b;
            if (best < 0) break;
            w[best] = -w[best];
        }
        float sum = 0.0f;
        for (int b = 0; b < bones; ++b) {
            w[b] = w[b] < 0.0f ? -w[b] : 0.0f;
            sum += w[b];
        }
        if (sum > SKIN_EPS_WSUM)
            for (int b = 0; b < bones; ++b) w[b] /= sum;
        else
            w[0] = 1.0f;
    }
    return 0;
}

/* The operator's weight-painting recipe (2026-12-16 research: bone heat with
   a distance fallback, normalise, 4 influences, drop < 0.01) as one call, for
   the bind-fallback models that would otherwise ride the root unskinned.
   Distance is the heat stand-in this module already documents; the passes
   after it are the existing topk/repair, composed, not duplicated. */
int skin_weights_paint(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                       float power, float *W)
{
    if (skin_weights_by_distance(a, b, bones, pos, n, power, W) != 0) return -1;
    skin_topk(W, n, bones, 4);
    skin_repair_weights(W, n, bones);   /* drops < 0.01, renormalises */
    return 0;
}

int skin_weights_diffuse(float *W, int n, int bones, const int *off, const int *adj,
                         const unsigned char *pinned, int iters, float lambda)
{
    if (!W || !off || !adj || n < 1 || bones < 1) return -1;
    float lam = clampf(lambda, 0.0f, 1.0f);
    float *tmp = (float *)malloc((size_t)n * bones * sizeof(float));
    if (!tmp) return -2;
    for (int it = 0; it < iters; ++it) {
        memcpy(tmp, W, (size_t)n * bones * sizeof(float));
        for (int v = 0; v < n; ++v) {
            if (pinned && pinned[v]) continue;              /* a seed never moves */
            int s = off[v], e = off[v + 1];
            if (e <= s) continue;
            float inv = 1.0f / (float)(e - s);
            for (int b = 0; b < bones; ++b) {
                float acc = 0.0f;
                for (int i = s; i < e; ++i) acc += tmp[(size_t)adj[i] * bones + b];
                W[(size_t)v * bones + b] =
                        (1.0f - lam) * tmp[(size_t)v * bones + b] + lam * acc * inv;
            }
            float sum = 0.0f;
            for (int b = 0; b < bones; ++b) sum += W[(size_t)v * bones + b];
            if (sum > SKIN_EPS_WSUM)
                for (int b = 0; b < bones; ++b) W[(size_t)v * bones + b] /= sum;
            else
                W[(size_t)v * bones] = 1.0f;
        }
    }
    free(tmp);
    return 0;
}

/* ---------------------------------------------------------------- R15 auto-rig */

int skin_autorig(const Mesh *m, Skeleton *out)
{
    static const char *names[WU_RIG_JOINTS] = {"LowerTorso", "UpperTorso", "Head",
        "LUpperArm", "LLowerArm", "LHand", "RUpperArm", "RLowerArm", "RHand",
        "LUpperLeg", "LLowerLeg", "LFoot", "RUpperLeg", "RLowerLeg", "RFoot"};
    static const int parents[WU_RIG_JOINTS] = {-1, 0, 1, 1, 3, 4, 1, 6, 7, 0, 9, 10, 0, 12, 13};
    static const float bf[WU_RIG_JOINTS] = {0.495f, 0.655f, 0.870f,
        SKIN_BF_ARM_UP, SKIN_BF_ARM_MID, SKIN_BF_ARM_END, SKIN_BF_ARM_UP, SKIN_BF_ARM_MID, SKIN_BF_ARM_END,
        SKIN_BF_LEG_UP, SKIN_BF_LEG_MID, SKIN_BF_LEG_END, SKIN_BF_LEG_UP, SKIN_BF_LEG_MID, SKIN_BF_LEG_END};
    if (!m || !out || !m->head || m->n < 2) return -1;
    int nv = m->n * 4;

    V3 lo = v3(1e30f, 1e30f, 1e30f), hi = v3(-1e30f, -1e30f, -1e30f);
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) {
            V3 p = (*mesh_at(m, i)).v[k];
            lo = v3(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
            hi = v3(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
        }
    float h = hi.y - lo.y;
    if (h < 1e-4f) return -2;                      /* nothing to proportion from */
    float midx = (lo.x + hi.x) * 0.5f;

    for (int j = 0; j < WU_RIG_JOINTS; ++j) {
        float cy = lo.y + bf[j] * h;
        float bw = h * 0.045f;
        float sx = 0.0f, sz = 0.0f, sxl = 0.0f, sxr = 0.0f;
        int cnt = 0, cnl = 0, cnr = 0, wide = 0;
        for (;;) {
        sx = sz = sxl = sxr = 0.0f;
        cnt = cnl = cnr = 0;
        for (int i = 0; i < nv; ++i) {
            V3 p = (*mesh_at(m, i / SKIN_CORNERS)).v[i % SKIN_CORNERS];
            if (p.y < cy - bw || p.y > cy + bw) continue;
            float x = p.x - midx;
            sx += x; sz += p.z; cnt++;
            /* arms are the outboard cluster, legs the inboard one. Without this split the hip band
               averages in the hands, which hang to hip height, and pushes both hips to arm width. */
            int leg_band = (j >= 9);
            /* The boundary between the arm column and the leg column, as a fraction of height. It was 0.175, which
               is 1 cm INSIDE this body's own leg: the leg's outer corner sits at 0.182h, so the band kept the inner
               corner and both knees landed at x = +-0.05 — on the midline, with a thigh that leaned 0.19 m inward
               over 0.31 m of height. The two columns overlap on this body (the arm's inner face is 0.159h, the
               leg's outer face 0.182h), so no single number separates them everywhere; 0.19 keeps the whole leg
               column together, and the price is that the arm joints sit on the arm's OUTER face instead of its
               centre — 3 cm, on a limb 7.5 cm wide, on a character 180 px tall. */
            float lim = 0.19f * h;
            int in_zone = leg_band ? (fabsf(x) < lim) : (fabsf(x) > lim);
            if (!in_zone) continue;
            /* Sides by SIGN of x: the mean of |x| over a symmetric body is zero. The dead band is TINY
               (1% of height) because it is only there to stop float noise choosing a side — at 5% it also
               swallowed the inner corners of a narrow leg, so the left leg's only in-zone vertices fell
               into no man's land, cnl stayed zero, and BOTH hip joints collapsed onto the spine at x = 0. */
            if (x < -0.01f * h) { sxl += x; cnl++; }
            else if (x > 0.01f * h) { sxr += x; cnr++; }
        }
        /* A band that contains no vertex is not a joint at height cy — it is a joint at the ORIGIN: `pz`
           stayed 0 and `px` stayed 0, so the joint landed at (midx, cy, 0) wherever the body happened to be.
           Ten of this body's fifteen bands were empty, because a box has vertices only at its corners and the
           bands are 4.5% of height wide: both hips, both knees, the whole spine and both upper arms sat two
           metres outside the character. Nothing showed it — an idle pose rotates the arms about their own
           vertical and the bone matrices are rest->posed — until a walk asked a knee where it was.
           The band therefore GROWS until it holds geometry, in 10% steps: the first non-empty band is the
           nearest cluster of vertices to the joint's height, which is what the fraction was trying to name. */
        if (cnt > 0) break;
        if (++wide > 40) break;               /* nothing anywhere near: keep the old fallback rather than spin */
        bw *= 1.1f;
        }
        float px = cnt ? sx / (float)cnt : 0.0f;
        float pz = cnt ? sz / (float)cnt : 0.0f;
        /* A body is symmetric, so a side with no vertices of its own mirrors the other side's mean rather
           than falling back to the spine. Coarse meshes (a box has eight corners) routinely leave one side
           empty inside a thin band, and a limb joint on the spine is worse than a mirrored guess. */
        float sidex_l = cnl ? sxl / (float)cnl : 0.0f;
        float sidex_r = cnr ? sxr / (float)cnr : 0.0f;
        if (!cnl && cnr) sidex_l = -fabsf(sidex_r);
        if (!cnr && cnl) sidex_r = fabsf(sidex_l);

        int left = (j >= 3 && j <= 5) || (j >= 9 && j <= 11);
        int right = (j >= 6 && j <= 8) || (j >= 12);
        float x = (left || right) ? (left ? sidex_l : sidex_r) : px;
        /* A limb joint whose band has geometry NONE of which is in its own column (the hands, which on this body
           hang level with the hips) used to fall back to the spine: two hands inside the pelvis. There is no arm
           at that height to measure, so the only honest answer is the joint it hangs from. */
        if (j >= 3 && cnl == 0 && cnr == 0) x = out->j[parents[j]].pos.x - midx;
        out->j[j].pos = v3(midx + x, cy, pz);
        out->j[j].parent = parents[j];
        int c = 0;
        for (; c < 15 && names[j][c]; ++c) out->name[j][c] = names[j][c];
        out->name[j][c] = '\0';
    }
    out->n = WU_RIG_JOINTS;
    return 0;
}

/* ---------------------------------------------------------------- rig-side twist fixes */

/* qmul4 was this exact quaternion multiply, character for character, differing only in declaring `const float a[4]`
   instead of `const float *a`. Two names, one body, 267 bytes each — the same shape my own Jaccard pass reported at
   1.00 and I waved through as an "API variant" without opening it. It is not a variant: it is the same function. */

static void qnorm4(float q[4])
{
    float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (n > SKIN_EPS_WSUM) for (int i = 0; i < 4; ++i) q[i] /= n;
}

void skin_swing_twist(const float q[4], const float axis[3], float swing[4], float *twist_deg)
{
    if (!q || !axis || !swing) return;
    float an = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    if (an < SKIN_EPS_WSUM) { swing[0] = swing[1] = swing[2] = 0.0f; swing[3] = 1.0f; if (twist_deg) *twist_deg = 0.0f; return; }
    float ax[3] = {axis[0] / an, axis[1] / an, axis[2] / an};
    /* the twist is the projection of the quaternion's vector part onto the axis */
    float proj = q[0] * ax[0] + q[1] * ax[1] + q[2] * ax[2];
    float twist[4] = {ax[0] * proj, ax[1] * proj, ax[2] * proj, q[3]};
    qnorm4(twist);
    /* shortest-arc stability: a negative w twist flips whole, per the reference decomposition */
    if (twist[3] < 0.0f) { twist[0] = -twist[0]; twist[1] = -twist[1]; twist[2] = -twist[2]; twist[3] = -twist[3]; }
    /* swing = q * twist^-1 */
    float ti[4] = {-twist[0], -twist[1], -twist[2], twist[3]};
    q_mul(q, ti, swing);
    qnorm4(swing);
    if (twist_deg) {
        /* 2 * atan2(|twist vector|, twist.w) at one scale: the old line paired the RAW projection
           with the NORMALIZED scalar, a ratio off by |twist|. Sign from the final twist vector. */
        float tvm = sqrtf(twist[0] * twist[0] + twist[1] * twist[1] + twist[2] * twist[2]);
        float deg = 2.0f * atan2f(tvm, twist[3]) * (180.0f / PI);
        float sgn = twist[0] * ax[0] + twist[1] * ax[1] + twist[2] * ax[2];
        *twist_deg = sgn < 0.0f ? -deg : deg;
    }
}

float skin_twist_distribute(int n, float total_deg, float *out_angles, int mode)
{
    if (!out_angles || n < 1) return 0.0f;
    float sum = 0.0f;
    if (mode == 1) {
        /* weighted toward the end of the chain: bone k gets (k+1) shares */
        float denom = (float)(n * (n + 1)) * 0.5f;
        for (int k = 0; k < n; ++k) {
            out_angles[k] = total_deg * (float)(k + 1) / denom;
            sum += out_angles[k];
        }
    } else {
        for (int k = 0; k < n; ++k) {
            out_angles[k] = total_deg / (float)n;
            sum += out_angles[k];
        }
    }
    return sum;
}

void skin_fkik_blend(const float fk[4], const float ik[4], float w, float out[4])
{
    if (!fk || !ik || !out) return;
    float t = clampf(w, 0.0f, 1.0f);
    /* shortest-arc blend: if the two are more than 180 degrees apart as quaternions, use -ik */
    float dot = fk[0] * ik[0] + fk[1] * ik[1] + fk[2] * ik[2] + fk[3] * ik[3];
    float s = dot < 0.0f ? -1.0f : 1.0f;
    for (int i = 0; i < 4; ++i) out[i] = fk[i] * (1.0f - t) + ik[i] * s * t;
    qnorm4(out);
}

/* A MASKED BIND: only the bones in `mask` may claim a vertex. Distance alone cannot separate two parts that touch -- the
   rig's arms are flush against the torso (Roblox spec), so the arm bone is nearer the chest's outer columns than the
   spine is, and every distance field in the world will hand that strip of chest to the arm. The chest then shears into a
   parallelogram whenever the arm moves. The mask is the part the vertex actually belongs to. */
int skin_weights_by_distance_masked(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                                    const unsigned char *mask, float power, float *W)
{
    if (!a || !b || !pos || !W || bones < 1 || n < 1 || !mask) return -1;
    if (power <= 0.0f) power = 2.0f;
    for (int i = 0; i < n; ++i) {
        const float px = pos[i * SKIN_CH + 0], py = pos[i * SKIN_CH + 1], pz = pos[i * SKIN_CH + 2];
        float *w = W + (size_t)i * bones;
        float sum = 0.0f;
        for (int k = 0; k < bones; ++k) {
            w[k] = 0.0f;
            if (!mask[k]) continue;
            const float d = skin_seg_distance(v3(px, py, pz), a[k], b[k], NULL);
            const float ww = 1.0f / (powf(d, power) + 1e-6f);
            w[k] = ww; sum += ww;
        }
        if (sum > 0.0f) for (int k = 0; k < bones; ++k) w[k] /= sum;
    }
    return 0;
}

/* ONE BONE PER VERTEX, ALL OR NOTHING: the binding a rig of bricks wants. Blending along a limb is what skews it -- a
   vertex half-owned by the upper arm and half by the hand is dragged into a parallelogram whenever the two disagree, and
   an arm becomes a slanted slab with a ragged edge instead of a box. Every vertex keeps its strongest bone and loses the
   rest, so each part moves rigidly and the limb cannot stretch. Seams at the joints are the accepted cost; a blocky
   character is supposed to look assembled. */
int skin_rigidize(float *W, int n, int bones)
{
    if (!W || n < 1 || bones < 1) return -1;
    for (int i = 0; i < n; ++i) {
        float *w = W + (size_t)i * bones;
        int best = -1;
        float mx = 0.0f;
        for (int k = 0; k < bones; ++k) if (w[k] > mx) { mx = w[k]; best = k; }
        for (int k = 0; k < bones; ++k) w[k] = (k == best) ? 1.0f : 0.0f;
    }
    return 0;
}

/* KEEP THE STRONG BONES, DROP THE PASSERS-BY. Inverse-power weighting always gives every bone in the rig a non-zero
   share, so a chest vertex near the shoulder ends up 50/50 between spine and upper arm and the torso shears when the arm
   swings -- measured on the two-hander: his upper body rotated and warped across six consecutive frames while his legs
   stood still. A blocky character is a set of rigid parts with a narrow blend at the joints, so anything below
   `keep_frac` of the strongest bone's weight is noise from a bone the vertex does not belong to. Prune, then renormalise
   so the weights still sum to one. */
int skin_prune_weights(float *W, int n, int bones, float keep_frac)
{
    if (!W || n < 1 || bones < 1) return -1;
    if (keep_frac <= 0.0f) return 0;
    for (int i = 0; i < n; ++i) {
        float *w = W + (size_t)i * bones;
        float mx = 0.0f;
        for (int k = 0; k < bones; ++k) if (w[k] > mx) mx = w[k];
        if (mx <= 0.0f) continue;
        const float thr = mx * keep_frac;
        for (int k = 0; k < bones; ++k) if (w[k] < thr) w[k] = 0.0f;
        skin_normalize(w, 1, bones);
    }
    return 0;
}

int skin_weights_by_distance(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                             float falloff, float *W)
{
    if (!a || !b || !pos || !W || bones < 1 || n < 1) return -1;
    float power = falloff > 0.1f ? falloff : 0.1f;
    for (int i = 0; i < n; ++i) {
        V3 p = v3(pos[i * SKIN_CH], pos[i * SKIN_CH + 1], pos[i * SKIN_CH + 2]);
        float *w = W + (size_t)i * bones;
        for (int k = 0; k < bones; ++k) {
            float d = skin_seg_distance(p, a[k], b[k], NULL);
            /* inverse power of distance: the nearest bone dominates, joints share smoothly */
            w[k] = 1.0f / (powf(d + 1e-3f, power) + 1e-6f);
        }
        skin_normalize(W + (size_t)i * bones, 1, bones);
    }
    return 0;
}
