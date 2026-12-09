/* wu_shadow implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_f16.h"   /* gnrm decode for the floor gate */
#include "wu_shadow.h"

/* Light-space near reject for shadow-map triangles (value unchanged). */
#define SHADOW_NEAR_Z 0.05f
#define SHADOW_FAR_Z 1e30f
#define SHADOW_CACHE_FNV_OFFSET 1469598103934665603ULL
#define SHADOW_CACHE_FNV_PRIME 1099511628211ULL
#include <stdio.h>
#define SHADOW_NY_STRIDE 3      /* gnrm floats per pixel (matches Frame FR_CH) */
#define SHADOW_FLOOR_NY 0.7f    /* G-buffer normal.y above this counts as floor for pools */
#define SHADOW_DARKEN 0.85f   /* silhouette mask scales pixels by (1 - FULL*darkness) */
#define SHADOW_ROUND 0.5f     /* darken-loop rounding */
#define SHADOW_MASK_EPS 0.001f /* barycentric edge tolerance for the mask fill */
#define SHADOW_SPAN_INF 1e30   /* per-row span sentinel (planar mask fill) */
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
    if (av[2] <= SHADOW_NEAR_Z || bv[2] <= SHADOW_NEAR_Z || cv[2] <= SHADOW_NEAR_Z) return;   /* no near clipping in light space */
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
            Quad q = *mesh_at(&n->mesh, i);
            V3 p[4];
            for (int k = 0; k < 4; ++k) p[k] = m4_point(w, q.v[k]);
            shadow_raster_tri(f, p[0], p[1], p[2]);
            shadow_raster_tri(f, p[0], p[2], p[3]);
        }
    for (Node *c = n->child; c; c = c->sibling) shadow_draw(f, c, w);
}

/* ---- shadow-map cache -----------------------------------------------------
   Static casters re-rasterized every frame are pure waste: the same depth
   map is rebuilt hundreds of times per shot (every film_sets call site).
   Research pattern (SparkEngine ShadowCacheEntry, Unreal VSM static pages,
   Babylon-Lite CSM static cache): key the cache on an FNV-1a hash of the
   light state AND the caster geometry, reuse the depth buffer on a hit.
   The hash covers exactly what shadow_draw reads — node visible/pos/rot_y/
   scale chain and every quad's four vertex positions — so a moved caster,
   a moved light, or a resized map all miss and rebuild. Multi-entry adaptive
   arena below (was single-entry; alternating static scenes now hit instead of
   thrashing). Process-lifetime: film renders are one scene at a time, and a
   miss costs one memcpy into the cache. WU_SHADOW_CACHE=0 disables.
   shadow_build is called from the main thread only (bands read the map
   afterwards), so the cache needs no lock. */
static unsigned long g_shadow_hits = 0, g_shadow_misses = 0;

