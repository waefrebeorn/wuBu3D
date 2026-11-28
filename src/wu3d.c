/* wu3d.c — the whole engine, one C11 translation unit, no Python in the runtime.

SLERM: this is not a port of the Python layer, it is the engine written again as C, because the Python
layer was the wrong shape. Scene graph, animation, game rules, fixed-step tick, modelling primitives,
camera, near-plane clipper, tiled rasteriser and shader all live here. The only thing outside is
ffmpeg converting the PPM this program writes into a PNG.

    gcc -O3 -march=native -std=c11 -o wu3d wu3d.c -lm
    ./wu3d            # runs the test suite and writes /tmp/wu3d.ppm
    ./wu3d --no-test  # render only

Every test prints PASS or FAIL and the program exits non-zero if anything failed. A feature with no
assertion behind it is not in this file.
*/

/* -std=c11 hides POSIX by default, which makes clock_gettime an implicit declaration */
#define _POSIX_C_SOURCE 200809L

#include <math.h>
#include <stdint.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PI 3.14159265358979f
#define TAU 6.28318530717959f

/* ---------------------------------------------------------------- test plumbing */

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, fmt, ...)                                                  \
    do {                                                                       \
        if (cond) { g_pass++; printf("PASS  " fmt "\n", ##__VA_ARGS__); }      \
        else { g_fail++; printf("FAIL  " fmt "   [%s:%d]\n", ##__VA_ARGS__, __FILE__, __LINE__); } \
    } while (0)

/* ---------------------------------------------------------------- math */

typedef struct { float x, y, z; } V3;
static inline V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static inline float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 vcross(V3 a, V3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float vlen(V3 a) { return sqrtf(vdot(a, a)); }
static inline V3 vnorm(V3 a)
{
    float l = vlen(a);
    return l > 1e-9f ? vmul(a, 1.0f / l) : v3(0, 1, 0);
}
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* 4x4 row-major. m[row*4+col]. */
typedef struct { float m[16]; } M4;

static M4 m4_identity(void)
{
    M4 r = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    return r;
}

static M4 m4_mul(M4 a, M4 b)
{
    M4 r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[i * 4 + k] * b.m[k * 4 + j];
            r.m[i * 4 + j] = s;
        }
    return r;
}

static M4 m4_trs(V3 pos, float rot_y, float scale)
{
    float c = cosf(rot_y), s = sinf(rot_y);
    M4 r = m4_identity();
    r.m[0] = c * scale;  r.m[2] = s * scale;
    r.m[8] = -s * scale; r.m[10] = c * scale;
    r.m[5] = scale;
    r.m[3] = pos.x; r.m[7] = pos.y; r.m[11] = pos.z;
    return r;
}

static V3 m4_point(M4 m, V3 p)
{
    return v3(m.m[0] * p.x + m.m[1] * p.y + m.m[2] * p.z + m.m[3],
              m.m[4] * p.x + m.m[5] * p.y + m.m[6] * p.z + m.m[7],
              m.m[8] * p.x + m.m[9] * p.y + m.m[10] * p.z + m.m[11]);
}

static V3 m4_dir(M4 m, V3 p)
{
    return v3(m.m[0] * p.x + m.m[1] * p.y + m.m[2] * p.z,
              m.m[4] * p.x + m.m[5] * p.y + m.m[6] * p.z,
              m.m[8] * p.x + m.m[9] * p.y + m.m[10] * p.z);
}

/* ---------------------------------------------------------------- mesh */

typedef struct {
    V3 v[4];
    V3 n;
    uint8_t col[3];
} Quad;

typedef struct {
    Quad *q;
    int n, cap;
} Mesh;

static void mesh_init(Mesh *m) { m->q = NULL; m->n = 0; m->cap = 0; }
static void mesh_free(Mesh *m) { free(m->q); m->q = NULL; m->n = m->cap = 0; }

static void mesh_push(Mesh *m, Quad q)
{
    if (m->n == m->cap) {
        m->cap = m->cap ? m->cap * 2 : 64;
        m->q = (Quad *)realloc(m->q, (size_t)m->cap * sizeof(Quad));
        if (!m->q) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    m->q[m->n++] = q;
}

static Quad quad_make(V3 a, V3 b, V3 c, V3 d, V3 n, uint8_t r, uint8_t g, uint8_t bl)
{
    Quad q;
    q.v[0] = a; q.v[1] = b; q.v[2] = c; q.v[3] = d;
    q.n = n;
    q.col[0] = r; q.col[1] = g; q.col[2] = bl;
    return q;
}

/* ---- primitives: each one is checked against its own defining equation in the test suite ---- */

static void mk_box(Mesh *m, V3 c, V3 half, uint8_t r, uint8_t g, uint8_t b)
{
    V3 p[8];
    for (int i = 0; i < 8; ++i) {
        p[i].x = c.x + ((i & 1) ? half.x : -half.x);
        p[i].y = c.y + ((i & 2) ? half.y : -half.y);
        p[i].z = c.z + ((i & 4) ? half.z : -half.z);
    }
    static const int f[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1},
                                {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    static const V3 nn[6] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    for (int i = 0; i < 6; ++i)
        mesh_push(m, quad_make(p[f[i][0]], p[f[i][1]], p[f[i][2]], p[f[i][3]], nn[i], r, g, b));
}

static void mk_sphere(Mesh *m, V3 c, float rad, int seg, int rings,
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
static void mk_capsule(Mesh *m, V3 c, float rad, float half_h, int seg, int rings,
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

static void mk_cone(Mesh *m, V3 c, float rb, float rt, float half_h, int seg,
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
static void mk_torus(Mesh *m, V3 c, float R, float r, int seg, int tube,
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
static void mk_lathe(Mesh *m, V3 c, const float *prof, int pn, int seg,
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

/* ---------------------------------------------------------------- scene graph */

typedef struct Node Node;
struct Node {
    char name[32];
    V3 pos;
    float rot_y, scale;
    Mesh mesh;              /* owned */
    int has_mesh;
    int visible;
    int two_sided;          /* cards, leaves, decals, backdrops: drawn from both faces */
    int unlit;              /* face decals, signs: painted, not lit */
    M4 world;
    Node *parent, *child, *sibling;
    Node *last;             /* tail of the child list, so appending is O(1) instead of O(n) */
};

static Node *node_new(const char *name, V3 pos)
{
    Node *n = (Node *)calloc(1, sizeof(Node));
    if (!n) { fprintf(stderr, "oom\n"); exit(1); }
    snprintf(n->name, sizeof(n->name), "%s", name);
    n->pos = pos;
    n->scale = 1.0f;
    n->visible = 1;
    n->world = m4_identity();
    mesh_init(&n->mesh);
    return n;
}

/* append, not prepend: a scene graph should visit children in the order they were declared, because
   layout, draw order and script expectations all read that order. Prepending silently reversed every
   panel (3 stacked children arranged 1.45 / 0.85 / 0.25) and made the layout test the thing that
   noticed. */
static void node_add(Node *parent, Node *child)
{
    child->parent = parent;
    child->sibling = NULL;
    if (!parent->child) { parent->child = parent->last = child; return; }
    if (!parent->last) {                       /* tail unknown (a child was detached): find it once */
        Node *k = parent->child;
        while (k->sibling) k = k->sibling;
        parent->last = k;
    }
    parent->last->sibling = child;
    parent->last = child;
}

/* Unlink a child from its parent, repairing the parent's append tail. Leaving last pointing at a
   detached node is a delayed bug: the next node_add(parent, x) follows the stale tail and links x into
   the subtree the node moved TO, so a root child silently disappears. That is exactly how the host's
   layout script lost p3: prim p1..p3, parent two of them, and the third never reached the root. */
static void node_detach(Node *c)
{
    if (!c || !c->parent) return;
    Node *p = c->parent;
    Node **pp = &p->child, *prev = NULL;
    while (*pp && *pp != c) { prev = *pp; pp = &(*pp)->sibling; }
    if (*pp != c) return;
    *pp = c->sibling;
    if (p->last == c) p->last = prev;      /* only the tail needs repairing; a middle hole does not */
    c->parent = NULL;
    c->sibling = NULL;
}

static void node_update(Node *n, M4 parent_world)
{
    M4 local = m4_trs(n->pos, n->rot_y, n->scale);
    n->world = m4_mul(parent_world, local);
    for (Node *c = n->child; c; c = c->sibling) node_update(c, n->world);
}

static void node_free(Node *n)
{
    /* stash `next` BEFORE freeing: reading c->sibling after node_free(c) is a use-after-free, and it
       segfaults on the first teardown rather than on the first render, which is why it shows up late */
    Node *c = n->child;
    while (c) {
        Node *next = c->sibling;
        node_free(c);
        c = next;
    }
    mesh_free(&n->mesh);
    free(n);
}

typedef struct {
    Node *root;
    int count;
} Scene;

static void scene_update(Scene *s)
{
    if (s->root) node_update(s->root, m4_identity());
}

static Node *node_find(Node *n, const char *name)
{
    if (!n) return NULL;
    if (strcmp(n->name, name) == 0) return n;
    for (Node *c = n->child; c; c = c->sibling) {
        Node *r = node_find(c, name);
        if (r) return r;
    }
    return NULL;
}

/* ---------------------------------------------------------------- layout (.WET model) */

/* .WET is two-pass: a panel asks each child how big it wants to be, then arranges them inside the
   space it was given. That is the WPF/FrameworkElement model, and it is the difference between a scene
   that survives a resize and a pile of hand-placed coordinates. This is the 3D equivalent: measure
   gives every child a height, arrange stacks them along an axis with a gap and an alignment. */

typedef struct {
    float w, h, d;          /* desired size from measure */
} Desired;

typedef struct {
    float gap;
    int axis;               /* 0 = x, 1 = y, 2 = z */
    int align;              /* 0 = start, 1 = centre, 2 = end (across the axis) */
    float extent;           /* the space the panel was given; 0 = grow to fit */
} Panel;

static int node_child_count(Node *n)
{
    int c = 0;
    for (Node *k = n->child; k; k = k->sibling) c++;
    return c;
}

/* measure: a leaf reports its own bounds; a panel reports the sum of its children plus gaps */
static Desired measure(Node *n, Panel p)
{
    Desired d = {0.0f, 0.0f, 0.0f};
    if (!n->child) {
        float s = n->scale;
        d.w = d.h = d.d = s;
        return d;
    }
    int k = node_child_count(n);
    float total = 0.0f, biggest = 0.0f;
    for (Node *c = n->child; c; c = c->sibling) {
        Desired cd = measure(c, p);
        float sz = p.axis == 0 ? cd.w : (p.axis == 1 ? cd.h : cd.d);
        total += sz;
        float across = p.axis == 0 ? cd.h : cd.w;
        if (across > biggest) biggest = across;
    }
    total += p.gap * (float)(k - 1 > 0 ? k - 1 : 0);
    switch (p.axis) {
        case 0: d.w = total; d.h = biggest; d.d = biggest; break;
        case 1: d.h = total; d.w = biggest; d.d = biggest; break;
        default: d.d = total; d.w = biggest; d.h = biggest; break;
    }
    return d;
}

/* arrange: place every child inside the panel's own coordinates. Sizes come from measure, so this is
   deterministic: the same tree always produces the same offsets. */
static void arrange(Node *n, Panel p, float origin[3])
{
    int k = node_child_count(n);
    if (!k) return;
    Desired d = measure(n, p);
    float span = p.axis == 0 ? d.w : (p.axis == 1 ? d.h : d.d);
    float start = origin[p.axis];
    if (p.extent > 0.0f) {
        if (p.align == 1) start += (p.extent - span) * 0.5f;
        else if (p.align == 2) start += p.extent - span;
    }
    float cursor = start;
    for (Node *c = n->child; c; c = c->sibling) {
        Desired cd = measure(c, p);
        float sz = p.axis == 0 ? cd.w : (p.axis == 1 ? cd.h : cd.d);
        float pos[3] = {origin[0], origin[1], origin[2]};
        pos[p.axis] = cursor + sz * 0.5f;      /* node origin is its centre */
        c->pos = v3(pos[0], pos[1], pos[2]);
        arrange(c, p, pos);
        cursor += sz + p.gap;
    }
}

/* ---------------------------------------------------------------- animation */

#define MAX_KEYS 16
#define MAX_CH 4

typedef struct {
    const char *channel;        /* "y", "rot_y", "x", "scale" */
    int nkeys;
    float t[MAX_KEYS];
    float v[MAX_KEYS];
} Channel;

typedef struct {
    const char *name;
    float length;
    int loop;
    int nch;
    Channel ch[MAX_CH];
    int nev;
    float ev_t[8];
    char ev_name[8][24];
} Clip;

static float clip_sample_ch(const Channel *ch, float t)
{
    if (ch->nkeys == 0) return 0.0f;
    if (t <= ch->t[0]) return ch->v[0];
    if (t >= ch->t[ch->nkeys - 1]) return ch->v[ch->nkeys - 1];
    for (int i = 0; i < ch->nkeys - 1; ++i) {
        if (t >= ch->t[i] && t <= ch->t[i + 1]) {
            float u = (t - ch->t[i]) / (ch->t[i + 1] - ch->t[i] + 1e-9f);
            return ch->v[i] + (ch->v[i + 1] - ch->v[i]) * u;
        }
    }
    return ch->v[ch->nkeys - 1];
}

static float clip_channel(const Clip *c, const char *name, float time)
{
    float t = time;
    if (c->loop && c->length > 0.0f) t = fmodf(time, c->length);
    for (int i = 0; i < c->nch; ++i)
        if (strcmp(c->ch[i].channel, name) == 0) return clip_sample_ch(&c->ch[i], t);
    return 0.0f;
}

/* events by ABSOLUTE time: a looping clip fires each marker once per pass with no bookkeeping */
static int clip_events(const Clip *c, float t0, float t1, const char *out[8])
{
    int n = 0;
    if (c->length <= 0.0f || t1 <= t0) return 0;
    int k0 = (int)floorf(t0 / c->length), k1 = (int)floorf(t1 / c->length);
    for (int e = 0; e < c->nev; ++e)
        for (int k = k0; k <= k1; ++k) {
            float at = (float)k * c->length + c->ev_t[e];
            if (at > t0 && at <= t1 && n < 8) out[n++] = c->ev_name[e];
        }
    return n;
}

typedef struct {
    const Clip *clip, *prev;
    float time, prev_time;
    float blend_left, blend_total;
    float add_weight;
    const Clip *additive;
} Animator;

static void anim_init(Animator *a, const Clip *clip)
{
    memset(a, 0, sizeof(*a));
    a->clip = clip;
}

static void anim_play(Animator *a, const Clip *clip, float fade)
{
    if (clip == a->clip) return;
    a->prev = a->clip;
    a->prev_time = a->time;
    a->clip = clip;
    a->time = 0.0f;
    a->blend_left = a->blend_total = fade > 0.0f ? fade : 0.0f;
}

/* returns the blended value of one channel, so the caller applies it to whatever it drives */
static float anim_tick(Animator *a, const char *channel, float dt)
{
    if (!a->clip) return 0.0f;
    a->time += dt;
    float v = clip_channel(a->clip, channel, a->time);
    if (a->prev && a->blend_left > 0.0f && a->blend_total > 0.0f) {
        a->blend_left -= dt;
        if (a->blend_left < 0.0f) a->blend_left = 0.0f;
        a->prev_time += dt;
        float w = a->blend_left / a->blend_total;
        v = v * (1.0f - w) + clip_channel(a->prev, channel, a->prev_time) * w;
    } else if (a->blend_left <= 0.0f) {
        a->prev = NULL;
    }
    if (a->additive && a->add_weight > 0.0f)
        v += clip_channel(a->additive, channel, a->time) * a->add_weight;
    return v;
}

/* ---------------------------------------------------------------- cartoon animation */

/* Easing. Every cartoon engine needs anticipation and settle, and a linear lerp between poses is the
   single most common reason student animation reads as stiff. Each curve is checked for the two
   properties that define it: f(0)=0, f(1)=1, plus whatever makes it distinct. */
typedef enum {
    EASE_LINEAR = 0, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE
} EaseKind;

static float ease(float t, int kind)
{
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    switch (kind) {
    case EASE_IN: return t * t * t;
    case EASE_OUT: { float u = 1.0f - t; return 1.0f - u * u * u; }
    case EASE_INOUT:
        return t < 0.5f ? 4.0f * t * t * t : 1.0f - powf(-2.0f * t + 2.0f, 3.0f) * 0.5f;
    case EASE_BACK: {
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    case EASE_ELASTIC: {
        const float c4 = TAU / 3.0f;
        return powf(2.0f, -10.0f * t) * sinf((t * 10.0f - 0.75f) * c4) + 1.0f;
    }
    case EASE_BOUNCE: {
        const float n1 = 7.5625f, d1 = 2.75f;
        float x = t;
        if (x < 1.0f / d1) return n1 * x * x;
        if (x < 2.0f / d1) { x -= 1.5f / d1; return n1 * x * x + 0.75f; }
        if (x < 2.5f / d1) { x -= 2.25f / d1; return n1 * x * x + 0.9375f; }
        x -= 2.625f / d1;
        return n1 * x * x + 0.984375f;
    }
    default: return t;
    }
}

/* Animation on twos, threes, or any hold: cartoons do not move every frame. Quantising the clock is
   the whole difference between "3D render" and "hand-animated", and it belongs in the engine because
   every clip, rig and effect must agree on the same pose. */
static float hold_time(float t, float fps, int hold)
{
    if (hold <= 1) return t;
    float frame = t * fps;
    float q = floorf(frame / (float)hold) * (float)hold;
    return q / fps;
}

/* Squash and stretch, volume preserving: stretch along the motion axis, narrow across it by 1/sqrt.
   Volume is sx*sx*sy, so the invariant is exact rather than eyeballed. */
typedef struct { float sx, sy; } Squash;

static Squash squash_stretch(float speed, float k)
{
    float sy = 1.0f + k * fabsf(speed);
    if (sy < 0.05f) sy = 0.05f;
    Squash s;
    s.sy = sy;
    s.sx = 1.0f / sqrtf(sy);        /* sx*sx*sy == 1 */
    return s;
}

/* Follow-through: a damped spring is what makes hair, ears, tails and cloth trails arrive late.
   Overdamped reads dead, critically damped reads mechanical, so this is deliberately underdamped. */
typedef struct { float x, v, target, stiff, damp; } Spring;

static void spring_step(Spring *s, float dt)
{
    float a = -s->stiff * (s->x - s->target) - s->damp * s->v;
    s->v += a * dt;
    s->x += s->v * dt;
}

/* two-bone IK in the plane: the limb reaches the target when it can, and points at it when it cannot
   (a cartoon limb that stretches to infinity when the target runs away is a bug, not a style). */
typedef struct { float x, y; } V2f;

static V2f ik2(V2f root, V2f target, float l1, float l2, int bend, V2f *elbow_out)
{
    float dx = target.x - root.x, dy = target.y - root.y;
    float d = sqrtf(dx * dx + dy * dy);
    float dmax = l1 + l2, dmin = fabsf(l1 - l2);
    if (d < 1e-6f) d = 1e-6f;
    float dcl = d < dmin ? dmin : (d > dmax ? dmax : d);
    /* law of cosines for the shoulder angle */
    float cosA = (l1 * l1 + dcl * dcl - l2 * l2) / (2.0f * l1 * dcl);
    cosA = clampf(cosA, -1.0f, 1.0f);
    float ang = atan2f(dy, dx) + (float)bend * acosf(cosA);
    V2f elbow = {root.x + l1 * cosf(ang), root.y + l1 * sinf(ang)};
    if (elbow_out) *elbow_out = elbow;
    /* the end effector is placed along the (possibly clamped) direction */
    float ux = dx / d, uy = dy / d;
    V2f end = {root.x + ux * dcl, root.y + uy * dcl};
    return end;
}

/* Line boil: hand-inked drawings wobble because no two are traced identically. Deterministic per
   (frame, seed) so a re-render reproduces the film exactly. */
static uint32_t hash_u32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static V3 boil_offset(uint32_t frame, uint32_t seed, float amp)
{
    uint32_t a = hash_u32(frame * 1973u + seed), b = hash_u32(a), c = hash_u32(b);
    float fx = (float)(a & 0xffff) / 65535.0f * 2.0f - 1.0f;
    float fy = (float)(b & 0xffff) / 65535.0f * 2.0f - 1.0f;
    float fr = (float)(c & 0xffff) / 65535.0f * 2.0f - 1.0f;
    return v3(fx * amp, fy * amp, fr * amp * 0.15f);
}

/* ---------------------------------------------------------------- game logic */

struct Engine;                       /* forward: guards and rules take a pointer to it */

typedef int (*CondFn)(struct Engine *e, void *user);
typedef void (*ActFn)(struct Engine *e, void *user);

typedef struct {
    const char *name;
    CondFn when;
    ActFn then;
    void *user;
    int fire_once;
    int was, fires;
} Rule;

typedef struct {
    float left, period;
    ActFn action;
    void *user;
    int repeat, done;
} Timer;

typedef struct StateMachine StateMachine;
typedef int (*GuardFn)(StateMachine *m, struct Engine *e);
typedef void (*HookFn)(StateMachine *m);

struct StateMachine {
    const char *state;
    int ntrans;
    struct { const char *from, *to; GuardFn guard; } tr[8];
    HookFn enter, exit;
    float t;
    int transitions;
};

typedef struct Engine {
    Scene *scene;
    float dt, t;
    long frames;
    float acc;
    Rule rules[16];
    int nrules;
    Timer timers[16];
    int ntimers;
    StateMachine *sm[4];
    int nsm;
} Engine;

static void eng_init(Engine *e, Scene *s, float fps)
{
    memset(e, 0, sizeof(*e));
    e->scene = s;
    e->dt = 1.0f / fps;
}

static void eng_rule(Engine *e, const char *name, CondFn when, ActFn then, void *user, int once)
{
    Rule *r = &e->rules[e->nrules++];
    r->name = name; r->when = when; r->then = then; r->user = user; r->fire_once = once;
}

static void eng_timer(Engine *e, float secs, ActFn act, void *user, int repeat)
{
    Timer *t = &e->timers[e->ntimers++];
    t->left = t->period = secs; t->action = act; t->user = user; t->repeat = repeat;
}

static void eng_machine(Engine *e, StateMachine *m) { e->sm[e->nsm++] = m; }

static void sm_transition(StateMachine *m, Engine *e)
{
    for (int i = 0; i < m->ntrans; ++i) {
        if (strcmp(m->tr[i].from, m->state) != 0 && strcmp(m->tr[i].from, "*") != 0) continue;
        if (m->tr[i].guard && m->tr[i].guard(m, e)) {
            if (m->exit) m->exit(m);
            m->state = m->tr[i].to;
            m->t = 0.0f;
            m->transitions++;
            if (m->enter) m->enter(m);
            break;                       /* one transition per tick, always */
        }
    }
    m->t += e->dt;
}

static void eng_tick(Engine *e)
{
    for (int i = 0; i < e->nrules; ++i) {
        Rule *r = &e->rules[i];
        int now = r->when ? r->when(e, r->user) : 0;
        if (now && (!r->was || !r->fire_once)) {
            if (r->then) r->then(e, r->user);
            r->fires++;
        }
        r->was = now;
    }
    for (int i = 0; i < e->ntimers; ++i) {
        Timer *t = &e->timers[i];
        if (t->done) continue;
        t->left -= e->dt;
        if (t->left <= 0.0f) {
            if (t->action) t->action(e, t->user);
            if (t->repeat) t->left += t->period; else t->done = 1;
        }
    }
    for (int i = 0; i < e->nsm; ++i) sm_transition(e->sm[i], e);
    scene_update(e->scene);
    e->t += e->dt;
    e->frames++;
}

/* wall time -> whole fixed steps, with a backlog cap so a hitch cannot spiral */
static int eng_advance(Engine *e, float wall_dt, int max_steps)
{
    e->acc += wall_dt;
    int n = 0;
    while (e->acc >= e->dt && n < max_steps) { eng_tick(e); e->acc -= e->dt; n++; }
    if (e->acc > e->dt * (float)max_steps) e->acc = 0.0f;
    return n;
}

/* ---------------------------------------------------------------- camera + raster */

typedef struct {
    V3 eye, fwd, right, up;
    float f, cx, cy;
    int w, h;
} Cam;

static Cam cam_make(V3 eye, V3 target, float fov_deg, int w, int h)
{
    Cam c;
    c.eye = eye;
    c.fwd = vnorm(vsub(target, eye));
    /* f x up, never up x f. But when fwd is PARALLEL to the world up — a camera pointed straight down
       or straight up — that cross product is the zero vector, its normalise falls back to (0,1,0), and
       the basis silently collapses: every point projected to the same pixel column. Fall back to a
       different reference axis instead of to a constant. */
    V3 ref = v3(0, 1, 0);
    V3 r = vcross(c.fwd, ref);
    if (vlen(r) < 1e-4f) {
        ref = v3(0, 0, 1);
        r = vcross(c.fwd, ref);
    }
    c.right = vnorm(r);
    c.up = vnorm(vcross(c.right, c.fwd));
    c.f = (float)h * 0.5f / tanf(fov_deg * PI / 180.0f * 0.5f);
    c.cx = (float)w * 0.5f;
    c.cy = (float)h * 0.5f;
    c.w = w; c.h = h;
    return c;
}

static V3 cam_view(Cam *c, V3 p)
{
    V3 d = vsub(p, c->eye);
    return v3(vdot(d, c->right), vdot(d, c->up), vdot(d, c->fwd));
}

static void cam_project(Cam *c, V3 v, float *sx, float *sy, float *z)
{
    *z = v.z;
    float iz = 1.0f / (v.z > 1e-4f ? v.z : 1e-4f);
    *sx = c->cx + v.x * c->f * iz;
    *sy = c->cy - v.y * c->f * iz;
}

typedef struct {
    uint8_t *rgb;
    float *zb;
    float *nbuf;
    int w, h;
    V3 lights[8];
    float lint[8];
    float *smap;
    int ssize;
    float smat[16];
    float stan, sbias;
    /* shadow filter: taps is 1 (hard, one texel) or 9 (3x3 box), pcf_texels is the tap spacing in
       shadow-map texels. Both live on the Frame so the shade pass and the tests read one setting. */
    int pcf;
    float pcf_texels;
    float fogd, fogh;
    V3 fogc;
    /* deferred G-buffer: albedo, normal, world position. Only allocated when deferred is on. */
    uint8_t *alb;
    float *gnrm;
    float *gwp;
    int deferred;
    long fragments;      /* fragments that passed the depth test, for overdraw reporting */
    long tris_drawn, tris_culled;
    /* row band [y0,y1). Threads share the pixel buffers but never touch each other's rows, which is
       why the parallel image is bit-identical to the serial one instead of merely similar. */
    int y0, y1;
} Frame;

static void frame_clear(Frame *f, uint8_t r, uint8_t g, uint8_t b)
{
    int n = f->w * f->h;
    for (int i = 0; i < n; ++i) {
        f->rgb[i * 3] = r; f->rgb[i * 3 + 1] = g; f->rgb[i * 3 + 2] = b;
        f->zb[i] = 1e30f;
        if (f->nbuf) { f->nbuf[i * 3] = 0; f->nbuf[i * 3 + 1] = 0; f->nbuf[i * 3 + 2] = 1; }
    }
}

static inline uint8_t to8(float v) { return (uint8_t)(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v)); }

/* exp(-t) for fog, from a 257-entry table over [0,8]. expf costs ~30 cycles and the shade pass calls
   it twice per pixel; the table costs two loads and a lerp. Error under 1e-4, and because both pipelines
   use this one function the A/B check still demands a bit-identical image. */
static float g_exp_lut[257];
static int g_exp_lut_ready;

static void exp_lut_init(void)
{
    if (g_exp_lut_ready) return;
    for (int i = 0; i <= 256; ++i) g_exp_lut[i] = expf(-(float)i / 32.0f);
    g_exp_lut_ready = 1;
}

static inline float fast_exp_neg(float t)
{
    /* lazy: wu3d's main() initialised this table, but the host has a different main(), so a scene
       rendered through wuapi.c saw an all-zero table and turned every fog term into opaque black.
       A table that only one entry point initialises is a bug with a delay on it. */
    if (!g_exp_lut_ready) exp_lut_init();
    if (t <= 0.0f) return 1.0f;
    if (t >= 8.0f) return g_exp_lut[256];
    float f = t * 32.0f;
    int i = (int)f;
    float u = f - (float)i;
    return g_exp_lut[i] + (g_exp_lut[i + 1] - g_exp_lut[i]) * u;
}

/* a zero-initialised Frame means "the whole image": y1 == 0 is not an empty band, it is an unset one.
   Without this every test that builds a Frame by hand silently renders nothing — which is exactly what
   the raster tests did when the bands went in. */
static inline int band_y0(const Frame *f) { return f->y0 > 0 ? f->y0 : 0; }
static inline int band_y1(const Frame *f) { return f->y1 > 0 ? f->y1 : f->h; }

/* Shadow lookup. One tap is a hard threshold: the nearest texel either passes the depth test or
   fails it, so the silhouette is a stair-stepped binary boundary. 3x3 PCF averages that same test
   over the neighbouring texels, which turns the step into a three-level ramp: the shadow keeps its
   footprint, only the pixels on the silhouette change. taps <= 1 is the old single tap, bit for bit;
   spacing is the tap pitch in texels, 1.0 = the immediate neighbours. */
static inline float shadow_at_taps(Frame *f, V3 p, int taps, float spacing)
{
    if (!f->smap) return 1.0f;
    const float *m = f->smat;
    float x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    float y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    float z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
    if (z <= 0.05f) return 1.0f;
    float su = (x / (z * f->stan) * 0.5f + 0.5f) * f->ssize;
    float sv = (0.5f - y / (z * f->stan) * 0.5f) * f->ssize;
    if (taps <= 1) {
        int ix = (int)su, iy = (int)sv;
        if (ix < 0 || iy < 0 || ix >= f->ssize || iy >= f->ssize) return 1.0f;
        return (f->smap[iy * f->ssize + ix] + f->sbias > z) ? 1.0f : 0.0f;
    }
    /* the receiver depth is the same for every tap; only the stored depth changes */
    int lit = 0, n = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int ix = (int)(su + (float)dx * spacing);
            int iy = (int)(sv + (float)dy * spacing);
            n++;
            /* off the map is lit, matching the single tap's edge behaviour */
            if (ix < 0 || iy < 0 || ix >= f->ssize || iy >= f->ssize) { lit++; continue; }
            if (f->smap[iy * f->ssize + ix] + f->sbias > z) lit++;
        }
    return (float)lit / (float)n;
}

static inline float shadow_at(Frame *f, V3 p) { return shadow_at_taps(f, p, f->pcf, f->pcf_texels); }

/* the lighting model, once, for a surface point. Forward mode calls it per fragment (so overdraw pays
   for it several times); deferred calls it once per visible pixel. Keeping it one function is what makes
   "deferred equals forward" a checkable claim instead of two shaders that drift. */
static inline void shade_pixel(Frame *f, Cam *cam, V3 wp, V3 nrm, const uint8_t col[3], float z,
                               float o[3])
{
    float s = 0.22f;
    for (int l = 0; l < 8; ++l) {
        float inten = f->lint[l];
        if (inten <= 0.0f) continue;
        V3 d = vsub(f->lights[l], wp);
        float d2 = vdot(d, d);
        float dist = sqrtf(d2);
        float ndl = vdot(nrm, d) / (dist + 1e-6f);
        if (ndl <= 0.0f) continue;
        s += ndl * inten / (1.0f + d2);
    }
    s *= 0.35f + 0.65f * shadow_at(f, wp);
    V3 vd = vsub(cam->eye, wp);
    /* measured: the bit-trick rsqrt with two Newton steps is SLOWER than a pipelined sqrtss on this CPU
       (lighting 8.83 -> 12.73 ms), so the reciprocal stays hardware. Leave the note, not the code. */
    V3 ev = vmul(vd, 1.0f / sqrtf(vdot(vd, vd) + 1e-9f));
    float rim = 1.0f - fabsf(vdot(nrm, ev));
    rim = rim * rim * rim * 0.18f;
    float r = col[0] * s + 255.0f * rim;
    float g = col[1] * s + 255.0f * rim;
    float bl = col[2] * s + 255.0f * rim;
    if (f->fogd > 0.0f) {
        float hz = fast_exp_neg(f->fogh * fmaxf(0.0f, wp.y));
        float t = clampf(1.0f - fast_exp_neg(f->fogd * z * hz), 0.0f, 1.0f);
        r = r * (1 - t) + 255.0f * f->fogc.x * t;
        g = g * (1 - t) + 255.0f * f->fogc.y * t;
        bl = bl * (1 - t) + 255.0f * f->fogc.z * t;
    }
    o[0] = r; o[1] = g; o[2] = bl;
}

/* one triangle, perspective-correct, with the barycentric operand order that matters:
   w0 = cross(B-P, C-P) / area. The other order evaluates negative for interior points. */
static void shade_tri_x(Frame *f, Cam *cam, V3 wa, V3 wb, V3 wc, V3 nrm, const uint8_t col[3],
                        int two_sided, int flat)
{
    V3 va = cam_view(cam, wa), vb = cam_view(cam, wb), vc = cam_view(cam, wc);
    if (va.z <= 0.05f && vb.z <= 0.05f && vc.z <= 0.05f) return;
    float ax, ay, bx, by, cx, cy, az, bz, cz;
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx, &cy, &cz);
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;

    /* same backface rule as the deferred path: culling only one of two pipelines makes them
       disagree at silhouettes, which is exactly what the A/B check caught (101 levels on 425 px).
       A two-sided card has no back face to cull — that was a regression the probe caught: a card
       facing away rendered 0 px after culling went in. */
    V3 centroid_f = vmul(vadd(vadd(wa, wb), wc), 1.0f / 3.0f);
    if (!two_sided && vdot(nrm, vsub(cam->eye, centroid_f)) <= 0.0f) return;
    float inv = 1.0f / area;

    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < band_y0(f)) y0 = band_y0(f);
    if (x1 > f->w - 1) x1 = f->w - 1;
    if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
    if (y0 > y1) return;

    float iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float w0 = ((bx - px) * (cy - py) - (cx - px) * (by - py)) * inv;
            float w1 = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) * inv;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
            float iz = w0 * iza + w1 * izb + w2 * izc;
            if (iz <= 0.0f) continue;
            float z = 1.0f / iz;
            int i = y * f->w + x;
            if (z >= f->zb[i]) continue;
            f->zb[i] = z;
            if (f->nbuf) { f->nbuf[i * 3] = nrm.x; f->nbuf[i * 3 + 1] = nrm.y; f->nbuf[i * 3 + 2] = nrm.z; }

            float pw = w0 * iza * z, qw = w1 * izb * z, rw = w2 * izc * z;
            V3 wp = v3(pw * wa.x + qw * wb.x + rw * wc.x, pw * wa.y + qw * wb.y + rw * wc.y,
                       pw * wa.z + qw * wb.z + rw * wc.z);
            if (flat) {                     /* signs and captions: no lighting term at all */
                f->rgb[i * 3] = col[0];
                f->rgb[i * 3 + 1] = col[1];
                f->rgb[i * 3 + 2] = col[2];
                continue;
            }
            float o[3];
            shade_pixel(f, cam, wp, nrm, col, z, o);
            f->rgb[i * 3] = to8(o[0]);
            f->rgb[i * 3 + 1] = to8(o[1]);
            f->rgb[i * 3 + 2] = to8(o[2]);
        }
    }
}

static void shade_tri(Frame *f, Cam *cam, V3 a, V3 b, V3 c, V3 nrm, const uint8_t col[3])
{
    shade_tri_x(f, cam, a, b, c, nrm, col, 0, 0);
}

/* the same rasteriser, writing a G-buffer instead of shaded colour. Deferring the shading is the
   whole point: the scene overdraws ~3.4x, so forward mode evaluates the lighting 3.4 times per visible
   pixel and this evaluates it once. */
static void raster_tri(Frame *f, Cam *cam, V3 wa, V3 wb, V3 wc, V3 nrm, const uint8_t col[3],
                       int two_sided)
{
    V3 va = cam_view(cam, wa), vb = cam_view(cam, wb), vc = cam_view(cam, wc);
    if (va.z <= 0.05f && vb.z <= 0.05f && vc.z <= 0.05f) return;
    float ax, ay, bx, by, cx, cy, az, bz, cz;
    cam_project(cam, va, &ax, &ay, &az);
    cam_project(cam, vb, &bx, &by, &bz);
    cam_project(cam, vc, &cx, &cy, &cz);
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-7f) return;

    /* backface rejection before touching a pixel: the primitives are closed and outward-facing */
    V3 centroid = vmul(vadd(vadd(wa, wb), wc), 1.0f / 3.0f);
    /* every band iterates every triangle, so a per-band increment counts each cull once per thread.
       Only the band that owns row 0 counts; the triangle is still culled by all of them. */
    if (!two_sided && vdot(nrm, vsub(cam->eye, centroid)) <= 0.0f) {
        if (band_y0(f) == 0) f->tris_culled++;
        return;
    }

    float inv = 1.0f / area;
    int gx0 = (int)floorf(fminf(ax, fminf(bx, cx))), gx1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int gy0 = (int)floorf(fminf(ay, fminf(by, cy))), gy1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    /* cull against the IMAGE, not the band: counting a band rejection as a cull made the metric
       multiply by the thread count (27,919 "culls" at 4 threads for 5,799 real ones). A counter that
       changes meaning with the thread count is worse than no counter. */
    if (gx1 < 0 || gy1 < 0 || gx0 > f->w - 1 || gy0 > f->h - 1) { if (band_y0(f) == 0) f->tris_culled++; return; }
    int x0 = gx0 < 0 ? 0 : gx0, x1 = gx1 > f->w - 1 ? f->w - 1 : gx1;
    int y0 = gy0 < 0 ? 0 : gy0, y1 = gy1 > f->h - 1 ? f->h - 1 : gy1;
    if (y0 < band_y0(f)) y0 = band_y0(f);
    if (y1 > band_y1(f) - 1) y1 = band_y1(f) - 1;
    if (x0 > x1 || y0 > y1) return;                    /* outside this band, but on screen */

    float iza = 1.0f / az, izb = 1.0f / bz, izc = 1.0f / cz;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float w0 = ((bx - px) * (cy - py) - (cx - px) * (by - py)) * inv;
            float w1 = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) * inv;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
            float iz = w0 * iza + w1 * izb + w2 * izc;
            if (iz <= 0.0f) continue;
            float z = 1.0f / iz;
            int i = y * f->w + x;
            if (z >= f->zb[i]) continue;
            f->zb[i] = z;
            f->fragments++;
            float pw = w0 * iza * z, qw = w1 * izb * z, rw = w2 * izc * z;
            f->alb[i * 3] = col[0]; f->alb[i * 3 + 1] = col[1]; f->alb[i * 3 + 2] = col[2];
            f->gnrm[i * 3] = nrm.x; f->gnrm[i * 3 + 1] = nrm.y; f->gnrm[i * 3 + 2] = nrm.z;
            f->gwp[i * 3] = pw * wa.x + qw * wb.x + rw * wc.x;
            f->gwp[i * 3 + 1] = pw * wa.y + qw * wb.y + rw * wc.y;
            f->gwp[i * 3 + 2] = pw * wa.z + qw * wb.z + rw * wc.z;
        }
    }
}

/* one lighting evaluation per covered pixel — this is the pass deferred shading buys */
static void shade_pass(Frame *f, Cam *cam)
{
    int start = band_y0(f) * f->w, end = band_y1(f) * f->w;
    for (int i = start; i < end; ++i) {
        if (f->zb[i] >= 1e30f) continue;
        V3 wp = v3(f->gwp[i * 3], f->gwp[i * 3 + 1], f->gwp[i * 3 + 2]);
        V3 nr = v3(f->gnrm[i * 3], f->gnrm[i * 3 + 1], f->gnrm[i * 3 + 2]);
        uint8_t col[3] = {f->alb[i * 3], f->alb[i * 3 + 1], f->alb[i * 3 + 2]};
        float o[3];
        shade_pixel(f, cam, wp, nr, col, f->zb[i], o);
        f->rgb[i * 3] = to8(o[0]);
        f->rgb[i * 3 + 1] = to8(o[1]);
        f->rgb[i * 3 + 2] = to8(o[2]);
    }
}


/* ---------------------------------------------------------------- text in world */

/* A 5x7 bitmap font for A-Z, 0-9, space and a few marks. Stellan's films are built out of readable
   type INSIDE the scene — billboards, price signs, shop fronts — and world-embedded text is also the
   cheapest way to tell a story with no voice-over. Each glyph is 7 rows of 5 bits, high bit leftmost. */
static const uint8_t FONT5X7[40][7] = {
    {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* A */
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, /* B */
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, /* C */
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, /* D */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, /* E */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, /* F */
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, /* G */
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* H */
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* I */
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, /* J */
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, /* K */
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, /* L */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, /* M */
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, /* N */
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* O */
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, /* P */
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, /* Q */
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, /* R */
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, /* S */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, /* T */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* U */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, /* V */
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}, /* W */
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, /* X */
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, /* Y */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, /* Z */
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, /* 0 */
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* 1 */
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, /* 2 */
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, /* 3 */
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, /* 4 */
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, /* 5 */
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, /* 6 */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, /* 7 */
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, /* 8 */
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, /* 9 */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, /* space */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04}, /* . */
    {0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00}, /* : */
    {0x00, 0x04, 0x04, 0x04, 0x04, 0x04, 0x00}, /* ! */
};

