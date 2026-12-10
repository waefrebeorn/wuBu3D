/* wu_cloth implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_cloth.h"
#define CLOTH_EPS 1e-6f        /* degenerate link length floor */
#define CLOTH_TRI_SHARE (1.0f / 3.0f)  /* one triangle's force/velocity share per point */
#define CLOTH_GROWTH_MIN 16   /* smallest allocation quantum (stitch list, contact hash) */
#define CLOTH_FRAG_MIN 8      /* first fragment-list allocation */
#define CLOTH_HASH_LOAD 4     /* contact hash slots per point */
#define CLOTH_HASH_X 73856093u  /* spatial-hash bit mixers (contact grid) */
#define CLOTH_HASH_Y 19349663u
#define CLOTH_HASH_Z 83492791u
#define CLOTH_VOL_EPS 1e-9f    /* volume-preservation significance floor */
#define CLOTH_VOL_DIV 6.0f     /* divergence-theorem tetrahedron volume divisor */
#define CLOTH_CBR_EXP (1.0f / 3.0f) /* cube-root exponent (volume -> length) */

/* Link stiffnesses (shear diagonals, every-other-vertex bend) and the OOM code. */
#define CLOTH_ERR_NOMEM -2
#define CLOTH_SHEAR_STIFF 0.6f
#define CLOTH_CAPSULE_AXIS_EPS 1e-9f
#define CLOTH_CAPSULE_REF_COS 0.9f
#define CLOTH_CAPSULE_LEN_EPS 1e-12f
#define CLOTH_CAPSULE_NORM_EPS 1e-6f
#define CLOTH_BEND_STIFF 0.25f

static int add_link(Cloth *c, int a, int b, float stiff, int kind)
{
    if (c->nlinks % 1 != 0) return -1;
    ClothLink *nl = (ClothLink *)realloc(c->link, (size_t)(c->nlinks + 1) * sizeof(ClothLink));
    if (!nl) return CLOTH_ERR_NOMEM;
    c->link = nl;
    c->link[c->nlinks].a = a;
    c->link[c->nlinks].b = b;
    c->link[c->nlinks].rest = vlen(vsub(c->p[b].x, c->p[a].x));
    c->link[c->nlinks].stiff = stiff;
    c->link[c->nlinks].kind = (uint8_t)kind;
    c->nlinks++;
    return 0;
}

int cloth_init(Cloth *c, int w, int h, float spacing)
{
    if (!c || w < 2 || h < 2 || spacing <= 0.0f) return -1;
    memset(c, 0, sizeof(*c));
    c->w = w; c->h = h; c->spacing = spacing;
    c->n = w * h;
    c->p = (ClothPoint *)calloc((size_t)c->n, sizeof(ClothPoint));
    if (!c->p) return CLOTH_ERR_NOMEM;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            c->p[i].x = v3((float)x * spacing, 0.0f, (float)y * spacing);
            c->p[i].prev = c->p[i].x;
            c->p[i].inv_mass = 1.0f;
        }
    /* structural and shear first */
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            if (x + 1 < w) add_link(c, i, i + 1, 1.0f, 0);
            if (y + 1 < h) add_link(c, i, i + w, 1.0f, 0);
            if (x + 1 < w && y + 1 < h) {
                add_link(c, i, i + w + 1, CLOTH_SHEAR_STIFF, 1);
                add_link(c, i + 1, i + w, CLOTH_SHEAR_STIFF, 1);
            }
            /* bend: every other vertex, so it does not fight the stretch solve directly */
            if (x + 2 < w) add_link(c, i, i + 2, CLOTH_BEND_STIFF, 2);
            if (y + 2 < h) add_link(c, i, i + 2 * w, CLOTH_BEND_STIFF, 2);
        }
    return 0;
}

