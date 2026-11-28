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
} Quad;
typedef struct {
    Quad *q;
    int n, cap;
} Mesh;

void mesh_init(Mesh *);
void mesh_free(Mesh *);
void mesh_push(Mesh *, Quad);

/* Weld vertices closer than eps by snapping them onto the first one seen, then recompute every quad's
   normal from its corners (flat shading). Ingested from legacy/model3.c: the engine could build primitives
   but never repair one, and an imported mesh with split seams cannot be shaded as a surface. */
int  mesh_weld(Mesh *m, float eps);
void mesh_normals(Mesh *m);
Quad quad_make(V3 , V3 , V3 , V3 , V3 , uint8_t , uint8_t , uint8_t);
void mk_box(Mesh *, V3 , V3 , uint8_t , uint8_t , uint8_t);
void mk_sphere(Mesh *, V3 , float , int , int , uint8_t , uint8_t , uint8_t);
void mk_capsule(Mesh *, V3 , float , float , int , int , uint8_t , uint8_t , uint8_t);
void mk_cone(Mesh *, V3 , float , float , float , int , uint8_t , uint8_t , uint8_t);
void mk_torus(Mesh *, V3 , float , float , int , int , uint8_t , uint8_t , uint8_t);
void mk_lathe(Mesh *, V3 , const float *, int , int , uint8_t , uint8_t , uint8_t);

#endif /* WU_WU_MESH_H */