static int glyph_index(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '0' && c <= '9') return 26 + (c - '0');
    if (c == ' ') return 36;
    if (c == '.') return 37;
    if (c == ':') return 38;
    if (c == '!') return 39;
    return 36;
}

/* A face on a block head: two eye cards and a mouth card, parented so they travel with the head and
   unlit so they never go dark. This is how the reference films build expression — decals on geometry,
   not a rigged face. `scale` is the head radius; the cards sit just in front of the surface. */
static void node_face(Node *head, float scale, float eye_gap, float mouth_drop)
{
    static int made = 0;
    char nm[32];
    float z = scale * 0.98f, card = scale * 0.16f;

    snprintf(nm, sizeof(nm), "eye_l_%d", made);
    Node *el = node_new(nm, v3(-eye_gap * scale, scale * 0.12f, z));
    el->has_mesh = el->two_sided = el->unlit = 1;
    mesh_push(&el->mesh, quad_make(v3(-card, -card, 0), v3(card, -card, 0), v3(card, card, 0),
                                   v3(-card, card, 0), v3(0, 0, 1), 24, 22, 26));
    node_add(head, el);

    snprintf(nm, sizeof(nm), "eye_r_%d", made);
    Node *er = node_new(nm, v3(eye_gap * scale, scale * 0.12f, z));
    er->has_mesh = er->two_sided = er->unlit = 1;
    mesh_push(&er->mesh, quad_make(v3(-card, -card, 0), v3(card, -card, 0), v3(card, card, 0),
                                   v3(-card, card, 0), v3(0, 0, 1), 24, 22, 26));
    node_add(head, er);

    snprintf(nm, sizeof(nm), "mouth_%d", made);
    Node *mo = node_new(nm, v3(0, -mouth_drop * scale, z));
    mo->has_mesh = mo->two_sided = mo->unlit = 1;
    mesh_push(&mo->mesh, quad_make(v3(-card * 1.6f, -card * 0.35f, 0), v3(card * 1.6f, -card * 0.35f, 0),
                                   v3(card * 1.6f, card * 0.35f, 0), v3(-card * 1.6f, card * 0.35f, 0),
                                   v3(0, 0, 1), 28, 20, 20));
    node_add(head, mo);
    made++;
}

