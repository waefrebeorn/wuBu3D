/* wu_frame — module of the wu3d engine (ranges [(845, 873), (874, 883), (916, 918), (2392, 2417), (2419, 2426)] of the former single TU). */
#ifndef WU_WU_FRAME_H
#define WU_WU_FRAME_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_camera.h"


typedef struct {
    uint8_t *rgb;
    float *zb;
    float *nbuf;
    int w, h;
    V3 lights[8];
    float lint[8];
    float *smap;
    int ssize;
    float smat[16];
    float stan, sbias;
    /* shadow filter: taps is 1 (hard, one texel) or 9 (3x3 box), pcf_texels is the tap spacing in
       shadow-map texels. Both live on the Frame so the shade pass and the tests read one setting. */
    int pcf;
    float pcf_texels;
    float fogd, fogh;
    V3 fogc;
    /* deferred G-buffer: albedo, normal, world position. Only allocated when deferred is on. */
    uint8_t *alb;
    float *gnrm;
    float *gwp;
    int deferred;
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