static uint64_t shadow_fnv(const void *data, size_t n, uint64_t h)
{
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < n; ++i) { h ^= (uint64_t)p[i]; h *= SHADOW_CACHE_FNV_PRIME; }
    return h;
}
static uint64_t shadow_hash_f(uint64_t h, float v) { return shadow_fnv(&v, sizeof(v), h); }
static uint64_t shadow_hash_v3(uint64_t h, V3 v)
{
    h = shadow_hash_f(h, v.x); h = shadow_hash_f(h, v.y); return shadow_hash_f(h, v.z);
}
static uint64_t shadow_hash_node(uint64_t h, const Node *n)
{
    if (!n) return h;
    /* node fields shadow_draw actually consumes */
    unsigned char vis = n->visible ? 1 : 0, hm = n->has_mesh ? 1 : 0;
    h = shadow_fnv(&vis, 1, h);
    h = shadow_fnv(&hm, 1, h);
    h = shadow_hash_v3(h, n->pos);
    h = shadow_hash_f(h, n->rot_y);
    h = shadow_hash_f(h, n->scale);
    if (n->has_mesh) {
        h = shadow_fnv(&n->mesh.n, sizeof(n->mesh.n), h);
        for (int i = 0; i < n->mesh.n; ++i) {
            const Quad *q = mesh_at(&n->mesh, i);
            for (int k = 0; k < 4; ++k) h = shadow_hash_v3(h, q->v[k]);
            h = shadow_fnv(&q->alpha, sizeof(q->alpha), h);
        }
    }
    for (const Node *c = n->child; c; c = c->sibling) h = shadow_hash_node(h, c);
    return h;
}
/* ---- adaptive arena ----------------------------------------------------------
   The cache grew from one entry to an 8-slot arena with LFU+recency victim
   scoring (W-TinyLFU family, researched 2026-12-09): each entry carries a
   saturating frequency count and a last-access tick; eviction takes the coldest
   (lowest freq, then oldest tick). Frequencies decay by halving every
   SHADOW_CACHE_DECAY_EVERY accesses (TinyLFU reset), so stale popularity fades
   instead of pinning a slot forever. Evicted entries leave tombstones: the slot
   keeps key+freq as a ghost until reused, and a small ghost ring retains the
   (key,freq) of a LIVE slot recycled directly -- a returning key re-enters with
   its history instead of starting at zero. Offline expert profile:
   WU_SHADOW_PROFILE=<file> of "<key> <freq>" decimal lines seeds the ghost ring
   at first use (the hot tier), so profiled scenes win admission before they
   have been seen in this process. Output is identical under every policy: the
   cache is pure memoization of shadow_draw, so hit/miss/evict patterns never
   change a pixel. WU_SHADOW_CACHE=0 disables. */

#define SHADOW_CACHE_SLOTS 8
#define SHADOW_CACHE_GHOSTS 8
#define SHADOW_CACHE_FREQ_MAX 255u
#define SHADOW_CACHE_DECAY_EVERY 1024u

enum { SLOT_EMPTY = 0, SLOT_LIVE = 1, SLOT_TOMB = 2 };

typedef struct {
    int state;
    uint64_t key;
    float *depth;      /* this slot's arena buffer, grow-only */
    size_t n;
    int written;
    unsigned freq;     /* saturating LFU count; decay-halved */
    unsigned tick;     /* last-access ordinal (recency) */
    unsigned gen;      /* bumped on every reuse; a tombstone is the previous generation's ghost */
} ShadowSlot;

static ShadowSlot g_shadow_slots[SHADOW_CACHE_SLOTS];
static unsigned g_shadow_clock = 0;
static unsigned long g_shadow_evictions = 0;
static struct { uint64_t key; unsigned freq; } g_shadow_ghosts[SHADOW_CACHE_GHOSTS];
static unsigned g_shadow_ghost_head = 0;
static int g_shadow_profile_loaded = 0;

static void shadow_cache_decay(void)
{
    for (int i = 0; i < SHADOW_CACHE_SLOTS; ++i) g_shadow_slots[i].freq >>= 1;
    for (int i = 0; i < SHADOW_CACHE_GHOSTS; ++i) g_shadow_ghosts[i].freq >>= 1;
}

static void shadow_cache_touch(ShadowSlot *sl)
{
    if (!(++g_shadow_clock % SHADOW_CACHE_DECAY_EVERY)) shadow_cache_decay();
    if (sl->freq < SHADOW_CACHE_FREQ_MAX) sl->freq++;
    sl->tick = g_shadow_clock;
}

static void shadow_ghost_push(uint64_t key, unsigned freq)
{
    g_shadow_ghosts[g_shadow_ghost_head].key = key;
    g_shadow_ghosts[g_shadow_ghost_head].freq = freq;
    g_shadow_ghost_head = (g_shadow_ghost_head + 1) % SHADOW_CACHE_GHOSTS;
}

static unsigned shadow_ghost_freq(uint64_t key)
{
    for (int i = 0; i < SHADOW_CACHE_GHOSTS; ++i)
        if (g_shadow_ghosts[i].key == key) return g_shadow_ghosts[i].freq;
    return 0;
}