/* text width in world units, for centring a sign */
static float text_width(const char *s, float px)
{
    return (float)strlen(s) * 6.0f * px;
}

/* Every lit font pixel becomes one small quad. `billboard` keeps it facing the camera, which is what a
   shop sign or a caption card in these films does; pass 0 for a sign painted on a wall. */
static int draw_text3d(Frame *f, Cam *cam, const char *s, V3 pos, float px, const uint8_t col[3],
                       int billboard)
{
    V3 right = billboard ? cam->right : v3(1, 0, 0);
    V3 up = billboard ? cam->up : v3(0, 1, 0);
    V3 nrm = billboard ? vmul(cam->fwd, -1.0f) : v3(0, 0, -1);
    float pen = -text_width(s, px) * 0.5f;
    int quads = 0;
    for (const char *c = s; *c; ++c) {
        int gi = glyph_index(*c);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = FONT5X7[gi][row];
            for (int cx = 0; cx < 5; ++cx) {
                if (!(bits & (0x10 >> cx))) continue;
                float x0 = pen + (float)cx * px, y0 = (float)(6 - row) * px;
                V3 o = vadd(pos, vadd(vmul(right, x0), vmul(up, y0)));
                V3 a = o, b = vadd(o, vmul(right, px)), c2 = vadd(o, vadd(vmul(right, px), vmul(up, px))),
                   d = vadd(o, vmul(up, px));
                shade_tri_x(f, cam, a, b, c2, nrm, col, 1, 1);
                shade_tri_x(f, cam, a, c2, d, nrm, col, 1, 1);
                quads += 2;
            }
        }
        pen += 6.0f * px;
    }
    return quads;
}

