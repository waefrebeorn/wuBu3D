/* film_post — the frame's post chain, from the shaded buffer to display-ready bytes.

   Split out of film_cut, which had the timeline, the set, the lighting, the post chain and the encoder inside one `main`.
   The post chain is the part with a rule that is easy to get wrong and expensive to get wrong twice: `shade_pass` writes
   DISPLAY-referred sRGB, so feeding it straight into `post_process` applies ACES and then encodes sRGB again. The first
   render came out a grey wash that way — a clear colour of 34/255 arrived at 89.

   It also owns the calibrated exposure, because that number is a property of the post chain, not of the timeline: each
   time the lighting changed, the value had to be re-measured (see docs/METER.md).
   Self-contained: the frame, the post parameters and the glow buffer, nothing else. */
#ifndef FILM_POST_H
#define FILM_POST_H

#include "../src/wu_frame.h"

/* The exposure a set renders at when the caller has not asked for a specific one. Exteriors are calibrated against the
   reference's measured mean luminance; interiors keep the engine default. */
float film_post_exposure(int set, int night, float expo_override);

/* Decode the shaded buffer to linear, composite the emissive buffer, tonemap, grade and encode back into `f->rgb`.
   `lin` is scratch of w*h*3 floats owned by the caller (allocated once, not per frame). */
void film_post_frame(Frame *f, float *lin, int w, int h, int set, int night, float expo, unsigned seed);

/* Multiply the display bytes by k (1.0 is a no-op): the opening and closing fade, applied after the grade. */
void film_post_fade(Frame *f, float k);

#endif
void film_post_rain(Frame *f, double t, float amount);
