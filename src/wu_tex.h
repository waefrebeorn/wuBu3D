/* wu_tex — sampling a tile and putting it on a surface.

The engine was flat colour per quad. That is enough for a blocky avatar and not enough for the things both
reference films actually use: a pay table on a wall, a phone screen inset, a painted background behind a set at a
different depth. All three are the same primitive — a rectangular image mapped onto a quad with perspective.

Two decisions worth stating because they are the ones that get fudged:

  * **Bilinear, clamped, no mips.** Bilinear because a sign in perspective is sampled at wildly different densities
    and nearest-neighbour turns a headline into a staircase within a metre of the camera. Clamped because a tile is
    an object, not a repeating field: at the edge of a poster the correct answer is the edge texel, not the texel
    from the other side. No mips yet — an offline renderer can afford to over-sample, and minification aliasing on a
    painted backdrop is a known open cost, not a hidden one.

  * **Perspective-correct by 1/z, not by screen-space lerp.** Interpolating u,v linearly in screen space is the
    classic wall that swims: the texture appears to bend because equal screen steps are not equal world steps. This
    interpolates u/z and v/z and divides by interpolated 1/z, which is what a rasteriser has to do. There is a test
    that would fail under affine interpolation — it measures where the u = 0.5 line lands on a receding quad and
    compares against the projected 3D midpoint (116.8 px) rather than the screen midpoint (86.4 px).

A `Tex` does not own its pixels: it is a view of a buffer that lives somewhere else — usually a tile written by
`text_face_to_buffer`, or a PPM loaded at startup. Nothing here allocates.
*/
#ifndef WU_WU_TEX_H
#define WU_WU_TEX_H

#include <math.h>
#include <stdint.h>

#include "wu_math.h"
#include "wu_frame.h"
#include "wu_camera.h"

/* Row-major RGB8, 3 bytes per texel, row 0 at the TOP (image order, matching PPM and text tiles). */
typedef struct { const uint8_t *px; int w, h; } Tex;

/* Bilinear sample at normalised (u,v), clamped at both edges. Writes linear 0..1 floats into out[3].
   Returns 0 if the texture is empty, 1 otherwise. */
int tex_sample(const Tex *t, float u, float v, float out[3]);

/* Filtered sample with an explicit footprint. `taps` texels across (1 = the plain bilinear above). There is no mip
   pyramid in this engine and building one is a bigger job than the payoff: what the ground needed was not a pyramid but
   a *filter*, because the aliasing came from reading one texel where the pixel covered eight. A box average of taps x taps
   bilinear samples costs taps^2 and removes the moire, and the caller knows the footprint because the rasteriser is the
   thing that projects the triangle. */
int tex_sample_avg(const Tex *t, float u, float v, float footprint, float out[3]);

/* Pyramid sampling lives inside tex_tri now: the level is a per-row constant (footprint is measured per row),
   so tex_row_view resolves the level's Tex view once per row and the pixel loop samples through it directly.
   There is no per-pixel tex_sample_mip entry point -- it rescanned the mip cache and took log2f per pixel,
   including every level-0 pixel, to arrive at the plain sample. */

/* The same sample as an 8-bit triple, for writing into a G-buffer directly. */
int tex_sample8(const Tex *t, float u, float v, uint8_t out[3]);

/* A textured quad: corners in world space in the order that matches the tile's (0,0),(1,0),(1,1),(0,1) — i.e.
   top-left first, going clockwise in image space. `n` is the surface normal for back-face culling and the
   G-buffer. `tint` multiplies the sample (use 1,1,1 for none). Perspective-correct. Writes albedo + normal +
   world position + depth, so the existing shade pass lights it like any other surface.
   Returns pixels written. */
int tex_quad(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3], int two_sided);

/* Same quad, with explicit texture coordinates: u0/v0 at corner 0 and the span across the quad. A ground plane needs tiles
   whose UV is continuous ACROSS the strips it is cut into; with 0..1 per quad every strip restarted the pattern and the
   seams read as horizontal banding. */
int tex_quad_uv(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3], int two_sided,
                float u0, float v0, float du, float dv);

/* The same quad, emitting instead of reflecting: each texel's value times `tint` is ADDED to the frame's emissive
   buffer (depth-read, not depth-written). This is what makes a sign read as a sign — a bright face with dark gaps
   between the digits — where a uniform emission makes the whole panel a white slab. `tint` carries the gain, so
   (6, 1.8, 1.3) makes the lit texels 6x white and the dark field stay dark. One interpolator serves both modes. */
int tex_quad_emit(Frame *f, Cam *cam, const Tex *t, const V3 c[4], V3 n, const float tint[3], int two_sided);

/* The WU_PICK=x,y pixel, parsed once: 1 when a pick is active (x,y filled), 0 otherwise. One parser and one state for
   both draw paths -- the textured one here and the mesh one in wu_raster.c. */
int wu_pick_xy(int *x, int *y);

#endif /* WU_WU_TEX_H */