/* A caption is type that belongs to the FRAME, not the world: fixed screen position, no depth test,
   drawn last. These films put every line of dialogue here. */
static int draw_caption(Frame *f, const char *s, float y_frac, float px, const uint8_t col[3])
{
    if (!f->rgb) return 0;
    float pen = (float)f->w * 0.5f - text_width(s, px) * 0.5f;
    float base = (float)f->h * y_frac;
    int ink = 0;
    for (const char *c = s; *c; ++c) {
        int gi = glyph_index(*c);
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = FONT5X7[gi][row];
            for (int cx = 0; cx < 5; ++cx) {
                if (!(bits & (0x10 >> cx))) continue;
                int x0 = (int)(pen + (float)cx * px), y0 = (int)(base + (float)row * px);
                int x1 = x0 + (int)px, y1 = y0 + (int)px;
                for (int y = y0; y < y1; ++y)
                    for (int x = x0; x < x1; ++x) {
                        if (x < 0 || y < 0 || x >= f->w || y >= f->h) continue;
                        int i = y * f->w + x;
                        f->rgb[i * 3] = col[0];
                        f->rgb[i * 3 + 1] = col[1];
                        f->rgb[i * 3 + 2] = col[2];
                        ink++;
                    }
            }
        }
        pen += 6.0f * px;
    }
    return ink;
}

/* Colour grading: these films change mood by changing the whole image, not by relighting the scene —
   deep blue night, warm sunset, sickly horror pink. One multiply plus a tint, applied last. */
typedef struct { float exposure; V3 tint; } Grade;

static const Grade GRADE_DAY = {1.00f, {1.00f, 1.00f, 1.00f}};
static const Grade GRADE_NIGHT = {0.55f, {0.62f, 0.74f, 1.18f}};
static const Grade GRADE_SUNSET = {0.92f, {1.20f, 0.92f, 0.72f}};
static const Grade GRADE_HORROR = {0.78f, {1.18f, 0.78f, 1.06f}};

static void grade_pass(Frame *f, Grade g)
{
    int n = f->w * f->h;
    for (int i = 0; i < n; ++i) {
        float r = (float)f->rgb[i * 3] * g.exposure * g.tint.x;
        float gg = (float)f->rgb[i * 3 + 1] * g.exposure * g.tint.y;
        float b = (float)f->rgb[i * 3 + 2] * g.exposure * g.tint.z;
        f->rgb[i * 3] = to8(r);
        f->rgb[i * 3 + 1] = to8(gg);
        f->rgb[i * 3 + 2] = to8(b);
    }
}

/* ---------------------------------------------------------------- shadow map */

/* The shadow terms in Frame (smap/smat/stan/sbias) and shadow_at() already existed as a lookup with
   nothing to look at. This builds the map: a camera at the light aimed at the scene, depth rasterised
   into a square buffer. Deliberately one map and one tap first — hard edges are visible and wrong, but
   a missing shadow is worse: without it nothing is grounded. */

static void shadow_raster_tri(Frame *f, V3 a, V3 b, V3 c)
{
    const float *m = f->smat;
    float av[3], bv[3], cv[3];
    V3 vs[3] = {a, b, c};
    for (int k = 0; k < 3; ++k) {
        float *o = k == 0 ? av : (k == 1 ? bv : cv);
        o[0] = m[0] * vs[k].x + m[1] * vs[k].y + m[2] * vs[k].z + m[3];
        o[1] = m[4] * vs[k].x + m[5] * vs[k].y + m[6] * vs[k].z + m[7];
        o[2] = m[8] * vs[k].x + m[9] * vs[k].y + m[10] * vs[k].z + m[11];
    }
    if (av[2] <= 0.05f || bv[2] <= 0.05f || cv[2] <= 0.05f) return;   /* no near clipping in light space */
    float inv = 1.0f / f->stan;
    float ax = (av[0] / av[2] * inv * 0.5f + 0.5f) * f->ssize;
    float ay = (0.5f - av[1] / av[2] * inv * 0.5f) * f->ssize;
    float bx = (bv[0] / bv[2] * inv * 0.5f + 0.5f) * f->ssize;
    float by = (0.5f - bv[1] / bv[2] * inv * 0.5f) * f->ssize;
    float cx = (cv[0] / cv[2] * inv * 0.5f + 0.5f) * f->ssize;
    float cy = (0.5f - cv[1] / cv[2] * inv * 0.5f) * f->ssize;
    float area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
    if (fabsf(area) < 1e-6f) return;
    float ia = 1.0f / area, iza = 1.0f / av[2], izb = 1.0f / bv[2], izc = 1.0f / cv[2];

    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > f->ssize - 1) x1 = f->ssize - 1;
    if (y1 > f->ssize - 1) y1 = f->ssize - 1;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float w0 = ((bx - px) * (cy - py) - (cx - px) * (by - py)) * ia;
            float w1 = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) * ia;
            float w2 = 1.0f - w0 - w1;
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
            float z = 1.0f / (w0 * iza + w1 * izb + w2 * izc);
            int i = y * f->ssize + x;
            if (z < f->smap[i]) f->smap[i] = z;
        }
}

static void shadow_draw(Frame *f, Node *n, M4 parent)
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
static int shadow_build(Frame *f, Scene *s, V3 light, V3 centre, int size, float fov_deg, float bias)
{
    free(f->smap);
    f->ssize = size;
    f->sbias = bias;
    f->stan = tanf(fov_deg * PI / 360.0f);
    f->smap = (float *)malloc((size_t)size * size * sizeof(float));
    if (!f->smap) return 0;
    for (int i = 0; i < size * size; ++i) f->smap[i] = 1e30f;

    V3 fwd = vnorm(vsub(centre, light));
    V3 ref = v3(0, 1, 0);
    V3 r = vcross(fwd, ref);
    if (vlen(r) < 1e-4f) { ref = v3(0, 0, 1); r = vcross(fwd, ref); }
    r = vnorm(r);
    V3 u = vnorm(vcross(r, fwd));
    f->smat[0] = r.x; f->smat[1] = r.y; f->smat[2] = r.z;  f->smat[3] = -vdot(r, light);
    f->smat[4] = u.x; f->smat[5] = u.y; f->smat[6] = u.z;  f->smat[7] = -vdot(u, light);
    f->smat[8] = fwd.x; f->smat[9] = fwd.y; f->smat[10] = fwd.z; f->smat[11] = -vdot(fwd, light);

    shadow_draw(f, s->root, m4_identity());
    int written = 0;
    for (int i = 0; i < size * size; ++i) written += f->smap[i] < 1e30f;
    return written;
}

/* ---------------------------------------------------------------- ink (/outline) pass */

/* A cartoon engine without an outline is a renderer wearing a hat. The G-buffer already holds depth
   and normal, so the ink is a detection problem, not a modelling one: a pixel is ink when a neighbour
   differs in depth (silhouette against the background or a hard step), or in normal (a crease), or is
   part of the background edge where an object ends. Runs once, after shading, over the whole image. */
static int ink_pass(Frame *f, float depth_rel, float normal_cos, float strength)
{
    if (!f->alb || !f->gnrm) return 0;
    int painted = 0;
    const int W = f->w, H = f->h;
    for (int y = 1; y < H - 1; ++y) {
        for (int x = 1; x < W - 1; ++x) {
            int i = y * W + x;
            if (f->zb[i] >= 1e30f) continue;                  /* sky is not ink */
            float z = f->zb[i];
            for (int k = 0; k < 2; ++k) {                     /* right, then down */
                int j = k == 0 ? i + 1 : i + W;
                if (f->zb[j] >= 1e30f) {                      /* silhouette against the background */
                    painted++;
                    goto write;
                }
                float zz = f->zb[j];
                if (fabsf(zz - z) / z > depth_rel) { painted++; goto write; }
                float d = f->gnrm[i * 3] * f->gnrm[j * 3] + f->gnrm[i * 3 + 1] * f->gnrm[j * 3 + 1] +
                          f->gnrm[i * 3 + 2] * f->gnrm[j * 3 + 2];
                if (d < normal_cos) { painted++; goto write; }
            }
            continue;
        write:
            f->rgb[i * 3]     = (uint8_t)(f->rgb[i * 3]     * (1.0f - strength));
            f->rgb[i * 3 + 1] = (uint8_t)(f->rgb[i * 3 + 1] * (1.0f - strength));
            f->rgb[i * 3 + 2] = (uint8_t)(f->rgb[i * 3 + 2] * (1.0f - strength));
        }
    }
    return painted;
}

/* near-plane clipping: a quad whose vertices straddle the camera plane becomes a polygon.
   This is the bug that made every large ground plane disappear: unclipped vertices project to
   tens of thousands of pixels and the triangle covers nothing. */
static int clip_near_poly(Cam *cam, V3 quad[4], V3 out[8])
{
    V3 view[4];
    for (int i = 0; i < 4; ++i) view[i] = cam_view(cam, quad[i]);
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        V3 a = view[i], b = view[(i + 1) % 4];
        int ina = a.z > 0.05f, inb = b.z > 0.05f;
        if (ina) out[n++] = a;
        if (ina != inb) {
            float t = (0.05f - a.z) / (b.z - a.z);
            out[n++] = vadd(a, vmul(vsub(b, a), t));
        }
    }
    /* back to world: these are handed to the projector again */
    for (int i = 0; i < n; ++i) {
        V3 v = out[i];
        out[i] = vadd(cam->eye, vadd(vmul(cam->right, v.x), vadd(vmul(cam->up, v.y), vmul(cam->fwd, v.z))));
    }
    return n;
}

static void draw_mesh(Frame *f, Cam *cam, Mesh *m, M4 world, int two_sided, int unlit)
{
    for (int i = 0; i < m->n; ++i) {
        Quad q = m->q[i];
        V3 w[4];
        for (int k = 0; k < 4; ++k) w[k] = m4_point(world, q.v[k]);
        V3 nrm = vnorm(m4_dir(world, q.n));
        V3 poly[8];
        int np = clip_near_poly(cam, w, poly);
        for (int k = 1; k + 1 < np; ++k)
            shade_tri_x(f, cam, poly[0], poly[k], poly[k + 1], nrm, q.col, two_sided, unlit);
    }
}

static void draw_mesh_deferred(Frame *f, Cam *cam, Mesh *m, M4 world, int two_sided, int unlit)
{
    for (int i = 0; i < m->n; ++i) {
        Quad q = m->q[i];
        V3 w[4];
        for (int k = 0; k < 4; ++k) w[k] = m4_point(world, q.v[k]);
        V3 nrm = vnorm(m4_dir(world, q.n));
        V3 poly[8];
        int np = clip_near_poly(cam, w, poly);
        for (int k = 1; k + 1 < np; ++k)
            raster_tri(f, cam, poly[0], poly[k], poly[k + 1], nrm, q.col, two_sided);
    }
}

/* painted surfaces, after the deferred shading pass: face decals, signs, eyes */
static void draw_unlit_pass(Frame *f, Cam *cam, Node *n)
{
    if (!n) return;
    if (n->visible && n->has_mesh && n->unlit) draw_mesh(f, cam, &n->mesh, n->world, 1, 1);
    for (Node *c = n->child; c; c = c->sibling) draw_unlit_pass(f, cam, c);
}

static void draw_scene(Frame *f, Cam *cam, Node *n)
{
    if (!n) return;
    if (n->visible && n->has_mesh) {
        /* unlit decals skip the G-buffer entirely: the deferred shader would light them, and a painted
           eye that goes dark when the character turns is worse than a few forward triangles. They are
           drawn in a pass AFTER shading, because shade_pass rewrites every covered pixel. */
        if (f->deferred) {
            if (!n->unlit) draw_mesh_deferred(f, cam, &n->mesh, n->world, n->two_sided, 0);
        } else {
            draw_mesh(f, cam, &n->mesh, n->world, n->two_sided, n->unlit);
        }
    }
    for (Node *c = n->child; c; c = c->sibling) draw_scene(f, cam, c);
}

static int write_ppm(const char *path, Frame *f)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * f->h * 3, fp);
    fclose(fp);
    return 0;
}

/* ---------------------------------------------------------------- tests */

static Clip make_walk(void)
{
    Clip c;
    memset(&c, 0, sizeof(c));
    c.name = "walk";
    c.length = 1.0f;
    c.loop = 1;
    c.nch = 1;
    c.ch[0].channel = "y";
    c.ch[0].nkeys = 3;
    c.ch[0].t[0] = 0.0f; c.ch[0].v[0] = 0.0f;
    c.ch[0].t[1] = 0.5f; c.ch[0].v[1] = 0.2f;
    c.ch[0].t[2] = 1.0f; c.ch[0].v[2] = 0.0f;
    c.nev = 2;
    c.ev_t[0] = 0.25f; snprintf(c.ev_name[0], 24, "step");
    c.ev_t[1] = 0.75f; snprintf(c.ev_name[1], 24, "step");
    return c;
}

static int guard_slow(StateMachine *m, Engine *e) { (void)m; return e->t > 0.2f; }
static int guard_later(StateMachine *m, Engine *e) { (void)m; return e->t > 0.5f; }

static int g_trigger;
static int cond_flag;

static int cond_true(Engine *e, void *u) { (void)e; (void)u; return cond_flag; }
static void act_bump(Engine *e, void *u) { (void)e; (void)u; g_trigger++; }

static float run_fixed(int fps, float wall, int hitch_at, long *frames_out)
{
    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("root", v3(0, 0, 0));
    Node *p = node_new("p", v3(0, 0, 0));
    node_add(s.root, p);
    Engine e;
    eng_init(&e, &s, (float)fps);
    eng_rule(&e, "move", cond_true, act_bump, NULL, 0);
    cond_flag = 1;
    g_trigger = 0;
    long n = 0;
    float t = 0.0f;
    while (t < wall) {
        float d = (1.0f / fps) * ((hitch_at >= 0 && n == hitch_at) ? 3.0f : 1.0f);
        n += eng_advance(&e, d, 8);
        t += d;
    }
    *frames_out = (long)n;
    float sim = e.t;
    node_free(s.root);
    return sim;
}

