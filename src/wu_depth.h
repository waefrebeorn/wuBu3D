/* wu_depth — depth conventions, cube-face UVs and planar reflection.

Ingested from legacy/render3.c. All four answer the same class of question: how a 3D quantity maps onto a
2D buffer, and what precision that mapping actually has. They live together because getting one of them
wrong (a reversed-Z compared against a forward-Z threshold) is a bug that looks like a shadow artefact.

Reversed-Z is not an optimisation, it is a precision decision: a float depth buffer holding 1/z spends its
mantissa near the camera where the eye needs it, and a float buffer holding z spends it far away where
nothing z-fights. Mixing the two conventions in one engine is how distant coplanar surfaces start to shimmer.
*/
#ifndef WU_WU_DEPTH_H
#define WU_WU_DEPTH_H

#include "wu_math.h"

/* Reversed-Z storage value. Guarded at tiny z: an infinite depth would break any comparison that follows. */
float depth_reversed_z(float z);

/* Smallest resolvable depth delta at distance z, in world units, for a forward-Z projection of `bits`
   precision. Cheap because it is the whole argument for reversed-Z in one line: it grows with z SQUARED, so
   at 1000 units with a 0.1 near plane a 24-bit buffer steps by ~0.3 units and coplanar far surfaces fight. */
float depth_resolution(float z, float n, float f, int bits);

/* Cube-map face and UV for a direction: faces 0..5 = +X −X +Y −Y +Z −Z, uv in [0,1].
   A zero direction returns face 0 at the centre rather than dividing by zero. */
void depth_cube_uv(V3 dir, int *face, float *u, float *v);

/* Mirror a point through the horizontal plane y = plane_y. A point already on the plane is a fixed point —
   the property that proves it is a reflection and not an offset. */
V3 depth_planar_reflect(V3 p, float plane_y);

/* Vertex displacement along the normal: p + n * h * scale. The whole of a "sculpted" surface. */
V3 depth_displace(V3 p, V3 n, float h, float scale);

/* Parallax occlusion march: walk the view ray through a height field so a flat quad reads as a recessed
   wall. Linear parallax (one offset) shears at grazing angles; the march does not.
   Returns the layer it stopped on (>= 1) or 0 when it walked off the end — a miss, not an error. */
int depth_pom(const float *height, int tw, int th, float u, float v, V3 view_tangent,
              int steps, float depth_scale, float *out_u, float *out_v);

#endif /* WU_WU_DEPTH_H */
