/* wu_ao — ambient occlusion from the deferred G-buffer: a hemisphere, not a depth difference.

   Why this module exists, and why the gap list said it could not: docs/GAPS.md carries a finding from the
   Python era — "Screen-space AO does not fire on flat-shaded box rooms... a wall meeting a floor at 90° is
   depth-CONTINUOUS, so a neighbour-difference test measures nothing — mean brightness 1.000". That is a
   true measurement of a specific test, and a false conclusion about the problem. Sampling *neighbouring
   depths* cannot see a crease where the two surfaces meet; sampling a **hemisphere oriented by the surface
   normal** and asking whether each ray's far point is behind the depth buffer is exactly the case it sees
   best. The wall meeting the floor is the strongest occluder in the frame.

   So the input is the G-buffer `shade_pass` already writes — world position, world normal, view depth — and
   the output is a multiplier in (0, 1]: 1.0 for a point under an open hemisphere.

   The estimator is the one that has an analytic answer, which is what makes the tests able to fail:
   uniform (not cosine-weighted) hemisphere directions, sampled at the shell of radius r. A point at
   perpendicular distance d from a half-space wall is occluded by the wall iff the direction's component
   along the wall's inward normal exceeds d/r, and under uniform sampling that component is uniform on
   [-1, 1] — so the occluded fraction is exactly

       f(d) = (1 - d/r) / 2        for 0 <= d < r,   and 0 beyond.

   `wu_tests_ao_30.c` asserts against that formula rather than against "it got darker", and the same law
   holds on the wall side (d = height above the floor), so the two planes of a corner are checked by one
   equation. Cosine-weighted sampling would be the right choice for a *bounce* term; it has no such closed
   form in this geometry and would make the gate a tolerance on a picture instead of a number.
*/
#ifndef WU_WU_AO_H
#define WU_WU_AO_H

#include "wu_math.h"
#include "wu_frame.h"
#include "wu_camera.h"

typedef struct {
    float radius;     /* metres. 0 disables the pass (a zero-length ray occludes nothing) */
    float strength;   /* 0..1, how much of the measured occlusion to apply. 1 = the raw estimate */
    int   samples;    /* hemisphere directions per pixel; <= 0 means 16 */
} AoParams;

typedef struct {
    long pixels;      /* covered pixels evaluated */
    long background;  /* pixels with no geometry, left untouched */
    long darkened;    /* pixels whose multiplier came out below 1 */
    double occ_sum;   /* sum of the measured occluded fraction, for a mean */
} AoStats;

/* Multiplier for one pixel. 1.0 for background, out-of-frame, a forward frame (no G-buffer), or when the
   pass is disabled. Deterministic: the per-pixel rotation comes from a hash of (x, y), not a counter. */
float ao_pixel(const Frame *f, const Cam *cam, int x, int y, const AoParams *p);

/* Multiplies f->rgb in place by the multiplier. Returns the number of pixels whose multiplier was applied
   (covered pixels), or 0 when nothing happened. A frame without a G-buffer prints once and returns 0 —
   the precondition is observable, not assumed. */
int ao_pass(Frame *f, const Cam *cam, const AoParams *p, AoStats *st);

#endif /* WU_WU_AO_H */
