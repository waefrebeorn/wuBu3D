/* wu_cloth — verlet cloth with structural, shear and bend constraints, and pinning.

Ported from legacy/cloth.c. A character in a cape with no simulation looks like cardboard, and verlet is the
right choice for video: position-based, stable at a fixed step, and damping is a multiply rather than an
integrated friction coefficient.

Constraint ORDER is the part that is easy to get wrong, so it lives in the code rather than a comment:
structural and shear links solve first, bend links last. Bend links that run first get violated by the
stretch solve, which reads on screen as a cloth that stretches at the seams and creases where it should not.

State per particle: position, previous position, inverse mass (0 = pinned). The previous position is the
entire velocity — that is what makes verlet cheap and what makes a step repeatable frame for frame.
*/
#ifndef WU_WU_CLOTH_H
#define WU_WU_CLOTH_H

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
} ClothPoint;

typedef struct {
    int a, b;
    float rest;
    float stiff;         /* 1.0 structural, 0.6 shear, 0.25 bend */
} ClothLink;

typedef struct {
    ClothPoint *p;
    ClothLink *link;
    int n, nlinks;
    int w, h;            /* grid dimensions */
    float spacing;
    /* NeDO-transferable mechanics (Zhou et al. 2026: a learned solver minimises the
       implicit-Euler incremental potential, so new physics enters as new energy
       terms -- each knob below is one such term, off by default = legacy cloth). */
    float plastic_yield; /* strain past which rest length grows permanently (0 = elastic) */
    float plastic_rate;  /* rest adoption rate per solve iteration, 0..1 */
    float tear_strain;   /* strain at which a link breaks (0 = unbreakable) */
    float ground_y;      /* penetration-truncation plane height */
    int   ground_on;     /* 1 = clamp y >= ground_y inside the iteration loop */
    float volume_keep;   /* 0..1 closed-surface volume preservation strength */
    float rest_vol;      /* captured on the first volume-preserved step */
} Cloth;

int  cloth_init(Cloth *c, int w, int h, float spacing);
void cloth_free(Cloth *c);
void cloth_pin(Cloth *c, int idx, int pinned);
/* One fixed step: integrate, then solve constraints `iters` times. */
void cloth_step(Cloth *c, float dt, V3 gravity, float damping, int iters);
/* Render the cloth as quads, one per grid cell. */
int  cloth_to_mesh(const Cloth *c, Mesh *m, uint8_t r, uint8_t g, uint8_t b);

#endif /* WU_WU_CLOTH_H */
