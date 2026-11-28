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

#endif /* WU_WU_SHADE_H */
