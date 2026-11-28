/* wu_shade — module of the wu3d engine (ranges [(886, 915), (919, 993), (1124, 1145)] of the former single TU). */
#ifndef WU_WU_SHADE_H
#define WU_WU_SHADE_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"



void exp_lut_init(void);
float fast_exp_neg(float);
float shadow_at_taps(Frame *, V3 , int , float);
float shadow_at(Frame *, V3);
void shade_pixel(Frame *, Cam *, V3 , V3 , const uint8_t col[3], float , float o[3]);
void shade_pass(Frame *, Cam *);

/* --- material terms, ingested from legacy/shade.c ------------------------------------------------
   The legacy bound these as globals (g_sss, g_fogd) because its rasteriser had no parameter path. Globals
   for per-material state are exactly what a second module re-reading them gets wrong, so here each one is a
   pure function of its inputs. */

/* Wrapped lambert: light bleeds past the terminator by k (0 = plain lambert, 0.5 = greasy skin,
   0.95 = wax). A face and a painted box differ by this term and almost nothing else. */
float shade_wrap(float ndl, float k);

/* Back-lit transmission: the tinted term that makes an ear glow when the sun is behind it. Zero unless the
   surface is actually turned away from the light. */
V3 shade_sss_tint(float ndl, float k, V3 tint);

/* Exponential distance fog with an optional height falloff. Returns 0..1, the fraction of fog colour to
   mix in. Height falloff > 0 thins the fog as y rises, which is what makes valleys read as valleys. */
float shade_fog_amount(float depth, float density, float height_falloff, float y);

#endif /* WU_WU_SHADE_H */
