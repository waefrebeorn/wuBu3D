/* wu_mesh — module of the wu3d engine (ranges [(106, 270)] of the former single TU). */
#ifndef WU_WU_MESH_H
#define WU_WU_MESH_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"


typedef struct {
    V3 v[4];
    V3 n;
    uint8_t col[3];
    uint8_t alpha;      /* 255 opaque; the frame's alpha_ref decides whether a fragment survives */
} Quad;
/* wu-opaque-exempt: Quad is a value type (returned by value from quad_make and
   passed by value everywhere); mesh_at returns a stable pointer into Mesh block
   storage for addressing, it does not construct a Quad. */
/* WUBU HIVE storage (github.com/waefrebeorn/WuBuHIVE): quads live in fixed
   256-quad blocks, linked in insertion order with an O(1) block index. Block
   addresses are STABLE (no realloc copies as a mesh grows -- the old doubling
   realloc re-copied the whole mesh on every growth, per frame, in every set
   builder), cleared meshes reuse their blocks, and freed blocks recycle
   through a freelist instead of returning to malloc. */
enum { MESH_BLOCK_QUADS = 256, MESH_BLOCK_SHIFT = 8 };
typedef struct MeshBlock {
    Quad quads[MESH_BLOCK_QUADS];
    struct MeshBlock *next;
} MeshBlock;
typedef struct {
    MeshBlock *head;        /* first block, insertion order */
    MeshBlock *tail;        /* append target */
    MeshBlock **blocks;     /* blocks[i] = i-th block: O(1) random access */
    int nblocks, blocks_cap;
    int n;                  /* quad count */
} Mesh;

/* Quad at index i (stable address; the block never moves). */
static inline Quad *mesh_at(const Mesh *m, int i)
{
    return &m->blocks[i >> MESH_BLOCK_SHIFT]->quads[i & (MESH_BLOCK_QUADS - 1)];
}

void mesh_init(Mesh *);
void mesh_free(Mesh *);
void mesh_push(Mesh *, Quad);

/* Weld vertices closer than eps by snapping them onto the first one seen, then recompute every quad's
   normal from its corners (flat shading). Ingested from legacy/model3.c: the engine could build primitives
   but never repair one, and an imported mesh with split seams cannot be shaded as a surface. */
int  mesh_weld(Mesh *m, float eps);
void mesh_normals(Mesh *m);

/* Asset IO, ingested from legacy/wubuobj.c: the engine could generate a mesh but never load one.
   A triangle becomes a degenerate quad (v3 == v2) so the rest of the pipeline keeps one primitive. */
int  mesh_load_obj(Mesh *m, const char *path);
int  mesh_save_obj(const Mesh *m, const char *path);

/* Bounds and a whole-mesh transform — the two tools every caller wrote for itself. */
void mesh_bounds(const Mesh *m, V3 *lo, V3 *hi);
void mesh_transform(Mesh *m, M4 xf);

/* QEM simplification (Garland & Heckbert): collapse the cheapest edge until the face count reaches
   `target_quads` OUTPUT faces. Quads are split into triangles for the solve and emitted back as
   degenerate quads (one per face), which is the engine's one primitive. Returns the new face count, or -1
   on bad input.
   Ingested from legacy/wubumesh.c, which held the last mesh operation the engine lacked. */
int mesh_simplify(Mesh *m, int target_quads);
Quad quad_make(V3 , V3 , V3 , V3 , V3 , uint8_t , uint8_t , uint8_t);
void mk_box(Mesh *, V3 , V3 , uint8_t , uint8_t , uint8_t);
void mk_sphere(Mesh *, V3 , float , int , int , uint8_t , uint8_t , uint8_t);
/* Minkowski sum of an inner box and a sphere of radius rad: the loaf shape cartoon heads are built from. */
void mk_rbox(Mesh *, V3 , V3 , float , int , uint8_t , uint8_t , uint8_t);
void mk_loft_prof(Mesh *, V3 base, float h, const float (*prof)[3], int nprof,
                  float hx, float hz, int sides, int rings, uint8_t r, uint8_t g, uint8_t b);
void mk_loft(Mesh *, V3 base, float h, V3 half_lo, V3 half_hi, int sides, int rings,
             uint8_t r0, uint8_t g0, uint8_t b0, uint8_t r1, uint8_t g1, uint8_t b1);
/* Flat ellipse facing +Z: eyes, pupils, mouths -- things a face is drawn with rather than built from. */
void mk_ellipse(Mesh *, V3 , float , float , int , uint8_t , uint8_t , uint8_t);
void mk_capsule(Mesh *, V3 , float , float , int , int , uint8_t , uint8_t , uint8_t);
void mk_cone(Mesh *, V3 , float , float , float , int , uint8_t , uint8_t , uint8_t);
void mk_torus(Mesh *, V3 , float , float , int , int , uint8_t , uint8_t , uint8_t);
void mk_lathe(Mesh *, V3 , const float *, int , int , uint8_t , uint8_t , uint8_t);

#endif /* WU_WU_MESH_H */
