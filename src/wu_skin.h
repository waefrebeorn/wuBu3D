/* wu_skin — linear blend and dual-quaternion skinning.

The engine could pose a skeleton (`ik2`, clips) but had no way to move geometry with it: every vertex sat
where the mesh put it. Skinning is the bridge, and it is the largest capability gap the retired
`legacy/wubuskin.c` and `legacy/rig.c` held.

Two blends, because they fail differently:

    skin_lbs  linear blend — cheap, and collapses a joint under a 180 degree twist ("candy wrapper")
    skin_dqs  dual quaternion — same cost order, keeps the twist rigid

Weights are `n * bones`, row-major, and this module does NOT assume they are normalised: `skin_normalize`
exists because every real asset ships weights that sum to 0.999 or 1.0001 somewhere, and a blend that
silently gains or loses volume is worse than one that costs a pass.

Matrices are the engine's row-major 4x4 with translation in m[3], m[7], m[11] — the same layout
`skin_bone_matrix` writes and `m4_point` reads.
*/
#ifndef WU_WU_SKIN_H
#define WU_WU_SKIN_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_mesh.h"   /* adjacency is built over quad corners */

/* Rest bone (ra->rb) mapped onto its posed position (pa->pb): a rigid transform, no twist. */
void skin_bone_matrix(V3 ra, V3 rb, V3 pa, V3 pb, float m[16]);

void skin_normalize(float *W, int n, int bones);

/* Repair ingested weights in place: NaN/negative/tiny entries zeroed, rows renormalised,
   all-zero rows ride the root (bind fallback). Returns vertices repaired. Wizard graduation. */
int skin_repair_weights(float *W, int n, int bones);

/* Scan-v3 classified repair (operator rule, 2026-12-16, proven on 118 tags):
   per vertex, all entries valid but sum zero -> hold bind (root), a legitimate
   unskinned vertex, never invented by distance; any entry invalid
   (NaN/inf/negative) -> repair by distance to bone segments a[k]->b[k] using
   pos (n*3); valid rows are only renormalised. a/b/pos may be NULL, then
   invalid rows also bind. Counts land in the report when non-NULL.
   Returns vertices not clean, or -1 on bad input. */
typedef struct { int clean, bind_fallback, by_distance; } SkinRepairReport;
int skin_repair_classified(float *W, int n, int bones,
                           const V3 *a, const V3 *b, const float *pos,
                           SkinRepairReport *report);

void skin_lbs(const float *pos, const float *W, int n, int bones, const float *mats, float *out);
void skin_dqs(const float *pos, const float *W, int n, int bones, const float *mats, float *out);

/* Weights from distance to each bone segment, with a falloff power; normalised afterwards. The cheap
   stand-in for heat diffusion, and what an auto-rigger uses before any smoothing pass. */
/* Weights restricted to the bones `mask` allows (1 = allowed). Use it when parts touch and distance cannot tell them
   apart: a flush arm shares a plane with the chest. */
int skin_weights_by_distance_masked(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                                    const unsigned char *mask, float power, float *W);

/* Heat-diffusion weights (Pinocchio 2007): the surface equilibrium  (L + H) w = H p  with
   H_jj = c/d(j)^2 bone proximity and p the nearest bone's own heat. Needs quad-corner adjacency
   off/adj (skin_adjacency_quads); rows come back renormalised. */
int skin_weights_heatdiff(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                          const int *off, const int *adj, const Mesh *m, float c, float *W);

/* Hard-assign every vertex to its strongest bone: rigid parts, no blend along a limb. */
int skin_rigidize(float *W, int n, int bones);

/* Zero every weight below `keep_frac` of the vertex's strongest bone, then renormalise: rigid parts, narrow joint
   blends. 0.0 disables. */
int skin_prune_weights(float *W, int n, int bones, float keep_frac);

int skin_weights_by_distance(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                             float falloff, float *W);

float skin_seg_distance(V3 p, V3 a, V3 b, V3 *nearest);

/* --- weight field cleanup, ingested from legacy/rig.c --------------------------------------------- */

/* Neighbour lists over quad-corner slots (vertex i = quad*4 + corner): corners at the same position are
   neighbours, which is what makes a seam smooth across two quads. Caller frees both arrays. */
