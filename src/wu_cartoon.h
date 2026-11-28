/* wu_cartoon — module of the wu3d engine (ranges [(559, 676)] of the former single TU). */
#ifndef WU_WU_CARTOON_H
#define WU_WU_CARTOON_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_ik.h"   /* ik2 lived here; it is wu_ik's now, re-exported so callers do not churn */


typedef enum {
    EASE_LINEAR = 0, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE
} EaseKind;
typedef struct { float sx, sy; } Squash;
typedef struct { float x, v, target, stiff, damp; } Spring;
/* V2f moved to wu_math.h: it is a vector, not part of this module's vocabulary */

float ease(float , int);
float hold_time(float , float , int);
Squash squash_stretch(float , float);
void spring_step(Spring *, float);
uint32_t hash_u32(uint32_t);
V3 boil_offset(uint32_t , uint32_t , float);

#endif /* WU_WU_CARTOON_H */
