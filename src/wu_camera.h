/* wu_camera — module of the wu3d engine (ranges [(799, 844), (1456, 1477)] of the former single TU). */
#ifndef WU_WU_CAMERA_H
#define WU_WU_CAMERA_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"


typedef struct {
    V3 eye, fwd, right, up;
    float f, cx, cy;
    int w, h;
} Cam;

Cam cam_make(V3 , V3 , float , int , int);
/* Dutch roll: rotate right/up about the lens axis by deg (image tilts). cam_roll_degrees
   resolves the authored value against the WU_ROLL_TEST staging override. */
void cam_roll_apply(Cam *c, float deg);
float cam_roll_degrees(float authored);
V3 cam_view(const Cam *, V3);
void cam_project(const Cam *, V3 , float *, float *, float *);

/* Frustum culling: six planes (left, right, bottom, top, near, far) from a row-major view-projection, each
   normalised so a plane's value IS a signed distance and the AABB test needs no scaling. `out` is 6*4 floats.
   Normalising matters: an un-normalised plane still classifies correctly but cannot be compared against a
   distance threshold anywhere else. */
int cam_frustum_planes(M4 vp, float out[24]);

/* AABB against those planes: 1 if any part of the box is inside, 0 to reject. Deliberately conservative —
   a box straddling a plane stays, because dropping a visible object is a bug and drawing an invisible one
   is only a cost. */
int cam_frustum_aabb(const float planes[24], V3 lo, V3 hi);
int clip_near_poly(Cam *, V3 quad[4], V3 out[8]);

#endif /* WU_WU_CAMERA_H */
