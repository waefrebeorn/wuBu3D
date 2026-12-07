/* wu_cloth implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_cloth.h"

/* Link stiffnesses (shear diagonals, every-other-vertex bend) and the OOM code. */
#define CLOTH_ERR_NOMEM -2
#define CLOTH_SHEAR_STIFF 0.6f
#define CLOTH_BEND_STIFF 0.25f

static int add_link(Cloth *c, int a, int b, float stiff)
{
    if (c->nlinks % 1 != 0) return -1;
    ClothLink *nl = (ClothLink *)realloc(c->link, (size_t)(c->nlinks + 1) * sizeof(ClothLink));
    if (!nl) return CLOTH_ERR_NOMEM;
    c->link = nl;
    c->link[c->nlinks].a = a;
    c->link[c->nlinks].b = b;
    c->link[c->nlinks].rest = vlen(vsub(c->p[b].x, c->p[a].x));
    c->link[c->nlinks].stiff = stiff;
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
            if (x + 1 < w) add_link(c, i, i + 1, 1.0f);
            if (y + 1 < h) add_link(c, i, i + w, 1.0f);
            if (x + 1 < w && y + 1 < h) {
                add_link(c, i, i + w + 1, CLOTH_SHEAR_STIFF);
                add_link(c, i + 1, i + w, CLOTH_SHEAR_STIFF);
            }
            /* bend: every other vertex, so it does not fight the stretch solve directly */
            if (x + 2 < w) add_link(c, i, i + 2, CLOTH_BEND_STIFF);
            if (y + 2 < h) add_link(c, i, i + 2 * w, CLOTH_BEND_STIFF);
        }
    return 0;
}

void cloth_free(Cloth *c)
{
    if (!c) return;
    free(c->p);
    free(c->link);
    c->p = NULL;
    c->link = NULL;
    c->n = c->nlinks = 0;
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
    for (int i = 0; i < c->n; ++i) {
        ClothPoint *q = &c->p[i];
        if (q->inv_mass <= 0.0f) { q->prev = q->x; continue; }
        V3 vel = vmul(vsub(q->x, q->prev), damping);
        q->prev = q->x;
        q->x = vadd(q->x, vadd(vel, vmul(gravity, dt2)));
    }
    if (iters < 1) iters = 1;
    for (int it = 0; it < iters; ++it) {
        for (int k = 0; k < c->nlinks; ++k) {
            ClothLink *l = &c->link[k];
            ClothPoint *a = &c->p[l->a], *b = &c->p[l->b];
            float w = a->inv_mass + b->inv_mass;
            if (w <= 0.0f) continue;
            V3 d = vsub(b->x, a->x);
            float dist = vlen(d);
            if (dist < 1e-6f) continue;
            float diff = (dist - l->rest) / dist / w * l->stiff;
            a->x = vadd(a->x, vmul(d, a->inv_mass * diff));
            b->x = vsub(b->x, vmul(d, b->inv_mass * diff));
        }
    }
}

int cloth_to_mesh(const Cloth *c, Mesh *m, uint8_t r, uint8_t g, uint8_t b)
{
    if (!c || !m || c->n < 4) return -1;
    int made = 0;
    for (int y = 0; y + 1 < c->h; ++y)
        for (int x = 0; x + 1 < c->w; ++x) {
            int i = y * c->w + x;
            Quad q = quad_make(c->p[i].x, c->p[i + 1].x, c->p[i + c->w + 1].x, c->p[i + c->w].x,
                               v3(0, 1, 0), r, g, b);
            mesh_push(m, q);
            made++;
        }
    mesh_normals(m);
    return made;
}
