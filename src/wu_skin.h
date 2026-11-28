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

void skin_lbs(const float *pos, const float *W, int n, int bones, const float *mats, float *out);
void skin_dqs(const float *pos, const float *W, int n, int bones, const float *mats, float *out);

/* Weights from distance to each bone segment, with a falloff power; normalised afterwards. The cheap
   stand-in for heat diffusion, and what an auto-rigger uses before any smoothing pass. */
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
   enough for a vertex shader without changing where the surface goes. */
int skin_topk(float *W, int n, int bones, int k);

/* Iterative weight diffusion with pinned seeds: `pinned[i] != 0` marks a vertex whose row must not move.
   This is NOT the sparse heat solve from legacy/wubuskin.c — it is the explicit iteration that produces
   the same smooth field for a quad soup without a linear solver. Named for what it does. */
int skin_weights_diffuse(float *W, int n, int bones, const int *off, const int *adj,
                         const unsigned char *pinned, int iters, float lambda);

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