/* declared here because the render driver lives further down the file and the tests use it */
static int frame_alloc(Frame *f, int w, int h, int deferred);
static void frame_release(Frame *f);
static void render_scene_mt(Frame *f, Cam *cam, Scene *s, int nthreads, int shade);

static void test_all(void)
{
    /* FIRST, before any fog is drawn: the table must come up on its own. This is the negative control
       for the defect the probe found (pre-fix it printed 0.000000). */
    CHECK(fabsf(fast_exp_neg(1.0f) - 0.367879f) < 1e-3f,
          "fog: exp table initialises on first use -> %.6f (want 0.367879)", fast_exp_neg(1.0f));

    /* --- scene graph --- */
    {
        Node *torso = node_new("torso", v3(0, 1.0f, 0));
        torso->rot_y = PI * 0.5f;
        Node *arm = node_new("arm", v3(0.5f, 0, 0));
        node_add(torso, arm);
        node_update(torso, m4_identity());
        V3 w = m4_point(arm->world, v3(0, 0, 0));
        CHECK(fabsf(w.x) < 1e-5f && fabsf(w.y - 1.0f) < 1e-5f && fabsf(w.z + 0.5f) < 1e-5f,
              "hierarchy: child composed once -> (%.2f %.2f %.2f) want (0 1 -0.5)", w.x, w.y, w.z);
        node_free(torso);
    }
    {
        Node *hip = node_new("hip", v3(0, 0.5f, 0));
        hip->scale = 2.0f;
        Node *foot = node_new("foot", v3(0, -0.5f, 0));
        node_add(hip, foot);
        node_update(hip, m4_identity());
        V3 w = m4_point(foot->world, v3(0, 0, 0));
        CHECK(fabsf(w.y + 0.5f) < 1e-5f, "hierarchy: scale inherits once -> y %.3f want -0.5", w.y);
        node_free(hip);
    }

    /* detaching must repair the append tail, or the next root append lands inside the moved subtree */
    {
        Node *root = node_new("r", v3(0, 0, 0));
        Node *a = node_new("a", v3(0, 0, 0));
        Node *b = node_new("b", v3(0, 0, 0));
        Node *c = node_new("c", v3(0, 0, 0));
        Node *d = node_new("d", v3(0, 0, 0));
        node_add(root, a); node_add(root, b); node_add(root, c);
        node_detach(c);                        /* the tail leaves */
        node_add(a, c);
        node_add(root, d);                     /* must land after b, at the ROOT, not inside a */
        CHECK(root->child == a && a->sibling == b && b->sibling == d && d->sibling == NULL,
              "hierarchy: detaching the tail keeps appends at the root -> %s after %s",
              b->sibling ? b->sibling->name : "nil", root->child->name);
        CHECK(node_child_count(root) == 3 && node_child_count(a) == 1,
              "hierarchy: detach moves exactly one child -> root %d, a %d",
              node_child_count(root), node_child_count(a));
        /* and the middle case must not clobber the tail either */
        node_detach(b);
        node_add(root, b);
        CHECK(root->child == a && a->sibling == d && d->sibling == b && b->sibling == NULL,
              "hierarchy: detaching a middle child keeps the tail -> %d children",
              node_child_count(root));
        node_free(root);
    }

    /* --- game logic --- */
    {
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("r", v3(0, 0, 0));
        Engine e;
        eng_init(&e, &s, 30.0f);
        g_trigger = 0;
        eng_rule(&e, "door", cond_true, act_bump, NULL, 1);
        for (int i = 0; i < 10; ++i) { cond_flag = i >= 2; eng_tick(&e); }
        CHECK(g_trigger == 1, "logic: rule fires once per true span -> %d", g_trigger);
        cond_flag = 0; eng_tick(&e);
        cond_flag = 1; eng_tick(&e);
        CHECK(g_trigger == 2, "logic: rule re-arms -> %d", g_trigger);
        g_trigger = 0;
        eng_timer(&e, 0.5f, act_bump, NULL, 0);
        for (int i = 0; i < 40; ++i) eng_tick(&e);
        CHECK(g_trigger == 1, "logic: timer fires once -> %d", g_trigger);
        node_free(s.root);
    }

    /* --- state machine --- */
    {
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("r", v3(0, 0, 0));
        Engine e;
        eng_init(&e, &s, 30.0f);
        StateMachine m;
        memset(&m, 0, sizeof(m));
        m.state = "idle";
        m.ntrans = 2;
        m.tr[0].from = "idle"; m.tr[0].to = "run";  m.tr[0].guard = guard_slow;
        m.tr[1].from = "run";  m.tr[1].to = "fall"; m.tr[1].guard = guard_later;
        eng_machine(&e, &m);
        for (int i = 0; i < 30; ++i) eng_tick(&e);
        CHECK(strcmp(m.state, "fall") == 0 && m.transitions == 2,
              "state: two transitions, ends in fall -> %s (%d)", m.state, m.transitions);
        node_free(s.root);
    }

    /* --- animation --- */
    {
        Clip walk = make_walk();
        Animator a;
        anim_init(&a, &walk);
        float y = anim_tick(&a, "y", 0.5f);
        CHECK(fabsf(y - 0.2f) < 1e-4f, "anim: samples its key -> y %.3f", y);

        Clip run = make_walk();
        run.name = "run"; run.length = 0.5f;
        Animator b;
        anim_init(&b, &walk);
        anim_play(&b, &run, 0.3f);
        int f30 = 0;
        while (b.blend_left > 0.0f && f30 < 1000) { anim_tick(&b, "y", 1.0f / 30); f30++; }
        Animator c2;
        anim_init(&c2, &walk);
        anim_play(&c2, &run, 0.3f);
        int f60 = 0;
        while (c2.blend_left > 0.0f && f60 < 1000) { anim_tick(&c2, "y", 1.0f / 60); f60++; }
        /* one step at the coarser rate is the resolution limit: 0.3s at 30fps is 9 steps, and the loop
           exits on the step after the fade reaches zero */
        CHECK(fabsf((float)f30 / 30.0f - (float)f60 / 60.0f) <= 1.0f / 30.0f + 1e-6f,
              "anim: cross-fade is time-based -> %.3fs @30 vs %.3fs @60",
              (float)f30 / 30.0f, (float)f60 / 60.0f);

        const char *ev[8];
        int total = 0;
        for (int k = 0; k < 60; ++k) total += clip_events(&walk, (float)k / 30.0f, (float)(k + 1) / 30.0f, ev);
        CHECK(total == 4, "anim: looped events fire once per pass -> %d over 2 loops", total);
    }

    /* --- fixed step --- */
    {
        long f1, f2, f3;
        float t1 = run_fixed(30, 2.0f, -1, &f1);
        float t2 = run_fixed(60, 2.0f, -1, &f2);
        float t3 = run_fixed(30, 2.0f, 10, &f3);
        CHECK(fabsf(t1 - t2) < 0.05f, "engine: same wall time, same simulated time -> %.3f vs %.3f", t1, t2);
        CHECK(fabsf(t1 - t3) < 0.10f, "engine: a hitch does not teleport -> %.3f vs %.3f", t1, t3);
    }

    /* --- modelling --- */
    {
        Mesh m;
        mesh_init(&m);
        mk_sphere(&m, v3(0, 0, 0), 0.75f, 16, 12, 200, 200, 200);
        float lo = 1e9f, hi = 0.0f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                float r = vlen(m.q[i].v[k]);
                if (r < lo) lo = r;
                if (r > hi) hi = r;
            }
        CHECK(m.n == 16 * 12 && fabsf(lo - 0.75f) < 1e-4f && fabsf(hi - 0.75f) < 1e-4f,
              "model: sphere on radius r -> %d quads, r %.4f..%.4f", m.n, lo, hi);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        mk_capsule(&m, v3(0, 0, 0), 0.4f, 0.9f, 12, 6, 180, 180, 180);
        float top = -1e9f, bot = 1e9f, capmax = 0.0f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = m.q[i].v[k];
                if (p.y > top) top = p.y;
                if (p.y < bot) bot = p.y;
                if (p.y > 0.9f + 0.2f) {
                    float r = sqrtf(p.x * p.x + p.z * p.z);
                    if (r > capmax) capmax = r;
                }
            }
        CHECK(fabsf(top - 1.3f) < 1e-4f && fabsf(bot + 1.3f) < 1e-4f,
              "model: capsule height = 2(hh+r) -> %.3f..%.3f", bot, top);
        CHECK(capmax < 0.3999f, "model: capsule cap is hemispherical -> cap r %.3f", capmax);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        mk_torus(&m, v3(0, 0, 0), 0.9f, 0.25f, 16, 10, 190, 190, 190);
        float err = 0.0f, minrho = 1e9f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = m.q[i].v[k];
                float rho = sqrtf(p.x * p.x + p.z * p.z);
                float e = fabsf((rho - 0.9f) * (rho - 0.9f) + p.y * p.y - 0.0625f);
                if (e > err) err = e;
                if (rho < minrho) minrho = rho;
            }
        CHECK(err < 1e-3f && minrho > 0.64f, "model: torus tube r everywhere -> dev %.1e, hole %.3f", err, minrho);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        float prof[8] = {0.0f, 0.0f, 0.35f, 0.1f, 0.25f, 0.9f, 0.4f, 1.2f};
        mk_lathe(&m, v3(0, 0, 0), prof, 4, 14, 190, 170, 140);
        float maxr = 0.0f, maxy = -1e9f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = m.q[i].v[k];
                float r = sqrtf(p.x * p.x + p.z * p.z);
                if (r > maxr) maxr = r;
                if (p.y > maxy) maxy = p.y;
            }
        CHECK(fabsf(maxr - 0.4f) < 1e-4f && fabsf(maxy - 1.2f) < 1e-4f,
              "model: lathe follows its profile -> r %.3f h %.3f", maxr, maxy);
        mesh_free(&m);
    }

    /* --- cartoon animation --- */
    {
        int kinds[7] = {EASE_LINEAR, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE};
        int ends_ok = 1;
        for (int i = 0; i < 7; ++i) {
            if (fabsf(ease(0.0f, kinds[i])) > 1e-5f || fabsf(ease(1.0f, kinds[i]) - 1.0f) > 1e-5f) ends_ok = 0;
        }
        CHECK(ends_ok, "ease: all 7 curves hit 0 and 1 exactly");

        /* EASE_IN must lag linear, EASE_OUT must lead it, in the middle of the move */
        CHECK(ease(0.4f, EASE_IN) < 0.4f && ease(0.4f, EASE_OUT) > 0.4f,
              "ease: in lags and out leads -> %.2f / %.2f", ease(0.4f, EASE_IN), ease(0.4f, EASE_OUT));
        float peak = 0.0f;
        for (int i = 0; i <= 100; ++i) { float v = ease((float)i / 100.0f, EASE_BACK); if (v > peak) peak = v; }
        CHECK(peak > 1.02f, "ease: back overshoots for anticipation -> peak %.3f", peak);
        CHECK(fabsf(ease(0.5f, EASE_INOUT) - 0.5f) < 0.02f, "ease: inout is symmetric at the midpoint -> %.3f",
              ease(0.5f, EASE_INOUT));

        /* on twos at 24 fps: 12 poses per second, each held for 2 frames */
        float h0 = hold_time(0.0f, 24.0f, 2), h1 = hold_time(1.0f / 24.0f, 24.0f, 2),
              h2 = hold_time(2.0f / 24.0f, 24.0f, 2), h3 = hold_time(3.0f / 24.0f, 24.0f, 2);
        CHECK(h0 == 0.0f && h1 == 0.0f && fabsf(h2 - 2.0f / 24.0f) < 1e-6f && fabsf(h3 - 2.0f / 24.0f) < 1e-6f,
              "on twos: poses hold for 2 frames -> %.4f %.4f %.4f %.4f", h0, h1, h2, h3);
        {
            int changes = 0;
            float prev = hold_time(0.0f, 24.0f, 2);
            for (int f = 0; f < 24; ++f) {
                float v = hold_time((float)f / 24.0f, 24.0f, 2);
                if (v != prev) changes++;
                prev = v;
            }
            CHECK(changes == 11, "on twos: 12 distinct poses in a second -> %d changes", changes);
        }

        /* squash and stretch must preserve volume at every speed */
        float worst = 0.0f;
        for (int i = 0; i <= 40; ++i) {
            Squash q = squash_stretch((float)i * 0.1f, 0.35f);
            float vol = q.sx * q.sx * q.sy;
            if (fabsf(vol - 1.0f) > worst) worst = fabsf(vol - 1.0f);
        }
        CHECK(worst < 1e-5f, "squash: volume preserved across 0..4 speed -> worst dev %.1e", worst);
        Squash fast = squash_stretch(2.0f, 0.35f);
        CHECK(fast.sy > 1.0f && fast.sx < 1.0f, "squash: fast motion stretches and narrows -> sy %.2f sx %.2f",
              fast.sy, fast.sx);

        /* follow-through: the spring must overshoot, then settle — a dead spring is a bug */
        Spring sp = {0.0f, 0.0f, 1.0f, 120.0f, 9.0f};
        float peak_x = 0.0f;
        for (int i = 0; i < 240; ++i) { spring_step(&sp, 1.0f / 60.0f); if (sp.x > peak_x) peak_x = sp.x; }
        CHECK(peak_x > 1.03f, "spring: overshoots its target -> peak %.3f", peak_x);
        CHECK(fabsf(sp.x - 1.0f) < 0.02f, "spring: settles within 2%% -> %.4f", sp.x);

        /* two-bone IK: a reachable target is hit, an unreachable one clamps to full extension */
        V2f root = {0.0f, 0.0f}, tgt = {1.0f, 0.6f}, elbow;
        V2f end = ik2(root, tgt, 0.8f, 0.7f, 1, &elbow);
        CHECK(fabsf(end.x - tgt.x) < 1e-4f && fabsf(end.y - tgt.y) < 1e-4f,
              "ik: reaches a reachable target -> (%.3f %.3f)", end.x, end.y);
        CHECK(fabsf(sqrtf(elbow.x * elbow.x + elbow.y * elbow.y) - 0.8f) < 1e-4f,
              "ik: elbow sits exactly one bone-length from the root -> %.4f",
              sqrtf(elbow.x * elbow.x + elbow.y * elbow.y));
        V2f far = {5.0f, 0.0f};
        V2f end2 = ik2(root, far, 0.8f, 0.7f, 1, &elbow);
        CHECK(fabsf(sqrtf(end2.x * end2.x + end2.y * end2.y) - 1.5f) < 1e-4f,
              "ik: unreachable target clamps to l1+l2 -> %.4f", sqrtf(end2.x * end2.x + end2.y * end2.y));

        /* line boil: deterministic, different per frame, bounded by the amplitude */
        V3 b1 = boil_offset(7, 42, 0.01f), b2 = boil_offset(7, 42, 0.01f), b3 = boil_offset(8, 42, 0.01f);
        CHECK(b1.x == b2.x && b1.y == b2.y, "boil: same frame and seed reproduce exactly");
        CHECK(b1.x != b3.x || b1.y != b3.y, "boil: consecutive frames differ -> (%.4f %.4f) vs (%.4f %.4f)",
              b1.x, b1.y, b3.x, b3.y);
        int bounded = 1;
        for (uint32_t f = 0; f < 200; ++f) {
            V3 b = boil_offset(f, 7, 0.02f);
            if (fabsf(b.x) > 0.0201f || fabsf(b.y) > 0.0201f) bounded = 0;
        }
        CHECK(bounded, "boil: stays inside its amplitude over 200 frames");
    }

    /* --- face decals, captions, grading --- */
    {
        int w = 200, h = 200;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(0, 2, 3); f.lint[0] = 1.0f;      /* deliberately dim: decals must not care */
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *head = node_new("head", v3(0, 0, -3));
            head->has_mesh = 1;
            mk_sphere(&head->mesh, v3(0, 0, 0), 0.5f, 20, 14, 230, 200, 170);
            node_add(s.root, head);
            node_face(head, 0.5f, 0.35f, 0.30f);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            /* the eyes are dark pixels inside the lit head: count them */
            int dark = 0;
            for (int i = 0; i < w * h; ++i)
                if (f.zb[i] < 1e30f && f.rgb[i * 3] < 60 && f.rgb[i * 3 + 1] < 60) dark++;
            CHECK(dark > 40, "face: eye decals paint dark pixels -> %d", dark);
            CHECK(head->child && head->child->sibling && head->child->sibling->sibling,
                  "face: three decal nodes parented to the head");

            /* parenting: moving the head must move the face with it */
            head->pos = v3(0.6f, 0.2f, -3);
            scene_update(&s);
            Node *eye = node_find(s.root, head->child->name);
            CHECK(eye && fabsf(eye->world.m[3] - head->world.m[3]) < 1.0f,
                  "face: decals follow the head -> eye x %.2f vs head x %.2f",
                  eye ? eye->world.m[3] : -9.0f, head->world.m[3]);

            uint8_t white[3] = {250, 250, 250};
            int ink = draw_caption(&f, "HE SAID NO", 0.08f, 3.0f, white);
            CHECK(ink > 200, "caption: screen-space type paints -> %d px", ink);

            /* grading: identity must be a no-op, night must darken and cool the frame */
            int i_mid = (h / 2) * w + (w / 2);
            uint8_t before[3] = {f.rgb[i_mid * 3], f.rgb[i_mid * 3 + 1], f.rgb[i_mid * 3 + 2]};
            grade_pass(&f, GRADE_DAY);
            CHECK(f.rgb[i_mid * 3] == before[0] && f.rgb[i_mid * 3 + 1] == before[1],
                  "grade: DAY is identity -> %d/%d", f.rgb[i_mid * 3], before[0]);
            grade_pass(&f, GRADE_NIGHT);
            int r2 = f.rgb[i_mid * 3], b2 = f.rgb[i_mid * 3 + 2];
            CHECK(r2 < before[0] && b2 >= before[2] * 0.5f && (float)b2 / (float)(r2 + 1) >
                  (float)before[2] / (float)(before[0] + 1),
                  "grade: NIGHT darkens and cools -> r %d->%d, blue/red %.2f -> %.2f",
                  before[0], r2, (float)before[2] / (float)(before[0] + 1), (float)b2 / (float)(r2 + 1));
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- text in world --- */
    {
        int w = 240, h = 120;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(0, 2, 4); f.lint[0] = 40.0f;
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            uint8_t white[3] = {255, 255, 255};
            /* 0.02 units per font pixel is sub-pixel at 3 units: 108 quads drew 37 px. Sign text needs
               to be sized for the distance it will be read from. */
            int q = draw_text3d(&f, &cam, "MILK", v3(0, 0, -3), 0.06f, white, 1);
            int lit = 0;
            for (int i = 0; i < w * h; ++i) lit += f.zb[i] < 1e30f;
            CHECK(q > 100 && lit > 100, "text: MILK draws -> %d quads, %d lit px", q, lit);

            /* a space must contribute no ink at all — the classic font bug is a missing glyph that
               renders as a box, which is only visible when a string has a gap in it */
            Frame g;
            if (frame_alloc(&g, w, h, 1)) {
                g.lights[0] = v3(0, 2, 4); g.lint[0] = 40.0f;
                int q2 = draw_text3d(&g, &cam, "    ", v3(0, 0, -3), 0.06f, white, 1);
                int lit2 = 0;
                for (int i = 0; i < w * h; ++i) lit2 += g.zb[i] < 1e30f;
                CHECK(q2 == 0 && lit2 == 0, "text: spaces draw nothing -> %d quads, %d px", q2, lit2);
                frame_release(&g);
            }
            /* width must scale with the string, so a sign can be centred */
            /* 4 chars vs 8: "MILK MILK" is nine, which is why the first version was not 2x */
            float w4 = text_width("MILK", 0.06f), w8 = text_width("MILKMILK", 0.06f);
            CHECK(fabsf(w8 - 2.0f * w4) < 1e-5f, "text: width is linear in length -> %.3f vs %.3f", w4, w8);
            frame_release(&f);
        }
    }

    /* --- two-sided geometry (regression gate for backface culling) --- */
    {
        int w = 120, h = 120;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *card = node_new("card", v3(0, 0, -3));
            card->has_mesh = 1;
            card->two_sided = 1;
            mesh_push(&card->mesh, quad_make(v3(-1, -1, 0), v3(1, -1, 0), v3(1, 1, 0), v3(-1, 1, 0),
                                             v3(0, 0, -1), 220, 120, 60));   /* normal points away */
            node_add(s.root, card);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);
            int covered = 0;
            for (int i = 0; i < w * h; ++i) covered += f.zb[i] < 1e30f;
            CHECK(covered > 500, "cull: two-sided card draws from its back face -> %d px", covered);

            /* the same card with the flag OFF must vanish: the cull still works */
            card->two_sided = 0;
            render_scene_mt(&f, &cam, &s, 1, 1);
            int covered2 = 0;
            for (int i = 0; i < w * h; ++i) covered2 += f.zb[i] < 1e30f;
            CHECK(covered2 == 0, "cull: one-sided card still culls its back face -> %d px", covered2);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- shadow map --- */
    {
        int w = 200, h = 200;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *floor_n = node_new("floor", v3(0, 0, 0));
            floor_n->has_mesh = 1;
            mk_box(&floor_n->mesh, v3(0, -0.05f, 0), v3(2.5f, 0.05f, 2.5f), 190, 190, 190);
            node_add(s.root, floor_n);
            Node *ball = node_new("ball", v3(0, 0.65f, 0));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 0.55f, 20, 14, 200, 80, 60);
            node_add(s.root, ball);
            scene_update(&s);

            /* light straight overhead, so the shadow lands under the ball */
            V3 light = v3(0.0f, 4.0f, 0.6f);
            int written = shadow_build(&f, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            CHECK(written > 1000, "shadow: depth map built -> %d texels", written);

            f.lights[0] = light; f.lint[0] = 18.0f;
            Cam cam = cam_make(v3(0.0f, 2.2f, 3.4f), v3(0, 0.3f, 0), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            /* sample: under the ball (shadowed) vs open floor a metre away (lit). Both points must
               actually project inside the frame — the first version picked a corner behind the
               camera and read pixel 0. */
            float sx, sy, z, lx, ly, lz;
            cam_project(&cam, cam_view(&cam, v3(0.0f, 0.02f, 0.15f)), &sx, &sy, &z);
            cam_project(&cam, cam_view(&cam, v3(1.05f, 0.02f, 0.55f)), &lx, &ly, &lz);
            int si = (int)sy * w + (int)sx;
            int li = (int)ly * w + (int)lx;
            int shadow_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.zb[i] < 1e30f && f.rgb[i * 3] < 60) shadow_px++;
            CHECK(sx >= 0 && sx < w && sy >= 0 && sy < h && lx >= 0 && lx < w && ly >= 0 && ly < h,
                  "shadow: sample points are on screen -> (%.0f,%.0f) and (%.0f,%.0f)", sx, sy, lx, ly);
            float sum_sh = 0.0f, sum_lit = 0.0f;
            int near_sh = 0, near_lit = 0;
            for (int dy = -3; dy <= 3; ++dy)
                for (int dx = -3; dx <= 3; ++dx) {
                    int a = si + dy * w + dx, b = li + dy * w + dx;
                    if (a >= 0 && a < w * h) { sum_sh += f.rgb[a * 3]; near_sh++; }
                    if (b >= 0 && b < w * h) { sum_lit += f.rgb[b * 3]; near_lit++; }
                }
            float msh = near_sh ? sum_sh / near_sh : 0.0f, mlit = near_lit ? sum_lit / near_lit : 0.0f;
            CHECK(mlit > msh * 1.4f, "shadow: floor under the ball is darker -> %.0f shadowed vs %.0f lit",
                  msh, mlit);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- PCF on the shadow lookup --- */
    /* One tap is a hard threshold, so the shadow silhouette is a stair-step: adjacent pixels flip
       1.0 -> 0.0. 3x3 PCF averages the same depth test over the neighbouring texels, which turns that
       flip into a three-level ramp. Everything below is measured on the shadow term at every visible
       pixel, promoted from the G-buffer world position, so it is the number the shade pass consumes. */
    {
        int w = 240, h = 240;
        Frame a, b;
        if (frame_alloc(&a, w, h, 1) && frame_alloc(&b, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *floor_n = node_new("floor", v3(0, 0, 0));
            floor_n->has_mesh = 1;
            mk_box(&floor_n->mesh, v3(0, -0.05f, 0), v3(2.5f, 0.05f, 2.5f), 190, 190, 190);
            node_add(s.root, floor_n);
            Node *ball = node_new("ball", v3(0, 0.65f, 0));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 0.55f, 20, 14, 200, 80, 60);
            node_add(s.root, ball);
            scene_update(&s);

            V3 light = v3(0.0f, 4.0f, 0.6f);
            int w1 = shadow_build(&a, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            int w2 = shadow_build(&b, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            a.lights[0] = light; a.lint[0] = 18.0f;
            b.lights[0] = light; b.lint[0] = 18.0f;
            Cam cam = cam_make(v3(0.0f, 2.2f, 3.4f), v3(0, 0.3f, 0), 50.0f, w, h);
            a.pcf = 1;
            b.pcf = 9;
            render_scene_mt(&a, &cam, &s, 1, 1);
            render_scene_mt(&b, &cam, &s, 1, 1);

            size_t n = (size_t)w * h;
            float *s1 = (float *)malloc(n * sizeof(float));
            float *s9 = (float *)malloc(n * sizeof(float));
            unsigned char *ism = (unsigned char *)calloc(n, 1);
            for (size_t i = 0; i < n; ++i) {
                int cov = a.zb[i] < 1e30f;
                V3 wp = v3(a.gwp[i * 3], a.gwp[i * 3 + 1], a.gwp[i * 3 + 2]);
                s1[i] = cov ? shadow_at_taps(&a, wp, 1, 1.0f) : 1.0f;
                s9[i] = cov ? shadow_at_taps(&b, wp, 9, 1.0f) : 1.0f;
            }

            int drawn = 0;
            for (size_t i = 0; i < n; ++i) drawn += a.zb[i] < 1e30f;
            CHECK(w1 > 1000 && w2 == w1 && drawn > w * h / 4,
                  "pcf: scene renders against a shadow map -> %d texels, %d px", w1, drawn);

            /* a hard edge is an adjacent pair that flips by more than half the range */
            int e1 = 0, e9 = 0, pen1 = 0, pen9 = 0, moved = 0;
            for (int y = 1; y < h - 1; ++y)
                for (int x = 1; x < w - 1; ++x) {
                    size_t i = (size_t)y * w + x;
                    if (a.zb[i] >= 1e30f) continue;
                    int h1 = 0, h9 = 0;
                    size_t nb[2] = {i + 1, i + (size_t)w};
                    for (int k = 0; k < 2; ++k) {
                        if (a.zb[nb[k]] >= 1e30f) continue;
                        if (fabsf(s1[i] - s1[nb[k]]) > 0.5f) h1 = 1;
                        if (fabsf(s9[i] - s9[nb[k]]) > 0.5f) h9 = 1;
                    }
                    e1 += h1; e9 += h9;
                    pen1 += s1[i] > 0.02f && s1[i] < 0.98f;
                    pen9 += s9[i] > 0.02f && s9[i] < 0.98f;
                    moved += fabsf(s1[i] - s9[i]) > 0.02f;
                }
            CHECK(e1 > 40, "pcf: one tap leaves a stair-stepped silhouette -> %d hard edge px", e1);
            CHECK(e9 * 4 < e1, "pcf: 9 taps cut the hard edge px -> %d -> %d (%.0f%% fewer)",
                  e1, e9, 100.0f * (1.0f - (float)e9 / (float)e1));
            CHECK(pen1 == 0 && pen9 > 40,
                  "pcf: partial shadow px exist only with taps -> %d -> %d", pen1, pen9);
            CHECK(moved > 30, "pcf: the filter moves px on the silhouette only -> %d px changed", moved);

            /* Interior: a pixel whose 1-tap term is constant within 3 px cannot be touched by a 3x3
               kernel, so the shadowed AREA there must not move. This is what stops a too-wide filter
               from eating the core of the shadow or leaking light into it. */
            int core = 0, core_sh1 = 0, core_sh9 = 0;
            for (int y = 3; y < h - 3; ++y)
                for (int x = 3; x < w - 3; ++x) {
                    size_t i = (size_t)y * w + x;
                    if (a.zb[i] >= 1e30f) continue;
                    int flat = 1;
                    for (int dy = -3; dy <= 3 && flat; ++dy)
                        for (int dx = -3; dx <= 3 && flat; ++dx)
                            if (fabsf(s1[i] - s1[(size_t)(y + dy) * w + (size_t)(x + dx)]) > 0.02f) flat = 0;
                    if (!flat) continue;
                    ism[i] = 1;
                    core++;
                    core_sh1 += s1[i] < 0.5f;
                    core_sh9 += s9[i] < 0.5f;
                }
            float area_err = core_sh1 ? 100.0f * fabsf((float)core_sh9 - (float)core_sh1) / (float)core_sh1
                                      : 100.0f;
            CHECK(core_sh1 > 200 && area_err < 2.0f,
                  "pcf: interior shadow area holds within 2%% -> %d vs %d px of %d (%.2f%% off)",
                  core_sh1, core_sh9, core, area_err);

            /* And the shade pass actually consumes it: the pixels that change are the penumbra, and
               the interior of the image is bit-identical because the same float went in. */
            int img_px = 0, img_max = 0, core_same = 0, core_same_max = 0, core_tap = 0;
            for (size_t i = 0; i < n; ++i) {
                int d = 0;
                for (int k = 0; k < 3; ++k) {
                    int dv = abs((int)a.rgb[i * 3 + k] - (int)b.rgb[i * 3 + k]);
                    if (dv > d) d = dv;
                }
                if (d) img_px++;
                if (d > img_max) img_max = d;
                if (!ism[i]) continue;
                /* an interior pixel whose term the filter left alone must shade bit-identically; a
                   pixel the filter did touch is reported, not hidden — those sit on the map's own
                   texel grid, where a tap can see a texel no screen neighbour sampled */
                if (s1[i] == s9[i]) { core_same++; if (d > core_same_max) core_same_max = d; }
                else core_tap++;
            }
            CHECK(img_px > 30 && img_max >= 8,
                  "pcf: the shade pass uses it -> %d px differ, max channel diff %d", img_px, img_max);
            CHECK(core_same > 300 && core_same_max == 0,
                  "pcf: interior px with an unchanged term shade identically -> %d px, max diff %d, %d touched",
                  core_same, core_same_max, core_tap);

            free(s1); free(s9); free(ism);
            frame_release(&a);
            frame_release(&b);
            node_free(s.root);
        }
    }

    /* --- ink pass --- */
    {
        int w = 240, h = 240;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(2.0f, 3.0f, 3.0f); f.lint[0] = 30.0f;
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *ball = node_new("ball", v3(0, 0, -4));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 1.0f, 24, 16, 220, 120, 90);
            node_add(s.root, ball);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            int covered = 0;
            for (int i = 0; i < w * h; ++i) covered += f.zb[i] < 1e30f;
            int painted = ink_pass(&f, 0.02f, 0.86f, 0.75f);
            CHECK(painted > 100, "ink: draws an outline around the sphere -> %d px", painted);
            CHECK(painted < covered / 3, "ink: outline is a rim, not a fill -> %d of %d covered px",
                  painted, covered);
            /* the middle of the ball must be untouched: the outline lives on the silhouette */
            int mid = (h / 2) * w + (w / 2);
            CHECK(f.rgb[mid * 3] > 40, "ink: interior keeps its colour -> r %d", f.rgb[mid * 3]);
            /* and the silhouette must actually be darker than the interior */
            int rim_i = -1;
            for (int x = 0; x < w; ++x) {
                int i = (h / 2) * w + x;
                if (f.zb[i] < 1e30f && rim_i < 0) { rim_i = i; break; }
            }
            CHECK(rim_i >= 0 && f.rgb[rim_i * 3] < f.rgb[mid * 3],
                  "ink: edge pixel is darker than the centre -> %d vs %d",
                  rim_i >= 0 ? f.rgb[rim_i * 3] : -1, f.rgb[mid * 3]);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- depth precision at distance --- */
    {
        int w = 96, h = 96;
        Frame f;
        memset(&f, 0, sizeof(f));
        f.w = w; f.h = h;
        f.rgb = (uint8_t *)malloc((size_t)w * h * 3);
        f.zb = (float *)malloc((size_t)w * h * sizeof(float));
        f.nbuf = NULL;
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
        uint8_t near_c[3] = {220, 40, 40}, far_c[3] = {40, 40, 220};
        /* two coplanar-facing quads 0.02 apart at 40 units, then the same at 200 units */
        int fails = 0;
        float dists[2] = {40.0f, 200.0f};
        for (int k = 0; k < 2; ++k) {
            float zf = dists[k], zn = dists[k] - 0.02f;
            frame_clear(&f, 0, 0, 0);
            shade_tri(&f, &cam, v3(-9, -9, -zf), v3(9, -9, -zf), v3(0, 9, -zf), v3(0, 0, 1), far_c);
            shade_tri(&f, &cam, v3(-9, -9, -zn), v3(9, -9, -zn), v3(0, 9, -zn), v3(0, 0, 1), near_c);
            int i = (h / 2) * w + w / 2;
            if (!(f.rgb[i * 3] > f.rgb[i * 3 + 2])) fails++;
        }
        CHECK(fails == 0, "depth: 0.02 separation resolves at 40 and 200 units -> %d failures", fails);
        /* storing 1/z would lose this; storing z keeps world-space separation uniform */
        free(f.rgb); free(f.zb);
    }

    /* --- deep hierarchy: find() must not recurse forever --- */
    {
        Node *root = node_new("root", v3(0, 0, 0));
        Node *cur = root;
        for (int i = 0; i < 400; ++i) {
            char nm[24];
            snprintf(nm, sizeof(nm), "d%d", i);
            Node *c = node_new(nm, v3(0, 0.01f, 0));
            node_add(cur, c);
            cur = c;
        }
        Node *found = node_find(root, "d399");
        CHECK(found != NULL, "hierarchy: find works 400 levels deep");
        node_update(root, m4_identity());
        CHECK(found && fabsf(found->world.m[7] - 4.0f) < 1e-3f,
              "hierarchy: 400 accumulated transforms stay accurate -> y %.4f want 4.0", found ? found->world.m[7] : -1.0f);
        node_free(root);
    }

    /* --- degenerate camera: straight down --- */
    {
        Cam e = cam_make(v3(0, 5, 0), v3(0, 0, 0), 50.0f, 300, 200);
        float sx1, sy1, z1, sx2, sy2, z2;
        cam_project(&e, cam_view(&e, v3(1, 0, 0)), &sx1, &sy1, &z1);
        cam_project(&e, cam_view(&e, v3(0, 0, 1)), &sx2, &sy2, &z2);
        CHECK(fabsf(sx1 - sx2) > 1.0f || fabsf(sy1 - sy2) > 1.0f,
              "camera: looking straight down keeps a 2D basis -> (%.0f,%.0f) vs (%.0f,%.0f)", sx1, sy1, sx2, sy2);
        CHECK(fabsf(vdot(e.right, e.fwd)) < 1e-4f && fabsf(vdot(e.up, e.fwd)) < 1e-4f &&
              fabsf(vdot(e.right, e.up)) < 1e-4f && fabsf(vlen(e.right) - 1.0f) < 1e-4f,
              "camera: degenerate case still orthonormal -> dots %.1e %.1e %.1e",
              vdot(e.right, e.fwd), vdot(e.up, e.fwd), vdot(e.right, e.up));
    }

    /* --- .WET-style measure/arrange --- */
    {
        Node *panel = node_new("panel", v3(0, 0, 0));
        Node *a = node_new("a", v3(0, 0, 0));
        Node *b = node_new("b", v3(0, 0, 0));
        Node *c3 = node_new("c", v3(0, 0, 0));
        a->scale = 0.5f; b->scale = 0.5f; c3->scale = 0.5f;
        node_add(panel, a); node_add(panel, b); node_add(panel, c3);
        Panel p;
        memset(&p, 0, sizeof(p));
        p.gap = 0.1f; p.axis = 1; p.align = 0;
        Desired d = measure(panel, p);
        CHECK(fabsf(d.h - 1.7f) < 1e-5f, "layout: measure sums children and gaps -> h %.3f want 1.70", d.h);
        float org[3] = {0, 0, 0};
        arrange(panel, p, org);
        float ya = a->pos.y, yb = b->pos.y, yc = c3->pos.y;
        CHECK(fabsf(ya - 0.25f) < 1e-5f && fabsf(yb - 0.85f) < 1e-5f && fabsf(yc - 1.45f) < 1e-5f,
              "layout: arrange stacks at 0.25/0.85/1.45 -> %.2f/%.2f/%.2f", ya, yb, yc);
        /* centring the same stack in a 3.0 tall panel must shift it by (3.0-1.7)/2 and keep the gaps */
        p.extent = 3.0f; p.align = 1;
        arrange(panel, p, org);
        CHECK(fabsf(a->pos.y - 0.90f) < 1e-5f && fabsf(b->pos.y - b->pos.y) < 1e-6f &&
              fabsf((b->pos.y - a->pos.y) - 0.6f) < 1e-5f,
              "layout: align=centre shifts the stack, gaps preserved -> a %.2f, step %.2f",
              a->pos.y, b->pos.y - a->pos.y);
        CHECK(fabsf(measure(panel, p).h - 1.7f) < 1e-5f, "layout: measure ignores the extent it is given");
        node_free(panel);
    }

    /* --- camera orientation --- */
    {
        Cam c = cam_make(v3(0, 0, 4), v3(0, 0, 0), 50.0f, 300, 200);
        float sx, sy, z;
        cam_project(&c, cam_view(&c, v3(-1, 0, 0)), &sx, &sy, &z);
        CHECK(sx < 150.0f, "camera: world x=-1 lands left of centre -> col %.0f of 300", sx);
        cam_project(&c, cam_view(&c, v3(1, 0, 0)), &sx, &sy, &z);
        CHECK(sx > 150.0f, "camera: world x=+1 lands right of centre -> col %.0f", sx);
        cam_project(&c, cam_view(&c, v3(0, 1, 0)), &sx, &sy, &z);
        CHECK(sy < 100.0f, "camera: world y=+1 lands above centre -> row %.0f of 200", sy);
    }

    /* --- the bug that ate every floor: a plane crossing the camera plane --- */
    {
        int w = 320, h = 240;
        Frame f;
        memset(&f, 0, sizeof(f));
        f.w = w; f.h = h;
        f.rgb = (uint8_t *)malloc((size_t)w * h * 3);
        f.zb = (float *)malloc((size_t)w * h * sizeof(float));
        f.nbuf = NULL;
        frame_clear(&f, 20, 20, 26);
        Cam cam = cam_make(v3(0, 1.2f, 2.0f), v3(0, 0.6f, -6.0f), 52.0f, w, h);
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("root", v3(0, 0, 0));
        Node *floor_node = node_new("floor", v3(0, 0, 0));
        floor_node->has_mesh = 1;
        mk_box(&floor_node->mesh, v3(0, -0.05f, -6.0f), v3(4.5f, 0.05f, 13.0f), 120, 118, 112);
        node_add(s.root, floor_node);
        scene_update(&s);
        draw_scene(&f, &cam, s.root);
        int covered = 0, bottom = 0, bottom_cov = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int fin = f.zb[y * w + x] < 1e30f;
                covered += fin;
                if (y > h * 3 / 4) { bottom++; bottom_cov += fin; }
            }
        CHECK(bottom_cov > bottom / 5, "raster: floor crossing the camera still fills the bottom -> %d%% of bottom band",
              100 * bottom_cov / (bottom ? bottom : 1));
        CHECK(covered > w * h / 10, "raster: floor covers a real area -> %d px of %d", covered, w * h);
        free(f.rgb); free(f.zb);
        node_free(s.root);
    }

    /* --- depth: nearer wins --- */
    {
        int w = 64, h = 64;
        Frame f;
        memset(&f, 0, sizeof(f));
        f.w = w; f.h = h;
        f.rgb = (uint8_t *)malloc((size_t)w * h * 3);
        f.zb = (float *)malloc((size_t)w * h * sizeof(float));
        f.nbuf = NULL;
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 5), v3(0, 0, 0), 50.0f, w, h);
        uint8_t far_c[3] = {10, 10, 200}, near_c[3] = {200, 10, 10};
        shade_tri(&f, &cam, v3(-2, -2, -2), v3(2, -2, -2), v3(0, 2, -2), v3(0, 0, 1), far_c);
        shade_tri(&f, &cam, v3(-2, -2, 0), v3(2, -2, 0), v3(0, 2, 0), v3(0, 0, 1), near_c);
        int i = (h / 2) * w + w / 2;
        CHECK(f.rgb[i * 3] > f.rgb[i * 3 + 2], "depth: nearer triangle wins -> rgb(%d,%d,%d)",
              f.rgb[i * 3], f.rgb[i * 3 + 1], f.rgb[i * 3 + 2]);
        free(f.rgb); free(f.zb);
    }
}

