/* wu_glow — the part of a surface that lights itself.

The fourth Stellan film is built around a signal it carries: a board whose digits glow. That is not a bright
albedo under a strong lamp — it is a surface that emits at several times the white point, and the tonemap shoulder
is what turns it into a bloomed, slightly desaturated core with a halo. `wu_shade` is `albedo * light`, so no
amount of albedo can produce one: at zero light a white albedo is black.

So emission is a separate quantity with three properties that matter:

  * **It is added in linear light, before exposure and tonemap.** Added later it would be clipped to white before
    the shoulder could roll it off, and the bloom threshold would never see it.
  * **It is stored as float, not 8-bit.** A glowing sign is commonly 2–8x the white point; an 8-bit buffer clips at
    1.0 and produces a flat white rectangle with no halo. The buffer costs 3 floats per pixel and it is worth it.
  * **It is depth-tested but does not write depth.** Depth-tested so a board behind a wall does not glow through
    it; not writing depth because emission is a property of a surface that the geometry pass already placed, and a
    pass that writes depth would punch holes in whatever is behind it.

A frame allocates the buffer lazily with the rest of the deferred G-buffer and it starts at zero, so "nothing glows"
is the default state and the composite is a true pass-through until something asks it not to be.
*/
#ifndef WU_WU_GLOW_H
#define WU_WU_GLOW_H

#include <math.h>
#include <stdint.h>

#include "wu_math.h"
#include "wu_frame.h"
#include "wu_camera.h"

/* Zero every emissive pixel. Cheap, and it is what makes a re-render deterministic. */
void glow_clear(Frame *f);

/* Add `colour * gain` to the emissive buffer over a quad, depth-tested against the frame's zb. Corners in the
   usual order; `two_sided` decides whether a board's back emits (it should not, unless it is a two-sided lamp).
   Returns pixels that emitted. */
int glow_quad(Frame *f, Cam *cam, const V3 c[4], V3 n, V3 colour, float gain, int two_sided);

/* Add the emissive buffer into a linear RGB buffer of w*h*3 floats. Returns pixels added to, or 0 when the frame
   has no emissive buffer — which makes the no-emission path identical to the pre-emissive renderer, not merely
   similar. */
int glow_add(const Frame *f, float *linear, int n);

#endif /* WU_WU_GLOW_H */