void cloth_free(Cloth *c)
{
    if (!c) return;
    free(c->p);
    free(c->link);
    free(c->stitch);
    free(c->frag_of);
    free(c->acc);
    free(c->hash_head); free(c->hash_next); free(c->hash_cellx); free(c->hash_celly); free(c->hash_cellz);
    for (int i = 0; i < c->nfrag; ++i) { free(c->frag[i].pts); free(c->frag[i].off); }
    free(c->frag);
    c->p = NULL;
    c->link = NULL;
    c->stitch = NULL;
    c->frag_of = NULL;
    c->acc = NULL; c->acc_cap = 0;
    c->hash_head = c->hash_next = c->hash_cellx = c->hash_celly = c->hash_cellz = NULL;
    c->hash_cap = c->hash_on_cap = 0;
    c->frag = NULL;
    c->n = c->nlinks = c->nstitch = c->nfrag = 0;
}

int cloth_stitch(Cloth *c, Cloth *other, int a, int b, float rest, float stiff)
{
    if (!c || !other || a < 0 || b < 0 || a >= c->n || b >= other->n || rest <= 0.0f) return -1;
    if (c->nstitch == c->stitch_cap) {
        const int nc = c->stitch_cap ? c->stitch_cap * 2 : CLOTH_GROWTH_MIN;
        ClothStitch *ns = (ClothStitch *)realloc(c->stitch, (size_t)nc * sizeof(ClothStitch));
        if (!ns) return -1;
        c->stitch = ns;
        c->stitch_cap = nc;
    }
    c->stitch[c->nstitch++] = (ClothStitch){ other, a, b, rest, stiff };
    return 0;
}

/* Cloth-cloth contact: every free point of c keeps contact_thick from the nearest
   point of c->contact (uniform-grid hash, rebuilt each call -- the caller invokes
   this per solve iteration, interleaved like ground truncation). Pushes BOTH
   cloths apart weighted by inverse mass. Deterministic: fixed cell scan order. */
static void cloth_contact_solve(Cloth *c)
{
    Cloth *o = c->contact;
    const float th = c->contact_thick;
    if (!o || !o->p || th <= 0.0f || c->n <= 0 || o->n <= 0) return;
    const float inv = 1.0f / th;
    int cap = CLOTH_GROWTH_MIN;
    while (cap < o->n * CLOTH_HASH_LOAD) cap <<= 1;
    /* grow-only owned scratch (was 5 mallocs per solve iteration) */
    if (cap > c->hash_cap) {
        int *nh = (int *)realloc(c->hash_head, (size_t)cap * sizeof(int));
        if (!nh) return;
        c->hash_head = nh;
        c->hash_cap = cap;
    }
    if (o->n > c->hash_on_cap) {
        int *nn = (int *)realloc(c->hash_next, (size_t)o->n * sizeof(int));
        int *nx = (int *)realloc(c->hash_cellx, (size_t)o->n * sizeof(int));
        int *ny = (int *)realloc(c->hash_celly, (size_t)o->n * sizeof(int));
        int *nz = (int *)realloc(c->hash_cellz, (size_t)o->n * sizeof(int));
        if (!nn || !nx || !ny || !nz) {
            /* keep whichever reallocs succeeded (each freed its old block) */
            if (nn) c->hash_next = nn;
            if (nx) c->hash_cellx = nx;
            if (ny) c->hash_celly = ny;
            if (nz) c->hash_cellz = nz;
            return;
        }
        c->hash_next = nn; c->hash_cellx = nx; c->hash_celly = ny; c->hash_cellz = nz;
        c->hash_on_cap = o->n;
    }
    int *head = c->hash_head, *next = c->hash_next;
    int *cellx = c->hash_cellx, *celly = c->hash_celly, *cellz = c->hash_cellz;
    for (int i = 0; i < cap; ++i) head[i] = -1;
    for (int j = 0; j < o->n; ++j) {
        const int ix = (int)floorf(o->p[j].x.x * inv), iy = (int)floorf(o->p[j].x.y * inv), iz = (int)floorf(o->p[j].x.z * inv);
        cellx[j] = ix; celly[j] = iy; cellz[j] = iz;
        const unsigned hh = ((unsigned)ix * CLOTH_HASH_X) ^ ((unsigned)iy * CLOTH_HASH_Y) ^ ((unsigned)iz * CLOTH_HASH_Z);
        const int slot = (int)(hh & (unsigned)(cap - 1));
        next[j] = head[slot];
        head[slot] = j;
    }
    for (int i = 0; i < c->n; ++i) {
        if (c->p[i].inv_mass <= 0.0f) continue;
        if (c->frag_of && c->frag_of[i] >= 0) continue;
        const int ix = (int)floorf(c->p[i].x.x * inv), iy = (int)floorf(c->p[i].x.y * inv), iz = (int)floorf(c->p[i].x.z * inv);
        int best = -1;
        float best2 = th * th;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const unsigned hh = ((unsigned)(ix + dx) * CLOTH_HASH_X) ^ ((unsigned)(iy + dy) * CLOTH_HASH_Y) ^ ((unsigned)(iz + dz) * CLOTH_HASH_Z);
                    for (int j = head[(int)(hh & (unsigned)(cap - 1))]; j >= 0; j = next[j]) {
                        if (cellx[j] != ix + dx || celly[j] != iy + dy || cellz[j] != iz + dz) continue;
                        if (o->frag_of && o->frag_of[j] >= 0) continue;
                        const V3 d = vsub(c->p[i].x, o->p[j].x);
                        const float d2 = vdot(d, d);
                        if (d2 < best2) { best2 = d2; best = j; }
                    }
                }
        if (best < 0) continue;
        const float dist = sqrtf(best2);
        V3 dir = dist > CLOTH_EPS ? vmul(vsub(c->p[i].x, o->p[best].x), 1.0f / dist) : v3(0, 1, 0);
        const float corr = th - dist;
        const float wsum = c->p[i].inv_mass + o->p[best].inv_mass;
        if (wsum <= 0.0f) continue;
        c->p[i].x = vadd(c->p[i].x, vmul(dir, corr * (c->p[i].inv_mass / wsum)));
        o->p[best].x = vsub(o->p[best].x, vmul(dir, corr * (o->p[best].inv_mass / wsum)));
    }
    /* hash scratch is cloth-owned and reused: no frees */
}

