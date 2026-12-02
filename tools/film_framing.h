/* film_framing — camera placement derived from how big the subject should be in frame.

   Every shot in docs/REF_SHOTLIST.md is described as wide / medium / close, and until now those words were implemented by
   hand-tuning numbers until a frame looked about right. That is why the character ended up behind the sign in one render
   and half off the left edge in the next: the camera was placed by eye and the subject moved.

   Given a subject and a framing fraction, the distance is arithmetic, not taste:
       visible height at distance d = 2 * d * tan(fov/2)
       a subject of height h occupies `frac` of the frame  =>  d = h / (2 * tan(fov/2) * frac)
   so a close-up at 0.60 with a 58-degree vertical field and a 1.8 m subject sits 2.7 m away, and a wide at 0.15 sits
   10.8 m away. The camera looks at the subject's eye line, which is what keeps headroom consistent between shots.
*/
#ifndef FILM_FRAMING_H
#define FILM_FRAMING_H

#include "../src/wu_camera.h"
#include "../src/wu_math.h"

/* Fractions measured off the reference shorts: a close-up puts a head at ~0.60 of frame height, a medium puts head and
   torso at ~0.32, a wide puts a standing figure at ~0.15. */
#define WU_FRAME_CLOSE   0.60f
#define WU_FRAME_MEDIUM  0.32f
#define WU_FRAME_WIDE    0.15f

/* Camera for `subject` (feet position) framed so a 1.8 m figure occupies `frac` of the frame height, slid `side` metres
   sideways, at `azimuth` radians around the subject (0 = from +z), looking at eye level. */
Cam framing_cam(V3 subject, float frac, float side, float azimuth, float fov_deg, int w, int h);

/* top margin in half-frame units: 0 = skull on the top edge, >0 = air above it. */
float framing_head_margin(Cam *cam, V3 subject, float *top_ndc);

#endif /* FILM_FRAMING_H */
