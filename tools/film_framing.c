/* film_framing.c — see film_framing.h. */
#include "film_framing.h"

#include <math.h>

/* 2.11, measured: WU_ACTOR_DEBUG prints the drawn body at world y 0.03..2.14, so the subject is 2.11 tall. 1.92
   (and 1.80 before it) were estimates of the hair mass and both framed the figure ~10% smaller than asked. */
/* 1.92, not 1.80: the head tops out at 1.70 and the hair mass reaches ~1.92, and the silhouette check measured the
   framing 5% high with 1.80 in here (0.338 for a 0.32 target). The constant has to be the object that actually renders. */
#define SUBJECT_HEIGHT 2.11f
#define EYE_HEIGHT     1.55f

Cam framing_cam(V3 subject, float frac, float side, float azimuth, float fov_deg, int w, int h)
{
    if (frac < 0.02f) frac = 0.02f;
    if (frac > 0.95f) frac = 0.95f;
    float th = tanf(fov_deg * 3.14159265f / 360.0f);
    float d = SUBJECT_HEIGHT / (2.0f * th * frac);

    float ax = sinf(azimuth), az = cosf(azimuth);
    V3 eye = v3(subject.x + ax * d + side, EYE_HEIGHT, subject.z + az * d);
    V3 look = v3(subject.x, EYE_HEIGHT, subject.z);
    return cam_make(eye, look, fov_deg, w, h);
}

/* THE TOP MARGIN, in fractions of frame height: 0.0 is a head touching the top edge and negative is a skull outside the
   frame. Added because a crop through the cap shipped twice, and the size test could not see it: the ask was 1.90 and the
   shot delivered 1.90, so every number the plan owned agreed with itself while the picture had no headroom. Two defining
   points are enough -- the top of the subject and the top of the frame -- and the projection is the one the renderer uses.
   Returns < -0.5 for a point behind the camera. */
float framing_head_margin(Cam *cam, V3 subject, float *top_ndc)
{
    float nx, ny, nz;
    cam_project(cam, v3(subject.x, SUBJECT_HEIGHT, subject.z), &nx, &ny, &nz);
    if (top_ndc) *top_ndc = ny;
    return 1.0f - ny;   /* cold: ny is -1 at the top edge, +1 at the bottom */
}