/* Shatter formation: flood-fill connected components over intact links; a component
   with no pinned point becomes a rigid fragment (offsets frozen), its centroid
   continues under gravity as a free verlet body. */
static void cloth_shatter_form(Cloth *c, float dt)
{
    if (!c->frag_of) {
        c->frag_of = (int *)malloc((size_t)c->n * sizeof(int));
        if (!c->frag_of) return;
        for (int i = 0; i < c->n; ++i) c->frag_of[i] = -1;
    }
    int *seen = (int *)calloc((size_t)c->n, sizeof(int));
    int *stack = (int *)malloc((size_t)c->n * sizeof(int));
    int *comp = (int *)malloc((size_t)c->n * sizeof(int));
    if (!seen || !stack || !comp) { free(seen); free(stack); free(comp); return; }
    for (int s0 = 0; s0 < c->n; ++s0) {
        if (seen[s0] || c->frag_of[s0] >= 0) continue;
        int nc = 0, sp = 0, pinned = 0;
        stack[sp++] = s0;
        seen[s0] = 1;
        while (sp > 0) {
            const int u = stack[--sp];
            comp[nc++] = u;
            if (c->p[u].inv_mass <= 0.0f) pinned = 1;
            for (int k = 0; k < c->nlinks; ++k) {
                if (c->link[k].stiff <= 0.0f) continue;
                int v = -1;
                if (c->link[k].a == u) v = c->link[k].b;
                else if (c->link[k].b == u) v = c->link[k].a;
                if (v < 0 || seen[v] || c->frag_of[v] >= 0) continue;
                seen[v] = 1;
                stack[sp++] = v;
            }
        }
        if (pinned) continue;
        if (c->nfrag == c->frag_cap) {
            const int ncap = c->frag_cap ? c->frag_cap * 2 : CLOTH_FRAG_MIN;
            ClothFrag *nf = (ClothFrag *)realloc(c->frag, (size_t)ncap * sizeof(ClothFrag));
            if (!nf) continue;
            c->frag = nf;
            c->frag_cap = ncap;
        }
        ClothFrag *fr = &c->frag[c->nfrag];
        fr->pts = (int *)malloc((size_t)nc * sizeof(int));
        fr->off = (V3 *)malloc((size_t)nc * sizeof(V3));
        if (!fr->pts || !fr->off) { free(fr->pts); free(fr->off); continue; }
        fr->npts = nc;
        V3 cen = v3(0, 0, 0), vel = v3(0, 0, 0);
        for (int q = 0; q < nc; ++q) {
            fr->pts[q] = comp[q];
            cen = vadd(cen, c->p[comp[q]].x);
            vel = vadd(vel, vsub(c->p[comp[q]].x, c->p[comp[q]].prev));
        }
        cen = vmul(cen, 1.0f / (float)nc);
        vel = vmul(vel, 1.0f / ((float)nc * (dt > 0.0f ? dt : 1.0f)));
        for (int q = 0; q < nc; ++q) {
            fr->off[q] = vsub(c->p[comp[q]].x, cen);
            c->frag_of[comp[q]] = c->nfrag;
        }
        fr->cen = cen;
        fr->prev_cen = vsub(cen, vmul(vel, dt > 0.0f ? dt : 0.0f));
        c->nfrag++;
    }
    free(seen); free(stack); free(comp);
}

