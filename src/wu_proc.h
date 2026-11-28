/* wu_proc — tileable procedural fields: value-noise fBm, cellular noise, and height-to-normal.

Ingested from legacy/procedural.c. Everything here is TILEABLE: sampling at x and x+period returns the same
value, which is what separates a texture that repeats seamlessly from one with a visible seam every 4 m.
The hash wraps on the period rather than clamping, so the last cell and the first cell share the same corner
value — that is the whole trick, and the test asserts it rather than trusting it.

Fields are written as float buffers so a caller can feed them to a material, a sculpt, or a normal map;
nothing here allocates a GPU resource or assumes a sampling rate.
*/
#ifndef WU_WU_PROC_H
#define WU_WU_PROC_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "wu_math.h"

/* Tileable value-noise fBm over a w*h buffer, values in 0..1. `period` is the cell count at octave 0. */
int proc_fbm(float *out, int w, int h, int period, int octaves, float gain, uint32_t seed);

/* Tileable cellular (Voronoi F1) noise, values in 0..1. */
int proc_voronoi(float *out, int w, int h, int cells, uint32_t seed);

/* Height field -> tangent-space normal map, RGB bytes (flat = 128,128,255). */
int proc_height_to_normal(const float *hmap, uint8_t *out, int w, int h, float strength);

#endif /* WU_WU_PROC_H */
