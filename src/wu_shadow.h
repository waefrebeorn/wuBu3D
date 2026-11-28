/* wu_shadow — module of the wu3d engine (ranges [(1323, 1414)] of the former single TU). */
#ifndef WU_WU_SHADOW_H
#define WU_WU_SHADOW_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"
#include "wu_scene.h"



void shadow_raster_tri(Frame *, V3 , V3 , V3);
void shadow_draw(Frame *, Node *, M4);
int shadow_build(Frame *, Scene *, V3 , V3 , int , float , float);

#endif /* WU_WU_SHADOW_H */