static void cloth_shatter_update(Cloth *c, float dt, V3 gravity, float damping)
{
    const float dt2 = dt * dt;
    for (int fi = 0; fi < c->nfrag; ++fi) {
        ClothFrag *fr = &c->frag[fi];
        V3 vel = vmul(vsub(fr->cen, fr->prev_cen), damping);
        fr->prev_cen = fr->cen;
        fr->cen = vadd(fr->cen, vadd(vel, vmul(gravity, dt2)));
        for (int q = 0; q < fr->npts; ++q) {
            ClothPoint *pt = &c->p[fr->pts[q]];
            pt->x = vadd(fr->cen, fr->off[q]);
            pt->prev = pt->x;
        }
    }
}

void cloth_pin(Cloth *c, int idx, int pinned)
{
    if (!c || idx < 0 || idx >= c->n) return;
    c->p[idx].inv_mass = pinned ? 0.0f : 1.0f;
    c->p[idx].prev = c->p[idx].x;
}

void cloth_step(Cloth *c, float dt, V3 gravity, float damping, int iters)
{
    if (!c || !c->p || dt <= 0.0f) return;
    float dt2 = dt * dt;
    if (c->shatter_on && !c->frag_of) {
        c->frag_of = (int *)malloc((size_t)c->n * sizeof(int));
        if (c->frag_of) for (int i = 0; i < c->n; ++i) c->frag_of[i] = -1;
    }
    /* Aerodynamic wind accel (opt-in): per-grid-triangle force from the relative wind,
       distributed over the triangle's free points. Zero when wind_cd == 0 (legacy path). */
    int use_acc = 0;
    if (c->wind_cd > 0.0f && c->w > 1 && c->h > 1 && c->n == c->w * c->h) {
        if (c->acc_cap < c->n) {
            V3 *na = (V3 *)realloc(c->acc, (size_t)c->n * sizeof(V3));
            if (na) { c->acc = na; c->acc_cap = c->n; }
        }
        if (c->acc && c->acc_cap >= c->n) {
            use_acc = 1;
            for (int i = 0; i < c->n; ++i) c->acc[i] = v3(0.0f, 0.0f, 0.0f);
            for (int gy = 0; gy + 1 < c->h; ++gy)
                for (int gx = 0; gx + 1 < c->w; ++gx) {
                    int a = gy * c->w + gx, b = a + 1, d = a + c->w, e = d + 1;
                    const int tris[2][3] = { {a, b, d}, {b, e, d} };
                    for (int tt = 0; tt < 2; ++tt) {
                        int ia = tris[tt][0], ib = tris[tt][1], ic = tris[tt][2];
                        V3 cr = vcross(vsub(c->p[ib].x, c->p[ia].x), vsub(c->p[ic].x, c->p[ia].x));
                        float a2 = vlen(cr);
                        if (a2 < CLOTH_EPS) continue;
                        V3 nrm = vmul(cr, 1.0f / a2);
                        V3 tv = vadd(vadd(vsub(c->p[ia].x, c->p[ia].prev), vsub(c->p[ib].x, c->p[ib].prev)), vsub(c->p[ic].x, c->p[ic].prev));
                        tv = vmul(tv, CLOTH_TRI_SHARE / dt);
                        float fn = vdot(nrm, vsub(c->wind, tv));
                        float fm = 0.5f * c->wind_cd * (0.5f * a2) * fn * (fn < 0.0f ? -fn : fn);
                        V3 fv = vmul(nrm, fm * CLOTH_TRI_SHARE);
                        int idxs[3] = { ia, ib, ic };
                        for (int k = 0; k < (int)(sizeof(idxs) / sizeof(idxs[0])); ++k)
                            if (c->p[idxs[k]].inv_mass > 0.0f)
                                c->acc[idxs[k]] = vadd(c->acc[idxs[k]], vmul(fv, c->p[idxs[k]].inv_mass));
                    }
                }
        }
    }
    for (int i = 0; i < c->n; ++i) {
        ClothPoint *q = &c->p[i];
        if (c->frag_of && c->frag_of[i] >= 0) { q->prev = q->x; continue; }  /* driven by its fragment */
        if (q->inv_mass <= 0.0f) { q->prev = q->x; continue; }
        V3 vel = vmul(vsub(q->x, q->prev), damping);
        q->prev = q->x;
        V3 tot = gravity;
        if (use_acc) tot = vadd(tot, c->acc[i]);
        q->x = vadd(q->x, vadd(vel, vmul(tot, dt2)));
    }
    if (iters < 1) iters = 1;
    int shatter_tears = 0;
    for (int it = 0; it < iters; ++it) {
        for (int k = 0; k < c->nlinks; ++k) {
            ClothLink *l = &c->link[k];
            if (l->stiff <= 0.0f) continue;              /* torn links stay torn */
            if (c->frag_of && (c->frag_of[l->a] >= 0 || c->frag_of[l->b] >= 0)) continue;
            ClothPoint *a = &c->p[l->a], *b = &c->p[l->b];
            float w = a->inv_mass + b->inv_mass;
            if (w <= 0.0f) continue;
            V3 d = vsub(b->x, a->x);
            float dist = vlen(d);
            if (dist < CLOTH_EPS) continue;
            float strain = (dist - l->rest) / (l->rest > CLOTH_EPS ? l->rest : 1.0f);
            if (c->shatter_on && c->shatter_strain > 0.0f && strain > c->shatter_strain) { l->stiff = 0.0f; shatter_tears++; continue; }
            if (c->tear_strain > 0.0f && strain > c->tear_strain) { l->stiff = 0.0f; continue; }
            if (c->plastic_yield > 0.0f && strain > c->plastic_yield)
                l->rest += c->plastic_rate * (dist - l->rest);   /* permanent set */
            float diff = (dist - l->rest) / dist / w * l->stiff;
            a->x = vadd(a->x, vmul(d, a->inv_mass * diff));
            b->x = vsub(b->x, vmul(d, b->inv_mass * diff));
        }
        /* PENETRATION TRUNCATION, interleaved with the solve (NeDO's named trick):
           project out of the ground plane every iteration, not once at the end, so
           contacts propagate through the constraint network within the step. */
        if (c->ground_on) {
            for (int i = 0; i < c->n; ++i)
                if (c->p[i].inv_mass > 0.0f && c->p[i].x.y < c->ground_y) c->p[i].x.y = c->ground_y;
        }
        /* STITCHING: cross-cloth distance constraints, same projection as links */
        for (int si = 0; si < c->nstitch; ++si) {
            const ClothStitch *st = &c->stitch[si];
            if (!st->other || !st->other->p) continue;
            if (c->frag_of && c->frag_of[st->a] >= 0) continue;
            if (st->other->frag_of && st->other->frag_of[st->b] >= 0) continue;
            ClothPoint *a = &c->p[st->a], *b = &st->other->p[st->b];
            const float w = a->inv_mass + b->inv_mass;
            if (w <= 0.0f) continue;
            const V3 d = vsub(b->x, a->x);
            const float dist = vlen(d);
            if (dist < CLOTH_EPS) continue;
            const float diff = (dist - st->rest) / dist / w * st->stiff;
            a->x = vadd(a->x, vmul(d, a->inv_mass * diff));
            b->x = vsub(b->x, vmul(d, b->inv_mass * diff));
        }
        /* MULTI-LAYER CONTACT: thickness projection interleaved with the solve */
        if (c->contact) cloth_contact_solve(c);
    }
    /* SHATTER: move existing fragments, then form new ones from this step's tears */
    if (c->nfrag > 0) cloth_shatter_update(c, dt, gravity, damping);
    if (c->shatter_on && shatter_tears > 0) cloth_shatter_form(c, dt);
    /* VOLUME PRESERVATION (soft bodies): signed volume of the grid surface by the
       divergence theorem over cell triangles; scale about the centroid toward the
       rest volume. Meaningful for closed cloth; guarded to a no-op otherwise. */
    if (c->volume_keep > 0.0f && c->nfrag == 0) {
        float vol = 0.0f;
        V3 cen = v3(0, 0, 0);
        for (int i = 0; i < c->n; ++i) cen = vadd(cen, c->p[i].x);
        if (c->n > 0) cen = vmul(cen, 1.0f / (float)c->n);
        for (int y = 0; y + 1 < c->h; ++y)
            for (int x = 0; x + 1 < c->w; ++x) {
                int i = y * c->w + x;
                V3 a = vsub(c->p[i].x, cen), b = vsub(c->p[i + 1].x, cen);
                V3 d2 = vsub(c->p[i + c->w].x, cen), e = vsub(c->p[i + c->w + 1].x, cen);
                vol += vdot(a, vcross(b, e)) + vdot(a, vcross(e, d2));
            }
        vol /= CLOTH_VOL_DIV;
        if (c->rest_vol == 0.0f) c->rest_vol = vol;
        if (fabsf(c->rest_vol) > CLOTH_VOL_EPS && fabsf(vol) > CLOTH_VOL_EPS) {
            float s = powf(fabsf(c->rest_vol / vol), CLOTH_CBR_EXP);
            float f = 1.0f + c->volume_keep * (s - 1.0f);
            for (int i = 0; i < c->n; ++i)
                if (c->p[i].inv_mass > 0.0f)
                    c->p[i].x = vadd(cen, vmul(vsub(c->p[i].x, cen), f));
        }
    }
}