/* ---------------------------------------------------------------- render driver + bench */

static int frame_alloc(Frame *f, int w, int h, int deferred)
{
    memset(f, 0, sizeof(*f));
    f->w = w; f->h = h;
    f->deferred = deferred;
    f->y0 = 0;
    f->y1 = h;
    f->pcf = 1;             /* hard edges unless a caller asks for the filter */
    f->pcf_texels = 1.0f;
    size_t n = (size_t)w * h;
    size_t bytes = n * (3 + 4 + (deferred ? 3 + 12 + 12 : 0));
    if (bytes > (size_t)512 * 1024 * 1024) {      /* 4K deferred is 269 MB; be explicit past 512 MB */
        fprintf(stderr, "frame_alloc: %dx%d %s needs %.0f MB, over the 512 MB ceiling\n",
                w, h, deferred ? "deferred" : "forward", (double)bytes / 1048576.0);
        return 0;
    }
    f->rgb = (uint8_t *)malloc(n * 3);
    f->zb = (float *)malloc(n * sizeof(float));
    f->nbuf = NULL;
    f->alb = deferred ? (uint8_t *)malloc(n * 3) : NULL;
    f->gnrm = deferred ? (float *)malloc(n * 3 * sizeof(float)) : NULL;
    f->gwp = deferred ? (float *)malloc(n * 3 * sizeof(float)) : NULL;
    if (!f->rgb || !f->zb || (deferred && (!f->alb || !f->gnrm || !f->gwp))) return 0;
    frame_clear(f, 26, 30, 40);
    return 1;
}

