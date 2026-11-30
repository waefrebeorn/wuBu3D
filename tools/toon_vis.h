/* toon_vis.h - the visibility and composition measurements, out of toon.c.

Both numbers are properties of a FINISHED frame, and until item 29 the host did not treat them that way: the
visibility line was measured before the second actor was drawn and from a mask rasterised at yaw 0, and the
composition line read the colour buffer before shade_pass had written it. They moved here so the ordering rule
lives in one place: measure the frame you shipped, from the body you drew.

This is also where toon.c's overage went -- the block was 55 of the 610 lines that failed size_gate.
*/
#ifndef TOON_VIS_H
#define TOON_VIS_H

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"
#include "film_cast.h"
#include "toon_actor.h"

/* Which shot of which film is being measured, so a failing line names the frame a reader has to look at. */
typedef struct { unsigned frame; int shot; } ToonVisId;

/* WHAT IS SEEN. Both actors are measured at the yaw the lens drew them at, after both are in the depth buffer;
   the larger body counts, because a two-pixel speck of B scores 1.00 and would outrank a properly framed A.
   A reading whose mask does not agree with the drawn body's depth is printed as invalid and NOT as a number:
   it is the silhouette of a pose the frame does not contain.

   Returns 1 if some actor was measured with a mask that fits the drawn body. */
int toon_vis_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                    Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw);

/* WHAT IS BEHIND HIM. Must be called on the graded colour buffer (after shade_pass and the film's post), because
   before that the actor's pixels still hold the set's background: six attempts read a constant luma of 37.0 on
   every frame of every film, which is the machine telling you it read a buffer nobody had written.
   Returns 1 if an outline was measured, 0 if the cast drew nothing. */
int toon_clutter_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                        Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw);

#endif /* TOON_VIS_H */
