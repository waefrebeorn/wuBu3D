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
V3 cam_view(Cam *, V3);
void cam_project(Cam *, V3 , float *, float *, float *);
int clip_near_poly(Cam *, V3 quad[4], V3 out[8]);

#endif /* WU_WU_CAMERA_H */
