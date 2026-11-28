/* wu_cartoon — module of the wu3d engine (ranges [(559, 676)] of the former single TU). */
#ifndef WU_WU_CARTOON_H
#define WU_WU_CARTOON_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"


typedef enum {
    EASE_LINEAR = 0, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE
} EaseKind;
typedef struct { float sx, sy; } Squash;
typedef struct { float x, v, target, stiff, damp; } Spring;
typedef struct { float x, y; } V2f;

float ease(float , int);
float hold_time(float , float , int);
Squash squash_stretch(float , float);
void spring_step(Spring *, float);
V2f ik2(V2f , V2f , float , float , int , V2f *);
uint32_t hash_u32(uint32_t);
V3 boil_offset(uint32_t , uint32_t , float);

#endif /* WU_WU_CARTOON_H */
