/* wu_shadow_map — the shadow pass's own state, lifted out of Frame.

Frame is the pixel contract: colour, depth, size, band. The shadow map is a *pass*, not part of that
contract — wu_dof, wu_grade, wu_text and wu_ink have no business seeing a light matrix. This header is the
one place the pass's fields are spelled, and both Frame (which embeds one) and wu_shadow (which fills it)
include it.
*/
#ifndef WU_WU_SHADOW_MAP_H
#define WU_WU_SHADOW_MAP_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

typedef struct {
    float *smap;        /* depth from the light, ssize*ssize */
    int ssize;
    float mat[16];      /* world -> light clip */
    float tan, bias;
    /* taps is 1 (hard, one texel) or 9 (3x3 box); pcf_texels is the tap spacing in shadow-map texels */
    int pcf;
    float pcf_texels;
} ShadowMap;

#endif /* WU_WU_SHADOW_MAP_H */
