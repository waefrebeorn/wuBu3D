/* wu_shutter — motion blur, by accumulating sub-frames inside one frame's shutter interval.

A camera does not sample an instant: at 24 fps with a 180° shutter it integrates for 1/48 s, and everything that moves
during that time is smeared along its path. Rendering one instant and calling it a frame is why CG looks like a
slideshow at 24 fps and film does not — the motion is there, the integration is not.

Two things this module deliberately does NOT do:

  * **No reprojection or motion vectors.** Those are an approximation that produces the classic artefacts (edges
    leaking, disocclusion smears) and need per-pixel velocity to exist first. Accumulating real sub-frames is exact, it
    costs N× the render, and at this engine's frame times that is an honest trade for a film with a handful of shots.
  * **No blur of the accumulation itself.** Averaging samples of a moving object is blur; averaging samples of a static
    one must be *the same image*, bit for bit, or the feature has a cost even where it buys nothing. There is a gate
    for exactly that, and it is the reason the accumulator is double: `n` copies of `v` must resolve back to `v`.

The shutter is expressed as an angle because that is how the number is actually specified (180° = half the frame
interval), and converted once.
*/
#ifndef WU_WU_SHUTTER_H
#define WU_WU_SHUTTER_H

#include <stdint.h>

/* Sub-frames for a shutter angle at a given sampling budget: 180° with 8 = 4, 360° with 8 = 8, 0° = 1 (no blur).
   Always at least 1, never more than `max`, never 0 — a zero shutter still needs one sample to draw anything. */
int   shutter_samples(float angle_deg, int max);

/* The wall-clock time of sub-sample `s` of `n` for the frame whose own instant is t. The shutter interval is CENTRED on
   t, so the samples straddle it: starting the interval at t instead would give every frame half a shutter of lag, which
   shows up as the whole scene trailing the camera on a fast pan. With n == 1 the sample is exactly t. */
float shutter_time(float t, float fps, float angle_deg, int s, int n);

/* Accumulate. `acc` is 3 floats per pixel; call shutter_clear once, shutter_add per sub-frame, then shutter_resolve. */
void  shutter_clear(double *acc, int npx3);
void  shutter_add(double *acc, const uint8_t *rgb, int npx3);
void  shutter_resolve(const double *acc, int samples, uint8_t *out, int npx3);

#endif /* WU_WU_SHUTTER_H */