static void shadow_cache_load_profile(void)
{
    if (g_shadow_profile_loaded) return;
    g_shadow_profile_loaded = 1;
    const char *path = getenv("WU_SHADOW_PROFILE");
    if (!path || !path[0]) return;
    FILE *fp = fopen(path, "r");
    if (!fp) return;
    unsigned long long k;
    unsigned fr;
    while (fscanf(fp, "%llu %u", &k, &fr) == 2) {
        if (fr > SHADOW_CACHE_FREQ_MAX) fr = SHADOW_CACHE_FREQ_MAX;
        shadow_ghost_push((uint64_t)k, fr);
    }
    fclose(fp);
}

static int shadow_cache_lookup(Frame *f, uint64_t key, size_t nn)
{
    shadow_cache_load_profile();
    for (int i = 0; i < SHADOW_CACHE_SLOTS; ++i) {
        ShadowSlot *sl = &g_shadow_slots[i];
        if (sl->state == SLOT_LIVE && sl->key == key && sl->n == nn && sl->depth) {
            memcpy(f->shadow.smap, sl->depth, nn * sizeof(float));
            shadow_cache_touch(sl);
            g_shadow_hits++;
            return sl->written;
        }
    }
    g_shadow_misses++;
    return -1;
}

static void shadow_cache_store(Frame *f, uint64_t key, size_t nn, int written)
{
    shadow_cache_load_profile();
    ShadowSlot *pick = NULL;
    unsigned base_freq = shadow_ghost_freq(key);
    for (int i = 0; i < SHADOW_CACHE_SLOTS && !pick; ++i)
        if (g_shadow_slots[i].state == SLOT_LIVE && g_shadow_slots[i].key == key) pick = &g_shadow_slots[i];
    if (!pick)
        for (int i = 0; i < SHADOW_CACHE_SLOTS && !pick; ++i)
            if (g_shadow_slots[i].state == SLOT_EMPTY) pick = &g_shadow_slots[i];
    if (!pick) {
        int best = -1;
        for (int i = 0; i < SHADOW_CACHE_SLOTS; ++i) {
            ShadowSlot *sl = &g_shadow_slots[i];
            if (sl->state == SLOT_TOMB && sl->key == key) { pick = sl; base_freq = sl->freq; break; }
            if (sl->state == SLOT_TOMB && (best < 0 || sl->freq < g_shadow_slots[best].freq ||
                (sl->freq == g_shadow_slots[best].freq && sl->tick < g_shadow_slots[best].tick)))
                best = i;
        }
        if (!pick && best >= 0) { pick = &g_shadow_slots[best]; base_freq = pick->freq; }
    }
    if (!pick) {   /* all LIVE: evict the coldest (LFU, then oldest tick); its history survives as a ghost */
        int best = 0;
        for (int i = 1; i < SHADOW_CACHE_SLOTS; ++i) {
            ShadowSlot *sl = &g_shadow_slots[i], *bs = &g_shadow_slots[best];
            if (sl->freq < bs->freq || (sl->freq == bs->freq && sl->tick < bs->tick)) best = i;
        }
        pick = &g_shadow_slots[best];
        shadow_ghost_push(pick->key, pick->freq);
        g_shadow_evictions++;
    }
    float *nd = (float *)realloc(pick->depth, nn * sizeof(float));
    if (!nd) { pick->state = SLOT_TOMB; pick->gen++; return; }  /* keep the ghost; pixels already correct */
    memcpy(nd, f->shadow.smap, nn * sizeof(float));
    pick->depth = nd;
    pick->n = nn;
    pick->key = key;
    pick->written = written;
    pick->freq = base_freq;
    pick->state = SLOT_LIVE;
    pick->gen++;
    shadow_cache_touch(pick);
}

