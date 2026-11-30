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
    float saturation;       /* chroma gain about the luma axis; 0 or 1 means "leave it alone" */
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

float post_aces(float x);

/* Adaptive exposure, ingested from legacy/render3.c's wubu_auto_exposure: scale the frame so the scene's
   average luminance lands on `key` (0.18 is photographic mid-grey). Clamped so a black frame cannot produce
   an infinite multiplier and a blown frame cannot produce zero light. A fixed exposure is correct for one
   shot and wrong for the next, which is the entire argument for this function. */
float post_auto_exposure(float avg_luma, float key, float lo, float hi);

/* Unsharp mask against a blurred estimate. amount 0 is the identity — the negative control — and the
   clamp at the end is what stops a halo from clipping into a white ring around every edge. */
float post_sharpen_px(float centre, float blurred, float amount);

/* --- screen-space effects, ingested from legacy/render3.c ------------------------------------------
   All three read the deferred G-buffer, so they only mean anything on a frame that has one. `wu_ink` draws
   contour lines in 3D by geometry; this outline finds them in the image by depth and normal discontinuity,
   which catches silhouettes that geometry cannot — an object against the sky has no shared edge to expand. */

/* Depth+normal discontinuity outline. `depth_thresh` is RELATIVE (a fraction of z) because an absolute
   threshold that works at 5 units erases the outline at 50. Returns the number of pixels inked. */
int post_outline(Frame *f, float depth_thresh, float normal_thresh, V3 colour);

/* Soft particles: fade a sprite as it approaches the surface behind it, so smoke does not show its quad.
   Returns 0..1 coverage — 0 when the sprite is already behind the scene, 1 when it is `fade` units in front.
   Without this every puff of smoke has four visible corners. */
float post_soft_particle(float particle_z, float scene_z, float fade);

/* Screen-space contact shadow: darken a receiver that has an occluder within `reach` pixels and closer than
   max_diff. Returns a 0..1 multiplier (1.0 = nothing above it), never zero — a contact shadow that reaches
   black reads as a hole, not as shading. */
float post_contact_shadow(const Frame *f, int x, int y, int reach, float max_diff);

/* Lens flare: finds the energy-weighted centroid of everything brighter than `threshold` and lays a chain of
   ghost discs along the line through the frame centre. Returns the number of sources found (0 = no flare,
   which is the negative control: a frame with no highlight must gain no ghosts). */
int post_lens_flare(Frame *f, float threshold, float amount);

/* Procedural caustic: a cheap interference pattern for water-lit surfaces. Deterministic in (x, y, t) with
   no state, so two calls with the same time always agree — that is what makes it usable in a render farm. */
float post_caustic(float x, float y, float t);

/* sRGB transfer function. The engine tonemaps in LINEAR light and then stores 8-bit pixels, so without this
   pair every gradient bands and mid-grey lands at 0.18 instead of the 0.5 the eye expects. The two
   functions are exact inverses across the whole range, including the linear toe below 0.0031308. */
float post_srgb_encode(float linear);
float post_srgb_decode(float encoded);                     /* exposed for the tests: the fit, not a black box */
void  post_linearise(const uint8_t *in, float *out, int n);
void  post_encode(const float *in, uint8_t *out, int n);

#endif /* WU_WU_POST_H */
