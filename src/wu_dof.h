/* wu_dof — depth of field, the thing both reference films are built on.

Neither Stellan's crayon film nor justblox's scream short cuts between shots: the camera pushes in and
the background slides out of focus. A renderer without CoC cannot make that shot at all.

The pass is three fixed-radius blurs of the colour buffer plus one composite driven by the depth buffer:

    radius 2  ─┐
    radius 5  ─┼─> pick two by circle-of-confusion, lerp between them
    radius 11 ─┘

Blurring each level separately keeps the taps contiguous in memory (a box blur is a running sum, so it is
two passes of one add and one subtract per pixel) instead of gathering a 21-tap kernel per pixel.

CoC model: |z - focus_z| / band, clamped. `band` is the distance behind/in front of the focal plane that
takes a pixel from sharp to fully blurred, so it is the f-stop knob a shot list would carry.
*/
#ifndef WU_WU_DOF_H
#define WU_WU_DOF_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "wu_math.h"
#include "wu_camera.h"
#include "wu_frame.h"

/* Blur levels in pixels, and the CoC at which each becomes fully weighted. */
#define WU_DOF_LEVELS 3

typedef struct {
    float focus_z;      /* depth of the focal plane, in view space (positive forward) */
    float band;         /* distance over which a pixel goes sharp -> fully blurred */
    float max_radius;   /* radius of the widest level, in pixels */
    int   levels;       /* 1..3; fewer levels is cheaper and steppier */
} DofParams;

int  dof_pass(Frame *f, DofParams p);
float dof_coc(const Frame *f, int x, int y, DofParams p);
int  dof_level_radius(DofParams p, int level);

#endif /* WU_WU_DOF_H */
