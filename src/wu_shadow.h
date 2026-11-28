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

/* Planar projected shadow, ingested from legacy/shadow.c's wubu_shadow_floor: every vertex is projected
   along the light onto the plane y = plane_y and the resulting silhouette is drawn flat and dark. This is
   the cheap contact shadow the blocky look wants where a real shadow map is too soft or too expensive —
   the two are not interchangeable, and this one has no penumbra by construction.
   `darkness` 0..1 mixes the plane toward black. Returns the number of projected quads drawn. */
int shadow_planar(Frame *, Cam *, const Mesh *, M4 , V3 light_dir, float plane_y, float darkness);

#endif /* WU_WU_SHADOW_H */
