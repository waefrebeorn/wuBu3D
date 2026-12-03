/* film_grade — match a rendered plate to a reference's measured colour.

A colourist does exactly this against a reference: measure the mean of the plate, measure the mean of the reference, correct.
It is a pure function over an RGB8 buffer, which is the point — the same correction applied to a frame is testable at 4x4,
where the version that lived inline in the render loop could only be checked by rendering a film.

The gain is clamped to [0.2, 3.0]: a nearly-black plate means the target/ours ratio explodes, and a correction that large is
not a grade, it is a hole. A mean match across DIFFERENT sets is also not a grade — it is a colour cast, and the caller is
responsible for only asking when the plate was shot in the set the profile was measured on.
*/
#ifndef FILM_GRADE_H
#define FILM_GRADE_H

#include <stdint.h>

/* Scale every channel of `rgb` (w*h, 3 bytes each) so its mean lands on `tgt`. No-op if the plate is essentially black. */
void film_grade_match(uint8_t *rgb, int w, int h, const unsigned char tgt[3]);

/* A look, not a match: exposure in stops, a contrast pivot at 0.5, and saturation about luma. Roblox's own interior
   presets sit at ExposureCompensation ~+0.5, a small contrast lift and a small saturation lift
   (docs/research/ROBLOX_LOOK.md item 7); this applies the same three moves to the finished buffer, once, after bloom.
   Values are read from WU_EXPO / WU_CONTRAST / WU_SAT so an A/B is a render, not a rebuild. */
void film_grade_look(uint8_t *rgb, int w, int h, float expo_stops, float contrast, float sat);

#endif
