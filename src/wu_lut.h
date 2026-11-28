/* wu_lut — 3D LUT grading, ported out of legacy/lut.c into the module tree.

`wu_grade` can tint a frame with four hand-written presets. That is not how the reference films are
graded: both were colour-managed elsewhere and the look arrives as a lattice. This module is the lattice.

Two entry points, one trilinear core:

    lut_apply       float RGB in [0,1] — the compositing path
    lut_apply_frame 8-bit Frame        — the engine's output, converted at the edge, never re-implemented

Storage is N^3 * 3 floats, and the RED axis varies fastest:
    idx = ((b * size + g) * size + r) * 3
That is what .cube files and every grading application assume. Getting it wrong does not look like a bug,
it looks like a channel swap that someone ships by accident, so there is a test that swaps R and B and
asserts the swap actually happens.
*/
#ifndef WU_WU_LUT_H
#define WU_WU_LUT_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

#include "wu_math.h"
#include "wu_frame.h"

typedef struct {
    float *tab;     /* size^3 * 3, red fastest */
    int size;
} Lut3D;

int  lut_alloc(Lut3D *l, int size);          /* 0 ok, -1 bad args, -2 out of memory */
void lut_free(Lut3D *l);
int  lut_identity(Lut3D *l);
int  lut_from_curve(Lut3D *l, float contrast, float lift, float gamma);
int  lut_apply(const Lut3D *l, float *rgb, int n, float strength);
int  lut_apply_frame(const Lut3D *l, Frame *f, float strength);
int  lut_write_cube(const Lut3D *l, const char *path);
int  lut_read_cube(Lut3D *l, const char *path);   /* reads back what write_cube wrote */

#endif /* WU_WU_LUT_H */
