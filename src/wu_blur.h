/* wu_blur — one separable box blur, instantiated for the two pixel types the engine needs.

`wu_dof` needed it for 8-bit frames; the post stack needs it for linear float images. Two hand-written
copies is how the tree ends up with two different edge-clamp behaviours and a bloom that does not match the
depth-of-field blur it sits next to — so the body is written once, as a template, and instantiated here.

A box blur is a running sum: two passes of one add and one subtract per pixel, independent of radius. Three
repeats approximate a Gaussian closely enough that the difference is invisible after 8-bit quantisation.
*/
#ifndef WU_WU_BLUR_H
#define WU_WU_BLUR_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* dst and src may be the same buffer. r <= 0 copies. Both are w*h*3, interleaved RGB. */
void blur_rgb8(const uint8_t *src, uint8_t *dst, int w, int h, int r);
void blur_rgb_f32(const float *src, float *dst, int w, int h, int r);

/* in place, `passes` times — the Gaussian approximation callers actually want */
void blur_rgb8_inplace(uint8_t *img, int w, int h, int r, int passes);
void blur_rgb_f32_inplace(float *img, int w, int h, int r, int passes);

#endif /* WU_WU_BLUR_H */
