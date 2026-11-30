/* wu_raster — module of the wu3d engine (ranges [(994, 1123)] of the former single TU). */
#ifndef WU_WU_RASTER_H
#define WU_WU_RASTER_H

static inline float wu_rsqrt(float x)
{
#if defined(__x86_64__) || defined(__i386__)
    float r;
    __asm__("rsqrtss %1, %0" : "=x"(r) : "x"(x));   /* SSE1 estimate, ~1e-3; the step below takes it to ~1 ulp */
    r = r * (1.5f - 0.5f * x * r * r);
    return r;
#else
    return 1.0f / __builtin_sqrtf(x);
#endif
}

/* fast reciprocal: hardware estimate refined by one Newton-Raphson step. Error after the step is under 1 ulp of
   float, so depth ordering does not change; the cost is ~5 cycles against ~12 for divss. */
static inline float wu_rcp(float x)
{
#if defined(__x86_64__) || defined(__i386__)
    float r;
    __asm__("rcpss %1, %0" : "=x"(r) : "x"(x));   /* SSE1: available everywhere this ships */
    r = r * (2.0f - x * r);
    return r;
#else
    return 1.0f / x;
#endif
}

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