static int cloth_link_torn(const Cloth *c, int a, int b)
{
    for (int k = 0; k < c->nlinks; ++k)
        if ((c->link[k].a == a && c->link[k].b == b) || (c->link[k].a == b && c->link[k].b == a))
            return c->link[k].stiff <= 0.0f;
    return 0;
}

void cloth_set_fabric(Cloth *c, float bend_mul, float shear_mul)
{
    if (!c || !c->link) return;
    float bm = bend_mul < 0.0f ? 0.0f : bend_mul;
    float sm = shear_mul < 0.0f ? 0.0f : shear_mul;
    for (int i = 0; i < c->nlinks; ++i) {
        if (c->link[i].kind == 1) c->link[i].stiff = CLOTH_SHEAR_STIFF * sm;
        else if (c->link[i].kind == 2) c->link[i].stiff = CLOTH_BEND_STIFF * bm;
    }
}

int cloth_collide_capsules(Cloth *c, const V3 *segs, const float *radii, int ncaps, float margin)
{
    if (!c || !c->p || !segs || !radii || ncaps < 1) return 0;
    int hits = 0;
    for (int ci = 0; ci < ncaps; ++ci) {
        V3 a = segs[2 * ci], b = segs[2 * ci + 1];
        V3 ab = vsub(b, a);
        float len2 = vdot(ab, ab);
        float r = radii[ci] + margin;
        if (r <= 0.0f) continue;
        for (int i = 0; i < c->n; ++i) {
            ClothPoint *pt = &c->p[i];
            if (pt->inv_mass <= 0.0f) continue;   /* pinned points are the caller's responsibility */
            float t = len2 > 0.0f ? clampf(vdot(vsub(pt->x, a), ab) / len2, 0.0f, 1.0f) : 0.0f;
            V3 q = vadd(a, vmul(ab, t));
            V3 d = vsub(pt->x, q);
            float dist = vlen(d);
            if (dist >= r) continue;
            V3 n;
            if (dist > CLOTH_CAPSULE_AXIS_EPS) n = vmul(d, 1.0f / dist);
            else {
                /* exactly on the axis: any perpendicular works, pick from the segment direction */
                V3 ref = fabsf(ab.y) < CLOTH_CAPSULE_REF_COS * (vlen(ab) + CLOTH_CAPSULE_LEN_EPS) ? v3(0, 1, 0) : v3(1, 0, 0);
                n = vnorm(vcross(ab, ref));
                if (vlen(n) < CLOTH_CAPSULE_NORM_EPS) n = v3(0, 1, 0);
            }
            V3 want = vadd(q, vmul(n, r));
            V3 disp = vsub(want, pt->x);
            pt->x = vadd(pt->x, disp);
            pt->prev = vadd(pt->prev, disp);   /* keep the implied velocity: projection must not add energy */
            ++hits;
        }
    }
    return hits;
}

