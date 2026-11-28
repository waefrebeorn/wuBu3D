/* wu_iout — 16-bit image output.

The engine writes 8-bit PPM and 8-bit y4m, which is a hard ceiling on anything with a smooth gradient in it: fog
against a dark background is the worst case, because a gradient spends most of its pixels in a narrow band of the
display range and eight bits truncates it into visible steps.

**The domain is display-referred, not linear.** `shade_pixel` returns sRGB-ENCODED values in 0..255 (`to8` is just a
clamp), so the precision that eight bits throws away is the fractional part of an already-encoded value. This writer
therefore applies NO transfer function — it takes 0..1 encoded floats and scales. Passing it linear radiance encodes
the picture twice, which is exactly the mistake the first version of this module made.
*/
#ifndef WU_WU_IOUT_H
#define WU_WU_IOUT_H

#include <stdint.h>

/* Write display-referred (sRGB-encoded, 0..1) RGB as a 16-bit PPM, maxval 65535, big-endian samples.
   Values outside 0..1 are clamped and NaN becomes 0. Returns 0, or negative with nothing left open. */
int ppm16_write(const char *path, const float *enc01, int w, int h);

/* Read it back. Exists so a gate can prove what the writer wrote instead of trusting it: the failure that hurts is
   not "the file is missing" but "the file is 8-bit and nobody noticed". */
int ppm16_read(const char *path, uint16_t *out, int w, int h);

/* Number of distinct values in the red channel — the count that makes the claim checkable without an image viewer. */
int ppm16_levels(const uint16_t *px, int w, int h);

#endif /* WU_WU_IOUT_H */
