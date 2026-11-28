/* wu_frame — module of the wu3d engine (ranges [(845, 873), (874, 883), (916, 918), (2392, 2417), (2419, 2426)] of the former single TU). */
#ifndef WU_WU_FRAME_H
#define WU_WU_FRAME_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_camera.h"
#include "wu_shadow_map.h"


/* the tag is named so other headers can forward-declare `struct Frame` instead of including this one — the reason
   wu_light.h does not drag the whole frame contract into every caller that only wants a rig */
typedef struct Frame {
    uint8_t *rgb;
    float *zb;
    float *nbuf;
    int w, h;
    V3 lights[8];
    float lint[8];
    /* per-light colour, defaulted to white by frame_alloc. Zeroed instead, every scene would go black the first
       time a caller set a light without a colour — init must be explicit, not a fallback inside the shader. */
    V3 lcol[8];
    /* the shadow pass owns these; they are a pass, not part of the pixel contract */
    ShadowMap shadow;
    float fogd, fogh;
    V3 fogc;
    /* Ink line weight by view depth: full strength at ink_near, attenuated to ink_far_scale at ink_far
       and held there. A close-up and a wide shot must not carry the same line; a line that fades to
       nothing reads as a hole in the object, so the curve has a floor instead of a zero. */
    float ink_near, ink_far, ink_far_scale;
    /* deferred G-buffer: albedo, normal, world position. Only allocated when deferred is on. */
    uint8_t *alb;
    float *gnrm;
    float *gwp;
    /* Emissive: what the surface gives off by itself, in linear floats per pixel. Not part of albedo because
       albedo is multiplied by light and this must not be — a lit sign reads black at night, and a self-lit sign
       has to read at 4.0 linear so the tonemap shoulder and the bloom can see it. NULL until something glows. */
    float *emis;
    int deferred;
    /* Alpha test: a fragment is discarded when its quad's alpha is below this. 0 disables cutting, which
       is the default — a renderer that silently drops geometry at alpha 0 is worse than one that draws it. */
    int alpha_ref;
    long fragments;      /* fragments that passed the depth test, for overdraw reporting */
    long tris_drawn, tris_culled;
    /* row band [y0,y1). Threads share the pixel buffers but never touch each other's rows, which is
       why the parallel image is bit-identical to the serial one instead of merely similar. */
    int y0, y1;
} Frame;

void frame_clear(Frame *, uint8_t , uint8_t , uint8_t);
int band_y0(const Frame *);
int band_y1(const Frame *);
int frame_alloc(Frame *, int , int , int);
void frame_release(Frame *);

#endif /* WU_WU_FRAME_H */
