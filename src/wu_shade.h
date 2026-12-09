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
/* Receiver offset along its own normal, in shadow texels. See shadow_at_n(). */
#define SHADOW_NORMAL_OFFSET 1.5f
float shadow_at_n(Frame *, V3 , V3);
float shadow_at_n_core(Frame *, V3 , V3);   /* extern: defined in wu_shadow_sample.c, called by shade_pixel */
float shadow_at_n_taps(Frame *, V3 , V3 , int , float);
void shade_pixel(Frame *, Cam *, V3 , V3 , const uint8_t col[3], float , float o[3]);

/* The rim's reciprocal length: 1/sqrtf without the division. Accurate to 1 ulp after its Newton step, so the
   quantised image does not move; the counters let the suite prove which instructions the rim path issues
   (g_shade_count == 0 leaves one not-taken branch per pixel, which is what the shipped build runs). */
float shade_rsqrt(float x);
int shade_rim_divfree(void);
/* Only the rim's reciprocal length is counted — not the light loop's square roots or its divisions. The counters
   say what one named operation issued, which is the claim the suite gates. */
enum { SHADE_OP_RIM_SQRT = 0, SHADE_OP_RIM_DIV = 1, SHADE_OP_RIM_RSQRT = 2,
       /* item 12: what the fog path ran — core entries, table-ready checks, public-entry calls */
       SHADE_OP_FOG_CORE = 3, SHADE_OP_FOG_READY = 4, SHADE_OP_FOG_PUBLIC = 5,
       /* item 13: entries into the shadow sampler. A frame with no shadow map must issue none. */
       SHADE_OP_SHADOW = 6,
       /* item 14: 3x3 lookups that took the three-contiguous-loads path (interior pixels only). */
       SHADE_OP_SHADOW_VEC = 7, SHADE_OP_N = 8 };
extern unsigned long g_shade_ops[SHADE_OP_N];
extern int g_shade_count;
void shade_pass(Frame *, Cam *);
/* The fog lookup with the table known ready, and whether this build's per-pixel fog uses it. */
float shade_exp_neg_core(float t);
int shade_fog_inline(void);
/* Whether this build's shade_pixel skips the sampler on a frame that has no shadow map (the WU_SHADOW_EARLY=0
   negative-control build answers 0). */
int shade_shadow_early(void);
/* Whether this build's 3x3 block takes the contiguous-load path (item 14), for the suite's negative control. */
int shade_shadow_vec(void);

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

/* RIM TERM, OFF BY DEFAULT AND OFF IN FACT. It was disabled by multiplying it by zero in wu_shade.c, which left the dot
   products and the rsqrt being computed for a value that was then thrown away, and left the suite's rim assertions failing
   against a build that could never satisfy them. A compile-time switch is the honest form: the shipped build pays nothing and
   a measurement that wants the term back turns it on. 0.18 is the gain it was measured at; it is not the current value
   because the term is off. */
#ifndef WU_RIM
#define WU_RIM 0
#endif
