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
    float stiff;         /* base by kind: 1.0 structural, 0.6 shear, 0.25 bend (times fabric mul) */
    uint8_t kind;        /* 0 structural, 1 shear, 2 bend -- fabric presets rescale by kind */
} ClothLink;

typedef struct Cloth {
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
    /* Aerodynamic wind (off by default = legacy gravity-only step): per-triangle force
       F = 0.5*wind_cd*A*(n.vrel)|n.vrel|*n spread over the triangle's points; wind_cd absorbs
       air density and point mass (per-point mass is 1/inv_mass). Gusts are the caller's job:
       set wind per step from any seeded field -- a pure function of sim time keeps seeking exact. */
    V3 wind;
    float wind_cd;
    V3 *acc;          /* cloth-owned aero accel scratch (grow-only), NULL while wind_cd == 0 */
    int acc_cap;
    /* Stitching (NeDO generality demo: patchwork dress): distance constraints
       between this cloth's vertices and another cloth's, solved interleaved
       with the link loop exactly like ordinary links (C8: |xa-xb|-rest = 0). */
    struct ClothStitch *stitch;
    int nstitch, stitch_cap;
    /* Multi-layer contact (NeDO: two-layer outfit, penetration-free): points of
       `contact` keep at least contact_thick from this cloth's points -- the hard
       (projection) form of the IPC barrier b(d,a) = -(d-a)^2 ln(d/a), truncated
       per iteration like the ground plane. NULL = off. */
    struct Cloth *contact;
    float contact_thick;
    /* Shattering (NeDO: glass shattering): links torn past shatter_strain split
       the sheet into connected components; unpinned components become rigid
       fragments (translation + gravity, offsets frozen at formation). */
    int shatter_on;
    float shatter_strain;
    int *frag_of;                 /* per-point fragment id, -1 = still cloth (lazy) */
    struct ClothFrag *frag;
    int nfrag, frag_cap;
    /* Contact-hash scratch, allocated once and grown on demand (was five
       malloc/free per solve iteration in cloth_contact_solve). */
    int *hash_head, *hash_next, *hash_cellx, *hash_celly, *hash_cellz;
    int hash_cap, hash_on_cap;
} Cloth;

typedef struct ClothStitch {
    struct Cloth *other;
    int a, b;
    float rest, stiff;
} ClothStitch;

typedef struct ClothFrag {
    int *pts;          /* point indices (rigid offsets frozen at formation) */
    V3 *off;           /* offsets from the fragment centroid */
    int npts;
    V3 cen, prev_cen;  /* verlet state of the centroid */
} ClothFrag;

int  cloth_init(Cloth *c, int w, int h, float spacing);
int  cloth_stitch(Cloth *c, Cloth *other, int a, int b, float rest, float stiff);
void cloth_free(Cloth *c);
void cloth_pin(Cloth *c, int idx, int pinned);
/* One fixed step: integrate, then solve constraints `iters` times. */
void cloth_step(Cloth *c, float dt, V3 gravity, float damping, int iters);
/* Fabric presets: rescale shear/bend stiffness from their base constants (structural untouched).
   bend_mul/shear_mul < 0 clamp to 0. Silk reads ~(0.4, 0.8), denim ~(1.6, 1.1), legacy (1, 1). */
void cloth_set_fabric(Cloth *c, float bend_mul, float shear_mul);
/* Body collision (item 32/96): post-step projection out of kinematic capsules -- segs is ncaps
   (a,b) endpoint pairs with per-capsule radii, margin inflates every radius (SNUG-style gap).
   Penetrating free points move to the surface along the closest-point normal and prev moves by the
   same delta, so the implied Verlet velocity is the post-contact one. Discrete projection: a fast
   capsule can tunnel between calls (predictive contacts are the documented follow-up). Returns the
   number of point-projections applied. Call once per step with current capsule poses. */
int  cloth_collide_capsules(Cloth *c, const V3 *segs, const float *radii, int ncaps, float margin);
/* Swept variant (predictive contacts, Frostbite GDC2018): snap_x is each point's position at step
   start (before cloth_step), from/to are the capsule endpoint pairs at step start/end. The
   separating axis at step start predicts closest approach; predicted contacts clamp to the
   half-space at step end, catching tunneling the discrete pass misses. Pair with the discrete
   pass for resting contact. Returns projections applied. */
int  cloth_collide_capsules_swept(Cloth *c, const V3 *snap_x, const V3 *from, const V3 *to,
                                  const float *radii, int ncaps, float margin);
/* Render the cloth as quads, one per grid cell. */
int  cloth_to_mesh(const Cloth *c, Mesh *m, uint8_t r, uint8_t g, uint8_t b);

#endif /* WU_WU_CLOTH_H */
