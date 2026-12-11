/* wu_raster — module of the wu3d engine (ranges [(994, 1123)] of the former single TU). */
#ifndef WU_WU_RASTER_H
#define WU_WU_RASTER_H

#include "wu_fastmath.h"   /* wu_rsqrt / wu_rcp: single-sourced there since the fast-math pass (docs/FAST_MATH.md) */

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"
#include "wu_shade.h"



/* (frame, cam, a, b, c, normal, colour, alpha, two_sided, unlit) */
void shade_tri_x(Frame *, Cam *, V3 , V3 , V3 , V3 , const uint8_t col[3], int , int , int);
void shade_tri(Frame *, Cam *, V3 , V3 , V3 , V3 , const uint8_t col[3]);
/* (frame, cam, a, b, c, normal, colour, alpha, two_sided) */
void raster_tri(Frame *, Cam *, V3 , V3 , V3 , V3 , const uint8_t col[3], int , int);

#endif /* WU_WU_RASTER_H */