static void frame_release(Frame *f)
{
    free(f->rgb); free(f->zb); free(f->nbuf); free(f->alb); free(f->gnrm); free(f->gwp);
    /* smap is allocated by shadow_build, not frame_alloc, so it survived every release: LeakSanitizer
       reported exactly 262,144 bytes = 256x256x4, one shadow map per run. */
    free(f->smap);
    memset(f, 0, sizeof(*f));
}

/* one full frame of a scene through either pipeline */
static void render_scene(Frame *f, Cam *cam, Scene *s)
{
    f->fragments = 0; f->tris_culled = 0; f->tris_drawn = 0;
    if (f->deferred) {
        memset(f->alb, 0, (size_t)f->w * f->h * 3);
        for (int i = 0; i < f->w * f->h; ++i) f->zb[i] = 1e30f;
    } else {
        frame_clear(f, 26, 30, 40);
    }
    draw_scene(f, cam, s->root);
    if (f->deferred) shade_pass(f, cam);
}

/* ---- multithreaded render: row bands, one per thread ------------------------------------------
   Each thread gets a shallow copy of the Frame (same pixel buffers, its own band and counters), so no
   lock is ever needed: a thread only writes rows it owns. Bands are contiguous rather than interleaved
   so each thread walks memory in order. */

typedef struct {
    Frame f;               /* shallow copy: pointers shared, band/counters private */
    Cam cam;
    Scene *scene;
    int deferred;
    int shade;             /* 0 = raster only, used to split raster cost from lighting cost */
} BandJob;

static void *band_worker(void *arg)
{
    BandJob *j = (BandJob *)arg;
    draw_scene(&j->f, &j->cam, j->scene->root);
    if (j->deferred && j->shade) shade_pass(&j->f, &j->cam);
    return NULL;
}

