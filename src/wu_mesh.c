/* wu_mesh — topology: init/push/weld/normals/bounds/transform.
   I/O, simplification and primitives live in wu_mesh_io.c, wu_mesh_op.c and wu_mesh_prim.c. */
#define _POSIX_C_SOURCE 200809L
#include "wu_mesh.h"
#define MESH_CORNERS 4 /* corners per quad */
#include <string.h>
#include <stdio.h>   /* mesh_push reports an allocation failure on stderr */
#include <stdatomic.h>   /* the drain-registration flag: first mesh growth can race band threads (TSan pattern) */

/* ---------------------------------------------------------------- mesh */





/* Hive block freelist: freed blocks recycle into the next mesh that grows
   instead of churning malloc/free every frame (set builders build and drop
   whole meshes per frame). Size is bounded by peak mesh usage. */
static MeshBlock *mesh_block_pool;
static void mesh_pool_drain(void)
{
    /* The freelist is process-lifetime recycling by design, which makes every pooled block read as a
       leak at exit (LeakSanitizer, valgrind --leak-check). Registered once, on first allocation:
       the pool is genuinely freed before exit, so pooled != leaked in any checker. */
    while (mesh_block_pool) { MeshBlock *nx = mesh_block_pool->next; free(mesh_block_pool); mesh_block_pool = nx; }
}
static MeshBlock *mesh_block_get(void)
{
    static _Atomic int drain_registered;
    if (!atomic_exchange(&drain_registered, 1)) atexit(mesh_pool_drain);
    MeshBlock *b = mesh_block_pool;
    if (b) { mesh_block_pool = b->next; }
    else {
        b = (MeshBlock *)malloc(sizeof(MeshBlock));
        if (!b) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    b->next = NULL;
    return b;
}
static void mesh_block_put(MeshBlock *b) { b->next = mesh_block_pool; mesh_block_pool = b; }

void mesh_init(Mesh *m) { memset(m, 0, sizeof(*m)); }
void mesh_free(Mesh *m)
{
    for (MeshBlock *b = m->head; b; ) { MeshBlock *nx = b->next; mesh_block_put(b); b = nx; }
    free(m->blocks);
    memset(m, 0, sizeof(*m));
}

void mesh_push(Mesh *m, Quad q)
{
    const int bi = m->n >> MESH_BLOCK_SHIFT;
    if (bi == m->nblocks) {
        if (m->nblocks == m->blocks_cap) {
            const int nc = m->blocks_cap ? m->blocks_cap * 2 : 16;
            m->blocks = (MeshBlock **)realloc(m->blocks, (size_t)nc * sizeof(MeshBlock *));
            if (!m->blocks) { fprintf(stderr, "out of memory\n"); exit(1); }
            m->blocks_cap = nc;
        }
        MeshBlock *b = mesh_block_get();
        if (m->tail) m->tail->next = b; else m->head = b;
        m->tail = b;
        m->blocks[m->nblocks++] = b;
    }
    m->blocks[bi]->quads[m->n & (MESH_BLOCK_QUADS - 1)] = q;
    m->n++;
}

/* Weld: snap every corner within eps of an earlier corner onto it. O(n^2) on purpose — a mesh that needs
   welding is one that came from a file, and files are read once, not per frame. */
int mesh_weld(Mesh *m, float eps)
{
    if (!m || !m->head || m->n < 1) return 0;
    float e2 = (eps > 1e-6f ? eps : 1e-6f);
    e2 *= e2;
    int merged = 0;
    V3 *seen = (V3 *)malloc((size_t)m->n * MESH_CORNERS * sizeof(V3));
    if (!seen) return 0;
    int nseen = 0;
    for (int i = 0; i < m->n; ++i) {
        V3 *c[MESH_CORNERS] = {&mesh_at(m, i)->v[0], &mesh_at(m, i)->v[1], &mesh_at(m, i)->v[2], &mesh_at(m, i)->v[3]};
        for (int k = 0; k < MESH_CORNERS; ++k) {
            V3 p = *c[k];
            int hit = -1;
            for (int s = 0; s < nseen; ++s) {
                V3 d = vsub(p, seen[s]);
                if (vdot(d, d) <= e2) { hit = s; break; }
            }
            if (hit >= 0) { *c[k] = seen[hit]; merged++; }
            else if (nseen < m->n * MESH_CORNERS) seen[nseen++] = p;
        }
    }
    free(seen);
    return merged;
}

/* Flat normals from the corners: the engine stores a normal per quad, so a mesh that arrives without one
   (or with a wrong one) is unusable by the shade pass. */
void mesh_normals(Mesh *m)
{
    if (!m || !m->head) return;
    for (int i = 0; i < m->n; ++i) {
        Quad *q = mesh_at(m, i);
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

void mesh_bounds(const Mesh *m, V3 *lo, V3 *hi)
{
    V3 mn = v3(1e30f, 1e30f, 1e30f), mx = v3(-1e30f, -1e30f, -1e30f);
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < MESH_CORNERS; ++k) {
            V3 p = (*mesh_at(m, i)).v[k];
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
        for (int k = 0; k < MESH_CORNERS; ++k) (*mesh_at(m, i)).v[k] = m4_point(xf, (*mesh_at(m, i)).v[k]);
    mesh_normals(m);
}

/* ---------------------------------------------------------------- QEM simplification */