static uint64_t shadow_cache_key(Scene *s, V3 light, V3 centre, int size, float fov_deg, float bias)
{
    uint64_t h = SHADOW_CACHE_FNV_OFFSET; /* FNV offset basis */
    h = shadow_hash_v3(h, light);
    h = shadow_hash_v3(h, centre);
    h = shadow_hash_f(h, fov_deg);
    h = shadow_hash_f(h, bias);
    h = shadow_fnv(&size, sizeof(size), h);
    return shadow_hash_node(h, s ? s->root : NULL);
}

/* returns the number of shadow texels written */
int shadow_build(Frame *f, Scene *s, V3 light, V3 centre, int size, float fov_deg, float bias)
{
    const char *ce = getenv("WU_SHADOW_CACHE");
    int use_cache = !(ce && ce[0] == '0');
    uint64_t key = use_cache ? shadow_cache_key(s, light, centre, size, fov_deg, bias) : 0;
    size_t nn = (size_t)size * (size_t)size;

    f->shadow.ssize = size;
    f->shadow.bias = bias;
    f->shadow.tan = tanf(fov_deg * PI / 360.0f);

    V3 fwd = vnorm(vsub(centre, light));
    V3 ref = v3(0, 1, 0);
    V3 r = vcross(fwd, ref);
    if (vlen(r) < 1e-4f) { ref = v3(0, 0, 1); r = vcross(fwd, ref); }
    r = vnorm(r);
    V3 u = vnorm(vcross(r, fwd));
    f->shadow.mat[0] = r.x; f->shadow.mat[1] = r.y; f->shadow.mat[2] = r.z;  f->shadow.mat[3] = -vdot(r, light);
    f->shadow.mat[4] = u.x; f->shadow.mat[5] = u.y; f->shadow.mat[6] = u.z;  f->shadow.mat[7] = -vdot(u, light);
    f->shadow.mat[8] = fwd.x; f->shadow.mat[9] = fwd.y; f->shadow.mat[10] = fwd.z; f->shadow.mat[11] = -vdot(fwd, light);

    free(f->shadow.smap);
    f->shadow.smap = (float *)malloc(nn * sizeof(float));
    if (!f->shadow.smap) return 0;

    if (use_cache) {
        int hit = shadow_cache_lookup(f, key, nn);
        if (hit >= 0) return hit;
    }
    for (size_t i = 0; i < nn; ++i) f->shadow.smap[i] = SHADOW_FAR_Z;

    shadow_draw(f, s->root, m4_identity());
    int written = 0;
    for (size_t i = 0; i < nn; ++i) written += f->shadow.smap[i] < SHADOW_FAR_Z;

    if (use_cache) shadow_cache_store(f, key, nn, written);
    return written;
}