static void render_scene_mt(Frame *f, Cam *cam, Scene *s, int nthreads, int shade)
{
    /* the fog table's lazy init is not thread-safe by itself: two workers could interleave a write with
       a read of the same 257 floats. Warm it once, here, before any thread exists. */
    exp_lut_init();
    if (nthreads < 1) nthreads = 1;
    if (nthreads > 64) nthreads = 64;

    if (f->deferred) {
        memset(f->alb, 0, (size_t)f->w * f->h * 3);
        for (int i = 0; i < f->w * f->h; ++i) f->zb[i] = 1e30f;
    } else {
        frame_clear(f, 26, 30, 40);
    }
    f->fragments = 0; f->tris_culled = 0;

    if (nthreads == 1) {
        f->y0 = 0; f->y1 = f->h;
        draw_scene(f, cam, s->root);
        if (f->deferred && shade) { shade_pass(f, cam); draw_unlit_pass(f, cam, s->root); }
        return;
    }

    pthread_t th[64];
    BandJob jobs[64];
    int rows = f->h / nthreads;
    for (int i = 0; i < nthreads; ++i) {
        jobs[i].f = *f;
        jobs[i].f.y0 = i * rows;
        jobs[i].f.y1 = (i == nthreads - 1) ? f->h : (i + 1) * rows;
        jobs[i].f.fragments = 0;
        jobs[i].f.tris_culled = 0;
        jobs[i].cam = *cam;
        jobs[i].scene = s;
        jobs[i].deferred = f->deferred;
        jobs[i].shade = shade;
        pthread_create(&th[i], NULL, band_worker, &jobs[i]);
    }
    for (int i = 0; i < nthreads; ++i) {
        pthread_join(th[i], NULL);
        f->fragments += jobs[i].f.fragments;
        f->tris_culled += jobs[i].f.tris_culled;
    }
    if (f->deferred && shade) {
        f->y0 = 0; f->y1 = f->h;
        draw_unlit_pass(f, cam, s->root);
    }
}

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* a deliberately heavy scene: 40 characters' worth of primitives, so shading cost dominates */
static Scene *bench_scene(void)
{
    Scene *s = (Scene *)calloc(1, sizeof(Scene));
    s->root = node_new("root", v3(0, 0, 0));
    Node *floor_node = node_new("floor", v3(0, 0, 0));
    floor_node->has_mesh = 1;
    mk_box(&floor_node->mesh, v3(0, -0.05f, -6.0f), v3(8.0f, 0.05f, 12.0f), 96, 94, 100);
    node_add(s->root, floor_node);

    unsigned seed = 12345u;
    for (int i = 0; i < 40; ++i) {
        seed = seed * 1664525u + 1013904223u;
        float x = ((float)((seed >> 8) % 1000) / 1000.0f - 0.5f) * 7.0f;
        seed = seed * 1664525u + 1013904223u;
        float z = -1.0f - (float)((seed >> 8) % 1000) / 1000.0f * 9.0f;
        char nm[32];
        snprintf(nm, sizeof(nm), "b%d", i);
        Node *n = node_new(nm, v3(x, 0.5f, z));
        n->has_mesh = 1;
        if (i % 3 == 0) mk_sphere(&n->mesh, v3(0, 0, 0), 0.45f, 14, 10, 200, 110, 90);
        else if (i % 3 == 1) mk_capsule(&n->mesh, v3(0, 0, 0), 0.22f, 0.35f, 12, 6, 120, 160, 200);
        else mk_box(&n->mesh, v3(0, 0, 0), v3(0.3f, 0.5f, 0.3f), 190, 190, 140);
        node_add(s->root, n);
    }
    scene_update(s);
    return s;
}

static void run_bench(int frames, int threads)
{
    const int W = 540, H = 960;
    Scene *s = bench_scene();
    Cam cam = cam_make(v3(0.2f, 1.45f, 2.8f), v3(0.0f, 0.9f, -4.0f), 44.0f, W, H);

    double t_fwd = 0.0, t_def = 0.0;
    long frag = 0;
    Frame f;
    if (!frame_alloc(&f, W, H, 0)) { printf("alloc failed\n"); return; }
    f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
    f.lights[1] = v3(-2.4f, 2.6f, 0.8f); f.lint[1] = 10.0f;
    f.fogd = 0.02f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);
    double t0 = now_ms();
    for (int i = 0; i < frames; ++i) render_scene_mt(&f, &cam, s, threads, 1);
    t_fwd = (now_ms() - t0) / frames;
    write_ppm("/tmp/bench_fwd.ppm", &f);
    int covered_fwd = 0;
    for (int i = 0; i < W * H; ++i) covered_fwd += f.zb[i] < 1e30f;

    /* copy the forward image so the deferred run can be compared against it */
    uint8_t *ref = (uint8_t *)malloc((size_t)W * H * 3);
    memcpy(ref, f.rgb, (size_t)W * H * 3);
    frame_release(&f);

    if (!frame_alloc(&f, W, H, 1)) { printf("alloc failed\n"); return; }
    f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
    f.lights[1] = v3(-2.4f, 2.6f, 0.8f); f.lint[1] = 10.0f;
    f.fogd = 0.02f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);
    t0 = now_ms();
    for (int i = 0; i < frames; ++i) render_scene_mt(&f, &cam, s, threads, 1);
    t_def = (now_ms() - t0) / frames;
    write_ppm("/tmp/bench_def.ppm", &f);
    frag = f.fragments;

    int maxdiff = 0;
    long differing = 0;
    for (int i = 0; i < W * H * 3; ++i) {
        int d = abs((int)ref[i] - (int)f.rgb[i]);
        if (d > maxdiff) maxdiff = d;
        if (d > 0) differing++;
    }

    /* where the deferred frame actually goes: raster (fill + depth + G-buffer) vs lighting */
    double t_raster = 0.0;
    {
        Frame g;
        if (frame_alloc(&g, W, H, 1)) {
            g.lights[0] = v3(2.2f, 4.0f, 2.4f); g.lint[0] = 26.0f;
            g.fogd = 0.02f; g.fogh = 0.08f; g.fogc = v3(0.42f, 0.48f, 0.58f);
            double r0 = now_ms();
            for (int i = 0; i < frames; ++i) render_scene_mt(&g, &cam, s, threads, 0);
            t_raster = (now_ms() - r0) / frames;
            frame_release(&g);
        }
    }

    printf("\nbench  %dx%d, %d frames, %d prims\n", W, H, frames, 41);
    printf("  forward   %6.2f ms/frame\n", t_fwd);
    printf("  deferred  %6.2f ms/frame\n", t_def);
    printf("  speedup   %6.2fx\n", t_fwd / t_def);
    printf("  fragments %ld for %d visible px (overdraw %.2fx)\n", frag, covered_fwd,
           (double)frag / (double)(covered_fwd ? covered_fwd : 1));
    printf("  image     max channel diff %d, %ld of %d bytes differ\n", maxdiff, differing, W * H * 3);
    printf("  culled    %ld triangles (backface / offscreen)\n", f.tris_culled);
    printf("  split     raster %.2f ms + lighting %.2f ms\n", t_raster, t_def - t_raster);

    /* thread scaling, and the harder claim: N threads must produce the SAME image as 1 */
    printf("  threads   ");
    double scale_t[9] = {0};
    uint8_t *ref_mt = (uint8_t *)malloc((size_t)W * H * 3);
    for (int t = 1; t <= 4; t *= 2) {
        double r0 = now_ms();
        for (int i = 0; i < frames; ++i) render_scene_mt(&f, &cam, s, t, 1);
        scale_t[t] = (now_ms() - r0) / frames;
        if (t == 1) memcpy(ref_mt, f.rgb, (size_t)W * H * 3);
        printf("%d=%.2fms  ", t, scale_t[t]);
    }
    printf("\n");
    int mt_diff = 0;
    for (int i = 0; i < W * H * 3; ++i) {
        int d = abs((int)ref_mt[i] - (int)f.rgb[i]);
        if (d > mt_diff) mt_diff = d;
    }
    printf("  scaling   %.2fx at 2 threads, %.2fx at 4 threads\n",
           scale_t[1] / scale_t[2], scale_t[1] / scale_t[4]);
    CHECK(mt_diff == 0, "4 threads equal 1 thread, bit for bit -> max diff %d", mt_diff);
    {
        Frame a, b;
        long c1 = 0, c4 = 0;
        if (frame_alloc(&a, W, H, 1)) {
            a.lights[0] = v3(2.2f, 4.0f, 2.4f); a.lint[0] = 26.0f;
            render_scene_mt(&a, &cam, s, 1, 0);
            c1 = a.tris_culled;
            frame_release(&a);
        }
        if (frame_alloc(&b, W, H, 1)) {
            b.lights[0] = v3(2.2f, 4.0f, 2.4f); b.lint[0] = 26.0f;
            render_scene_mt(&b, &cam, s, 4, 0);
            c4 = b.tris_culled;
            frame_release(&b);
        }
        CHECK(c1 == c4, "metric: cull count is thread-count independent -> %ld vs %ld", c1, c4);
    }
    CHECK(scale_t[4] < scale_t[1], "4 threads are faster than 1 -> %.2f vs %.2f ms", scale_t[4], scale_t[1]);
    free(ref_mt);

    CHECK(maxdiff <= 1, "deferred equals forward -> max diff %d", maxdiff);
    CHECK(t_def < t_fwd, "deferred is faster -> %.2f vs %.2f ms", t_def, t_fwd);

    free(ref);
    frame_release(&f);
    node_free(s->root);
    free(s);
}

/* ---------------------------------------------------------------- demo render */

static void render_demo(void)
{
    const int W = 540, H = 960;
    Frame f;
    if (!frame_alloc(&f, W, H, 1)) return;      /* deferred: the ink pass needs normals and depth */
    f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
    f.lights[1] = v3(-2.4f, 2.6f, 0.8f); f.lint[1] = 10.0f;
    f.fogd = 0.020f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);

    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("root", v3(0, 0, 0));

    Node *floor_node = node_new("floor", v3(0, 0, 0));
    floor_node->has_mesh = 1;
    mk_box(&floor_node->mesh, v3(0, -0.05f, -4.0f), v3(6.0f, 0.05f, 10.0f), 96, 94, 100);
    node_add(s.root, floor_node);

    /* a character out of primitives: capsule limbs, sphere head, box body */
    Node *body = node_new("body", v3(0, 1.05f, -2.0f));
    body->has_mesh = 1;
    mk_box(&body->mesh, v3(0, 0, 0), v3(0.26f, 0.34f, 0.18f), 210, 90, 70);
    node_add(s.root, body);

    Node *head = node_new("head", v3(0, 0.62f, 0));
    node_face(head, 0.30f, 0.36f, 0.32f);      /* eyes and mouth travel with the head */
    head->has_mesh = 1;
    mk_sphere(&head->mesh, v3(0, 0, 0), 0.30f, 18, 12, 238, 206, 176);
    node_add(body, head);

    Node *arm_l = node_new("arm_l", v3(-0.34f, 0.24f, 0));
    arm_l->has_mesh = 1;
    mk_capsule(&arm_l->mesh, v3(0, -0.20f, 0), 0.085f, 0.20f, 12, 6, 210, 90, 70);
    node_add(body, arm_l);

    Node *arm_r = node_new("arm_r", v3(0.34f, 0.24f, 0));
    arm_r->has_mesh = 1;
    mk_capsule(&arm_r->mesh, v3(0, -0.20f, 0), 0.085f, 0.20f, 12, 6, 210, 90, 70);
    node_add(body, arm_r);

    Node *leg = node_new("leg", v3(-0.12f, -0.34f, 0));
    leg->has_mesh = 1;
    mk_capsule(&leg->mesh, v3(0, -0.28f, 0), 0.095f, 0.30f, 12, 6, 70, 84, 120);
    node_add(body, leg);
    Node *leg2 = node_new("leg2", v3(0.12f, -0.34f, 0));
    leg2->has_mesh = 1;
    mk_capsule(&leg2->mesh, v3(0, -0.28f, 0), 0.095f, 0.30f, 12, 6, 70, 84, 120);
    node_add(body, leg2);

    /* props that exercise the rest of the primitive set */
    Node *vase = node_new("vase", v3(-1.25f, 0, -2.9f));
    vase->has_mesh = 1;
    float prof[10] = {0.0f, 0.0f, 0.20f, 0.04f, 0.14f, 0.36f, 0.22f, 0.52f, 0.17f, 0.62f};
    mk_lathe(&vase->mesh, v3(0, 0, 0), prof, 5, 16, 176, 176, 186);
    node_add(s.root, vase);

    Node *ring = node_new("ring", v3(1.35f, 0.42f, -3.4f));
    ring->has_mesh = 1;
    ring->rot_y = 0.6f;
    mk_torus(&ring->mesh, v3(0, 0, 0), 0.28f, 0.075f, 18, 10, 220, 186, 96);
    node_add(s.root, ring);

    Node *cone = node_new("cone", v3(1.15f, 0, -1.6f));
    cone->has_mesh = 1;
    mk_cone(&cone->mesh, v3(0, 0.22f, 0), 0.22f, 0.02f, 0.22f, 16, 120, 190, 150);
    node_add(s.root, cone);

    scene_update(&s);
    Cam cam = cam_make(v3(0.15f, 1.30f, 2.65f), v3(0.0f, 0.95f, -2.4f), 46.0f, W, H);
    render_scene_mt(&f, &cam, &s, 4, 1);

    /* ink runs BEFORE the type: every glyph edge is a silhouette against the background, so the outline
       pass was darkening the sign it was supposed to frame (7023 ink px, and the text read olive). */
    int inked = ink_pass(&f, 0.02f, 0.86f, 0.70f);

    /* a shop sign, in world, the way these films tell their story */
    /* mood first, then type: a grade applied after the sign turned cream vinyl into dark blue and
       made it unreadable in the rain. Everything painted runs after the grade. */
    grade_pass(&f, GRADE_NIGHT);
    uint8_t sign_col[3] = {252, 246, 226};
    draw_text3d(&f, &cam, "DRINK MORE MILK", v3(0.0f, 2.42f, -4.6f), 0.030f, sign_col, 0);
    uint8_t cap_col[3] = {255, 255, 255};
    draw_caption(&f, "FORTY YEARS", 0.045f, 4.0f, cap_col);
    write_ppm("/tmp/wu3d.ppm", &f);
    printf("wrote /tmp/wu3d.ppm (%dx%d, %d ink px)\n", W, H, inked);
    frame_release(&f);
    node_free(s.root);
}

#ifndef WU3D_NO_MAIN
int main(int argc, char **argv)
{
    int bench_frames = 0;
    for (int i = 1; i < argc; ++i)
        if (strcmp(argv[i], "--bench") == 0) bench_frames = (i + 1 < argc) ? atoi(argv[i + 1]) : 10;
    int threads = 4;
    for (int i = 1; i < argc; ++i)
        if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) threads = atoi(argv[i + 1]);
    if (bench_frames > 0) {
        run_bench(bench_frames, threads);
        printf("\n%d passed, %d failed\n", g_pass, g_fail);
        return g_fail ? 1 : 0;
    }
    if (!(argc > 1 && strcmp(argv[1], "--no-test") == 0)) test_all();
    render_demo();
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
#endif  /* WU3D_NO_MAIN */