int cloth_collide_capsules_swept(Cloth *c, const V3 *snap_x, const V3 *from, const V3 *to,
                                 const float *radii, int ncaps, float margin)
{
    if (!c || !c->p || !snap_x || !from || !to || !radii || ncaps < 1) return 0;
    int hits = 0;
    for (int ci = 0; ci < ncaps; ++ci) {
        V3 a0 = from[2 * ci], b0 = from[2 * ci + 1];
        V3 a1 = to[2 * ci], b1 = to[2 * ci + 1];
        V3 ab0 = vsub(b0, a0);
        float len20 = vdot(ab0, ab0);
        float r = radii[ci] + margin;
        if (r <= 0.0f) continue;
        for (int i = 0; i < c->n; ++i) {
            ClothPoint *pt = &c->p[i];
            if (pt->inv_mass <= 0.0f) continue;
            V3 p0 = snap_x[i], p1 = pt->x;
            float t0 = len20 > 0.0f ? clampf(vdot(vsub(p0, a0), ab0) / len20, 0.0f, 1.0f) : 0.0f;
            V3 q0 = vadd(a0, vmul(ab0, t0));
            V3 d0 = vsub(p0, q0);
            float dist0 = vlen(d0);
            V3 n0;
            if (dist0 > CLOTH_CAPSULE_AXIS_EPS) n0 = vmul(d0, 1.0f / dist0);
            else {
                V3 ref = fabsf(ab0.y) < CLOTH_CAPSULE_REF_COS * (vlen(ab0) + CLOTH_CAPSULE_LEN_EPS) ? v3(0, 1, 0) : v3(1, 0, 0);
                n0 = vnorm(vcross(ab0, ref));
                if (vlen(n0) < CLOTH_CAPSULE_NORM_EPS) n0 = v3(0, 1, 0);
            }
            V3 q1 = vadd(a1, vmul(vsub(b1, a1), t0));
            float d_start = dist0;
            float d_end = d_start + vdot(vsub(vsub(p1, p0), vsub(q1, q0)), n0);
            float dmin = d_start < d_end ? d_start : d_end;
            if (dmin >= r) continue;                       /* no predicted contact along n0 */
            if (d_start < r && d_end < r) continue;        /* already inside at both ends: discrete pass owns it */
            float s = vdot(vsub(p1, q1), n0);
            if (s >= r) continue;
            V3 disp = vmul(n0, r - s);
            pt->x = vadd(pt->x, disp);
            pt->prev = vadd(pt->prev, disp);
            ++hits;
        }
    }
    return hits;
}

int cloth_to_mesh(const Cloth *c, Mesh *m, uint8_t r, uint8_t g, uint8_t b)
{
    if (!c || !m || c->n < 4) return -1;
    int made = 0;
    for (int y = 0; y + 1 < c->h; ++y)
        for (int x = 0; x + 1 < c->w; ++x) {
            int i = y * c->w + x;
            /* torn topology change: a cell with a broken edge does not render */
            if (cloth_link_torn(c, i, i + 1) || cloth_link_torn(c, i, i + c->w) ||
                cloth_link_torn(c, i + 1, i + c->w + 1) || cloth_link_torn(c, i + c->w, i + c->w + 1))
                continue;
            Quad q = quad_make(c->p[i].x, c->p[i + 1].x, c->p[i + c->w + 1].x, c->p[i + c->w].x,
                               v3(0, 1, 0), r, g, b);
            mesh_push(m, q);
            made++;
        }
    mesh_normals(m);
    return made;
}