int skin_adjacency_quads(const Mesh *m, int **off, int **adj);

/* Laplacian smoothing of the weight field: each vertex moves `lambda` toward the mean of its neighbours,
   then the row is renormalised so a weight cannot drift off 1.0 over iterations. */
int skin_smooth(float *W, int n, int bones, const int *off, const int *adj, int iters, float lambda);

/* Keep the `k` largest weights per vertex, zero the rest, renormalise — the pass that makes a skin cheap
   enough for a vertex shader without changing where the surface goes. In place: a weight stays in its
   own bone's column. */
int skin_topk(float *W, int n, int bones, int k);

/* Paint real weights for an unskinned/bind-fallback model in one call: distance
   falloff to bone segments a[k]->b[k] (the bone-heat stand-in), keep the 4
   strongest influences, drop anything under 0.01, renormalise. pos is n*3.
   Returns 0, or -1 on bad input. */
int skin_weights_paint(const V3 *a, const V3 *b, int bones, const float *pos, int n,
                       float power, float *W);

/* Iterative weight diffusion with pinned seeds: `pinned[i] != 0` marks a vertex whose row must not move.
   This is NOT the sparse heat solve from legacy/wubuskin.c — it is the explicit iteration that produces
   the same smooth field for a quad soup without a linear solver. Named for what it does. */
int skin_weights_diffuse(float *W, int n, int bones, const int *off, const int *adj,
                         const unsigned char *pinned, int iters, float lambda);

/* --- auto-rigging, ingested from legacy/rig.c ------------------------------------------------------ */

#define WU_RIG_JOINTS 15   /* what skin_autorig LAYS OUT: a fixed anatomical count, not a capacity */

/* The rig's CAPACITY. A consumer may add joints the autorig does not lay out -- film_cast adds a zero-length sole bone
   per foot so the shoe translates with the ankle instead of orbiting the knee -- and Skeleton has to have room for them.
   Keeping one macro for both numbers made the rig "full at 15 joints", which is why the shoe had nowhere to bind. */
#define WU_SKIN_JOINTS 19

typedef struct { V3 pos; int parent; } Joint;

typedef struct { Joint j[WU_SKIN_JOINTS]; int n; char name[WU_SKIN_JOINTS][16]; } Skeleton;

/* R15-proportion auto-rig: 15 joints placed from the mesh's own silhouette. Each joint sits at a fixed
   fraction of total height, on the medial axis for the spine and out at a side cluster for the limbs.
   Two details carry the whole result and both were bugs before they were rules:
     - sides split by the SIGN of x, because the mean of |x| over a symmetric body is zero — which put both
       arm joints on the spine;
     - arms and legs separated by a band of |x|, because the hip band otherwise averages in the hands (which
       hang to hip height) and pushes both hips out to arm width.
   Returns 0, or -1 on a bad mesh, or -2 when the mesh has no height to proportion from. */
int skin_autorig(const Mesh *m, Skeleton *out);

/* --- rig-side fixes, ingested from legacy/wuburig.c ------------------------------------------------ */

/* The candy-wrapper is not a weight problem: LBS averages MATRICES, and the average of two rotations 180
   degrees apart collapses. DQS fixes the pixels but does not survive export — glTF, Unity and Unreal all
   skin with LBS — so the rig-side fix is to never let a joint twist that far. These three functions are
   that fix: decompose the twist, spread it over the chain, and blend FK against IK. Quaternions are
   (x, y, z, w). */

/* Splits q into a swing about the shortest arc and a twist about `axis`; twist_deg is the signed twist. */
void skin_swing_twist(const float q[4], const float axis[3], float swing[4], float *twist_deg);

/* Spreads total_deg across n joints. mode 0 = even, mode 1 = weighted toward the end of the chain (the
   joint that actually rotated). Returns the sum written, so a caller can assert the total is preserved. */
float skin_twist_distribute(int n, float total_deg, float *out_angles, int mode);

/* Per-element blend of two quaternions: w=0 is `fk`, w=1 is `ik`, and the result is normalised. */
void skin_fkik_blend(const float fk[4], const float ik[4], float w, float out[4]);

#endif /* WU_WU_SKIN_H */
