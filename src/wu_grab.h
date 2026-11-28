/* wu_grab — objects: resting on a surface, reaching for them, and holding them.

Ingested from legacy/grab.c. The whole grip trick is one transform: grip = inverse(hand) * want, and the
object rides hand * grip forever after. Roblox welds its handle to RightHand with exactly that offset, and
every "grip editor" plugin is a UI over these two lines.

Nowhere here touches a renderer or a scene graph: it is transform algebra plus two geometric queries, which
is why it can be tested without drawing a single pixel.
*/
#ifndef WU_WU_GRAB_H
#define WU_WU_GRAB_H

#include <math.h>
#include <stdint.h>

#include "wu_math.h"

/* Grip = inverse(hand) * want: the offset that makes an object sit in a hand as if it were authored there.
   Returns 0 on a singular hand matrix (a zero-scaled hand has no inverse and the grip is undefined). */
int grab_grip(M4 hand, M4 want, M4 *out_grip);

/* Applies hand * grip to n points — what "the object rides the hand" means concretely. */
void grab_attach(M4 hand, M4 grip, V3 *pts, int n);

/* Rests an object on a plane: returns the y offset that puts its lowest point exactly on surface_y.
   The two failure modes this avoids are floating (everyone can see the gap) and sinking (half the prop is
   under the floor). */
float grab_place_on(const V3 *pts, int n, float surface_y);

/* The reach target, not a pose: a standoff point back along the approach normal. */
V3 grab_target(V3 obj, V3 approach, float standoff);

/* Grid snap. A point already on the grid must not move — that is the negative control. */
V3 grab_snap3(V3 p, float grid);

/* Shape preservation of a point set: 1.0 is rigid, 2.0 means every distance doubled. */
float grab_rigidity(const V3 *a, const V3 *b, int n);

#endif /* WU_WU_GRAB_H */
