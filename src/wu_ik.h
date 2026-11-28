/* wu_ik — inverse kinematics: the two-bone solver moved here, plus an n-bone chain.

`ik2` lived in `wu_cartoon` because that is where it was first needed, but a two-bone solver is not part of
the on-twos vocabulary — it solves a joint. It now shares a module with FABRIK, which is what a tail, a
tentacle or a rope actually needs: `ik2` closes a limb analytically, `ik_fabrik` bends a chain of any length
by iterating.

FABRIK (Aristidou & Lasenby) in one paragraph: a chain is a set of points with fixed segment lengths. Pull
the end effector onto the target and rebuild the chain backwards, each segment keeping its length; then put
the root back and rebuild forwards. Alternate until the end effector is within tolerance. It needs no
matrices, no Jacobian and no per-joint constraints to stay stable — which is why a 4-core box can run it.
*/
#ifndef WU_WU_IK_H
#define WU_WU_IK_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "wu_math.h"

/* 2D two-bone: returns the end effector, writes the elbow. `bend` is +1/-1 for which way it folds. */
V2f ik2(V2f root, V2f target, float l1, float l2, int bend, V2f *elbow_out);

/* n-bone chain in 3D, points[0] is the root and is held fixed. Segment lengths are read from the input and
   preserved exactly; the chain is solved in place. Returns the final distance from the end effector to the
   target, so a caller can assert reachability instead of assuming it. */
float ik_fabrik(V3 *pts, int n, V3 target, int iters, float tol);

/* True when the target is inside the chain's reach — the case FABRIK can solve exactly rather than
   straightening toward. */
int ik_reachable(const V3 *pts, int n, V3 target);

#endif /* WU_WU_IK_H */
