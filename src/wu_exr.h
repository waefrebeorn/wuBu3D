/* wu_exr — uncompressed scanline OpenEXR with passes, and a reader that can prove the writer.

Ingested from legacy/exr.c. The gap list ranked normal and depth passes above almost every feature, because
a renderer that emits only a picture forces a re-render for every grade change. This writes:

    exr_write_rgb        B, G, R
    exr_write_rgb_z      B, G, R, Z
    exr_write_passes     B, G, NX, NY, NZ, R, Z

Uncompressed scanline, HALF channels — every compositor reads it, and it needs no zlib. Channels are written
in ALPHABETICAL order: a chlist out of order is legal, but readers that assume sorted mis-parse the entry
sizes and ffprobe will call the result an EXR with width 0.

`exr_read_rgb` exists because a writer with no reader is a claim, not a fact: the tests write a gradient,
read it back, and compare.
*/
#ifndef WU_WU_EXR_H
#define WU_WU_EXR_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "wu_math.h"

int exr_write_rgb(const char *path, const float *rgb, int w, int h);
int exr_write_rgb_z(const char *path, const float *rgb, const float *z, int w, int h);
int exr_write_passes(const char *path, const float *rgb, const float *z, const float *nrm,
                     int w, int h);

/* Reads what the writer above produces (HALF, uncompressed, scanline). rgb is w*h*3 floats. Optional
   outputs may be NULL. Returns 0 on success. */
int exr_read(const char *path, float *rgb, float *z, float *nrm, int *w, int *h);

#endif /* WU_WU_EXR_H */
