/* wu_raster — module of the wu3d engine (ranges [(994, 1123)] of the former single TU). */
#ifndef WU_WU_RASTER_H
#define WU_WU_RASTER_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"
#include "wu_shade.h"



void shade_tri_x(Frame *, Cam *, V3 , V3 , V3 , V3 , const uint8_t col[3], int , int);
void shade_tri(Frame *, Cam *, V3 , V3 , V3 , V3 , const uint8_t col[3]);
void raster_tri(Frame *, Cam *, V3 , V3 , V3 , V3 , const uint8_t col[3], int);

#endif /* WU_WU_RASTER_H */