int shadow_planar(Frame *f, Cam *cam, const Mesh *m, M4 xf, V3 light_dir, float plane_y, float darkness)
{
    if (!f || !cam || !m) return -1;
    if (!m->head || m->n < 1) return 0;      /* nothing to project is not an error */
    float ly = light_dir.y;
    /* A planar shadow is the object projected along the light, so its size scales with 1/ly. At 1e-4 that factor is ten
       thousand: a knee-high character casts a spike that crosses the frame and reads as a black shard between the legs.
       It looked like a modelling defect for a long time and was this. A low sun genuinely does cast a long shadow, but
       an unclipped projection is not a long shadow, it is a runaway one -- so below a grazing angle the shadow is
       dropped rather than drawn wrong. */
    if (fabsf(ly) < 0.30f) return 0;
    float d = clampf(darkness, 0.0f, 1.0f);
    /* The old palette interpolated 22 -> 8, so `darkness` moved the shadow between two shades of nearly black: on the
       film's bright floor (254,236,231) it was a 93% darkening and read as a hole punched in the ground, and lowering
       darkness changed nothing because both ends of the ramp were dark. A shadow is the floor with the key removed, not
       a fixed black polygon, so the ramp starts high and darkness pulls it down. */
    /* A SHADOW IS A DARKENING, NOT A FILL. This painted an opaque polygon in a colour chosen from `darkness`, which is
       only right on the bright floors it was tuned against: on the rail platform the "shadow" came out at (68,70,75)
       against a floor near 40, so the character's contact shadow rendered as a pale grey plank lying across his legs.
       Darkness now scales the blend alpha and the colour stays near black, so whatever the floor is, the shadow is
       darker than it. Measured on the frame before: the plank was the shadow, not a prop. */
    /* THE BLEND IS NOT "MIX TOWARD col". At (26,27,32) with alpha 97 the platform under the cast came out pure black --
       measured minimum luma 0 in the patch -- so writing a near-black colour and trusting alpha to dilute it does not work
       in this rasteriser. The colour is set near the floor's own level instead, and the alpha does the rest. */
    /* ALPHA IS IGNORED ON THIS PATH -- verified twice: (26,27,32) with alpha 97 rendered pure black, and (74,80,98) with
       the same alpha rendered the floor exactly, i.e. the triangle is written opaque either way. So the shadow IS its
       colour, and the colour has to sit just below the surface it falls on: the rail platform reads 77, a contact shadow
       belongs around 55-60. Alpha is kept in the call because the call site is shared. */
    /* MASK + MULTIPLY (the fixed colour above brightened any floor darker than
       (52,56,68) -- measured 18 -> 52 in the suite): rasterise the silhouette
       into a mask, then scale the existing pixels down. A shadow darkens what
       is under it, whatever the floor. */
    /* Thread-local grow-only mask scratch (was calloc+free of the whole frame, twice per frame). */
    static _Thread_local unsigned char *s_mask;
    static _Thread_local size_t s_mask_cap;
    if ((size_t)f->w * (size_t)f->h > s_mask_cap) {
        unsigned char *nm = (unsigned char *)realloc(s_mask, (size_t)f->w * (size_t)f->h);
        if (!nm) return -1;
        s_mask = nm;
        s_mask_cap = (size_t)f->w * (size_t)f->h;
    }
    unsigned char *mask = s_mask;
    memset(mask, 0, (size_t)f->w * (size_t)f->h);
    int drawn = 0;
    int bx0 = f->w, by0 = band_y1(f), bx1 = -1, by1 = -1;   /* union of drawn quads, for the multiply loop below */
    for (int i = 0; i < m->n; ++i) {
        V3 p[4];
        for (int k = 0; k < 4; ++k) {
            V3 w = m4_point(xf, (*mesh_at(m, i)).v[k]);
            /* A PROJECTION IS NOT A LONG SHADOW. Below a grazing angle 1/ly blows the silhouette out to many times the
               object's height: at ly = 0.22 the character's shadow came out four and a half times his own height and
               rendered as a black puddle lying across his hips. The stretch is clamped to two metres, which keeps the
               shadow reading as contact and lets the shadow MAP own anything longer. */
            float t = (plane_y - w.y) / ly;
            if (t < -2.0f) t = -2.0f;
            if (t > 2.0f) t = 2.0f;
            p[k] = v3(w.x + light_dir.x * t, plane_y, w.z + light_dir.z * t);
            /* lift toward the light a hair so the silhouette wins the depth test against its own floor */
            p[k].y += 1e-3f;
        }
        if (getenv("WU_PLANAR_DEBUG") && i < 2) {
            float sx, sy, sz;
            cam_project(cam, cam_view(cam, p[0]), &sx, &sy, &sz);
            fprintf(stderr, "planar tri %d: world y %.3f screen (%.0f,%.0f) viewz %.2f plane_y %.3f\n", i, p[0].y, sx, sy, sz, plane_y);
        }
        /* fill the projected quad into the mask (two triangles, barycentric) */
        for (int tri = 0; tri < 2; ++tri) {
            V3 A = p[0], B = p[tri ? 2 : 1], C = p[tri ? 3 : 2];
            float ax, ay, az2, bx, by, bz2, cx, cy, cz2;
            cam_project(cam, cam_view(cam, A), &ax, &ay, &az2);
            cam_project(cam, cam_view(cam, B), &bx, &by, &bz2);
            cam_project(cam, cam_view(cam, C), &cx, &cy, &cz2);
            float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
            if (fabsf(area) < 1e-7f) continue;
            int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
            int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
            if (x0 < 0) x0 = 0;
            if (y0 < band_y0(f)) y0 = band_y0(f);
            if (x1 > f->w - 1) x1 = f->w - 1;
            if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
            if (y0 > y1 || x0 > x1) continue;
            if (x0 < bx0) bx0 = x0;
            if (x1 > bx1) bx1 = x1;
            if (y0 < by0) by0 = y0;
            if (y1 > by1) by1 = y1;
            float inv = 1.0f / area;
            for (int yy = y0; yy <= y1; ++yy) {
                /* Per-row span restriction (same argument as tex_tri, item 42): the row's true
                   interval from edge intersections in double, widened 1px, is a superset of every
                   pixel whose barycentric weights could pass -- identical mask writes. */
                double py = (double)yy + 0.5, lo = SHADOW_SPAN_INF, hi = -SHADOW_SPAN_INF;
                const double exx[3] = { ax, bx, cx }, eyy[3] = { ay, by, cy };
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
                /* The mask test tolerates -SHADOW_MASK_EPS of barycentric area outside each edge, i.e.
                   ~eps x altitude pixels: the 1px widening must grow with triangle size to stay a superset. */
                int marg = 1 + (int)(SHADOW_MASK_EPS * (double)((x1 - x0) > (y1 - y0) ? (x1 - x0) : (y1 - y0)));
                int sx0 = (int)floor(lo) - marg, sx1 = (int)ceil(hi) + marg;
                if (sx0 < x0) sx0 = x0;
                if (sx1 > x1) sx1 = x1;
                for (int xx = sx0; xx <= sx1; ++xx) {
                    float px = (float)xx + 0.5f, pyf = (float)yy + 0.5f;
                    float w0 = ((bx - px) * (cy - pyf) - (cx - px) * (by - pyf)) * inv;
                    float w1 = ((cx - px) * (ay - pyf) - (ax - px) * (cy - pyf)) * inv;
                    float w2 = ((ax - px) * (by - pyf) - (bx - px) * (ay - pyf)) * inv;
                    if (w0 >= -SHADOW_MASK_EPS && w1 >= -SHADOW_MASK_EPS && w2 >= -SHADOW_MASK_EPS) mask[yy * f->w + xx] = 1;
                }
            }
        }
        drawn++;
    }
    if (bx1 >= 0) {
        const float keep = 1.0f - SHADOW_DARKEN * d;
        const float rnd = SHADOW_ROUND;
        const int y_lo = by0, y_hi = by1 + 1;
        for (int yy = y_lo; yy < y_hi; ++yy)
            for (int xx = bx0; xx <= bx1; ++xx) {
                size_t i = (size_t)yy * (size_t)f->w + (size_t)xx;
                if (!mask[i]) continue;
                /* FLOOR ONLY: the projected pool assumes flat ground under the actor; where the
                   projection crosses a wall (a ledge seat, a rising floor), the mask would stripe
                   vertical surfaces that were never under the shadow. The G-buffer normal says
                   which surfaces are floor: up-facing only. */
                if (f->gnrm && wu_f16_decode(f->gnrm[i * SHADOW_NY_STRIDE + 1]) < SHADOW_FLOOR_NY) continue;
                f->rgb[i * 3]     = (uint8_t)(f->rgb[i * 3] * keep + rnd);
                f->rgb[i * 3 + 1] = (uint8_t)(f->rgb[i * 3 + 1] * keep + rnd);
                f->rgb[i * 3 + 2] = (uint8_t)(f->rgb[i * 3 + 2] * keep + rnd);
            }
    }
    /* mask scratch reused: no free (bottom bracket is the bx1>=0 block above) */
    return drawn;
}
