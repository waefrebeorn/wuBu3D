/* film_shadow — the ground meets the actor.
 *
 * A figure with no mark on the floor floats, and it is the first thing the eye names as cheap: the reference films never
 * show it, because their characters always have a soft dark pool under them. Our last film had none -- the vision read
 * of frame 2 s said the boy reads as a cut-out standing in front of a street.
 *
 * This is not a shadow map. It is what a shadow map would have produced for a soft key at that distance, drawn directly:
 * a fan of 20 segments in three rings, alpha falling from 0.42 under the feet to 0 at the rim, lit as nothing (unlit),
 * two-sided, laid at y = 0.02 so it cannot z-fight the boards. Radius follows the figure: 0.40 m at the feet, squashed
 * to 0.60 in the direction of the key so it reads as a cast shadow rather than a hole.
 *
 * Owner rule: a shadow is drawn after the set and before the figure, or it paints over his shoes.
 */
#ifndef WU_FILM_SHADOW_H
#define WU_FILM_SHADOW_H

#include "wu_frame.h"
#include "wu_camera.h"
#include "wu_math.h"

/* Draw the contact shadow for a figure standing at (x, z) on the floor. `scale` is the figure's width multiplier
   (1.0 for an adult), `key_dir` is the azimuth in radians the key light comes from, so the pool stretches away from it. */
void shadow_contact(Frame *f, Cam *cam, float x, float z, float scale, float yaw, float strength);

/* The same, for a figure standing on a raised surface (a step, a kerb): y is the floor height under him. */
void shadow_contact_at(Frame *f, Cam *cam, float x, float y, float z, float scale, float strength);

#endif /* WU_FILM_SHADOW_H */
