/* toon_sky.h - the sky plate under every outdoor shot.

   Not a shader and not the set: a cached gradient with three octaves of noise, built once per frame size and
   blitted over the top two thirds of the frame before any geometry. It was 68 lines of the staging file's 621
   (item 25); it reads no actor, no shot and no camera, only (w, h) and t. */
#ifndef TOON_SKY_H
#define TOON_SKY_H

#include "../src/wu_frame.h"

/* Paint the sky band over f. t is the film clock: the cloud field drifts at 1% of a unit per second, which is
   why the plate can be cached across a shot. */
void toon_sky_paint_night(Frame *f, float t, int night);
void toon_sky_paint(Frame *f, float t);

#endif /* TOON_SKY_H */
