/* wu_post — the post stack: scene-referred float RGB in, a finished frame out.

Ported from legacy/fx.c, with its private `box_blur` dropped: the blur is `wu_blur`'s, the same one the
depth-of-field pass uses, so bloom and defocus can never drift apart. What is here:

    tonemap   Narkowicz's ACES fit — the shoulder that stops a highlight clipping to flat white
    bloom     threshold + two box passes + additive composite, the glare every renderer has
    lens      vignette, chromatic aberration and grain, the last ten minutes of every comp

Order matters and is fixed by `post_process`: linearise, exposure, tonemap, bloom on the tonemapped
image, then lens. Blooming after the tonemap keeps the threshold in display units, which is what the
reference films' glare looks like; blooming before it makes the threshold move with exposure.
*/
#ifndef WU_WU_POST_H
#define WU_WU_POST_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_frame.h"

typedef struct {
    float exposure;         /* linear scale before the tonemap; 0 means 1.0 */
    int   tonemap;          /* 0 = clamp, 1 = ACES fit */
    float bloom_threshold;  /* display-referred; <= 0 disables bloom */
    float bloom_strength;
    int   bloom_radius;
    float vignette;         /* 0..1, corner falloff */
    float ca;               /* 0..1, channel displacement at the frame edge */
    float grain;            /* 0..1, amplitude */
    int   seed;
} PostParams;

void post_defaults(PostParams *p);
void post_process(float *rgb, int w, int h, PostParams p);
int  post_frame(Frame *f, PostParams p);      /* 8-bit in, 8-bit out */

/* Radial god-rays from a light position (lx, ly in 0..1 frame space): the volumetric stand-in that costs
   nothing. Samples march toward the light with geometric decay, on LUMINANCE — the legacy version sampled
   the red channel only, which tinted every shaft red when the light was warm. */
void  post_rays(float *rgb, int w, int h, float lx, float ly, float threshold, float strength,
                int samples, float decay);

/* Subframe accumulation: index 0 RESETS the buffer, so a reused accumulator can never leak the previous
   shot into the next one. */
void  post_accum(float *acc, const float *frame, int n, int index, int total);

float post_aces(float x);                     /* exposed for the tests: the fit, not a black box */
void  post_linearise(const uint8_t *in, float *out, int n);
void  post_encode(const float *in, uint8_t *out, int n);

#endif /* WU_WU_POST_H */
