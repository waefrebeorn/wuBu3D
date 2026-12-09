/* wu_tet — volumetric tetrahedral elastic body (NeDO F17 proper form).

The cloth volume term (`volume_keep`) preserves a surface mesh's enclosed
volume by rescaling about the centroid. This is the proper volumetric form
the paper demos: a lattice of tetrahedra driven by the Stable Neo-Hookean
constraint pair (Macklin & Muller 2021): per tet, a hydrostatic constraint
C_H = det(F) - gamma (gamma = 1 + mu/lambda, the Smith et al. rest-stable
shift) and a deviatoric constraint C_D = sqrt(tr(F^T F)), compliances
alpha_H = 1/(lambda * V_tet), alpha_D = 1/(mu * V_tet), solved XPBD-style
(local Gauss-Seidel, lambda state per tet per constraint). Ground-plane
penetration truncation interleaves per iteration, NeDO-style.

Opt-in by construction: nothing steps a TetBody unless a caller owns one.
*/
#ifndef WU_WU_TET_H
#define WU_WU_TET_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_mesh.h"

typedef struct {
    V3 x, prev;
    float inv_mass;      /* 0 = pinned */
} TetPoint;

typedef struct {
    int v[4];
    float rest_vol;      /* |det(Dm)| / 6 at build */
    float dminv[9];      /* inverse of rest edge matrix, row-major */
} Tet;

typedef struct TetBody {
    TetPoint *p;
    int n;
    Tet *t;
    int nt;
    float *lam_h;        /* XPBD multipliers, hydrostatic per tet */
    float *lam_d;        /* XPBD multipliers, deviatoric per tet */
    float mu, lambda;    /* Lame parameters */
    float gamma;         /* 1 + mu/lambda, rest-stable shift */
    float ground_y;
    int ground_on;
    unsigned char *broken;  /* per-tet sticky fracture flag (1 = broken, excluded) */
    float fracture_strain; /* max principal Green-Lagrange strain threshold; 0 = off */
    int fracture_on;
    int remesh_key;        /* broken count the body was last remeshed at (-1 = never) */
} TetBody;

/* Build an nx*ny*nz-cell lattice body at the given spacing. mu/lambda are
   the Lame parameters (lambda = 0 treated as incompressible: gamma = 1,
   alpha_H = 0 hard constraint). Returns 0 on success. */
int  tet_body_init(TetBody *b, int nx, int ny, int nz, float spacing,
                   float mu, float lambda);
void tet_body_free(TetBody *b);
/* Enable brittle fracture: any tet whose max principal Green-Lagrange strain
   exceeds `strain` (0..1, e.g. 0.10 = 10%) is marked broken and stays broken.
   Once enabled a body does not re-unfracture. strain <= 0 disables. */
void tet_body_set_fracture(TetBody *b, float strain);
/* Number of tets currently broken. */
int  tet_body_broken_count(const TetBody *b);
/* Max principal Green-Lagrange strain of a deformation gradient F (row-major,
   F[r*3+c], F = Ds*DmInv). 0 at F=I; ~0.345 for F=diag(1.3,1,1). */
float tet_max_principal_strain(const float F[9]);
/* One fixed step: verlet predict, then `iters` XPBD iterations (both
   constraints per tet, ground truncation interleaved). */
void tet_body_step(TetBody *b, float dt, V3 gravity, float damping, int iters);
/* Total current volume (sum of signed tet volumes, abs). */
float tet_body_volume(const TetBody *b);
/* Emit boundary faces as (degenerate) quads. Returns quad count. */
int  tet_to_mesh(const TetBody *b, Mesh *m, uint8_t r, uint8_t g, uint8_t bl);

#endif /* WU_WU_TET_H */
