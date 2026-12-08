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
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"

/* The exposure a set renders at when the caller has not asked for a specific one. Exteriors are calibrated against the
   reference's measured mean luminance; interiors keep the engine default. */
float film_post_exposure(int set, int night, float expo_override);

/* Decode the shaded buffer to linear, composite the emissive buffer, tonemap, grade and encode back into `f->rgb`.
   `lin` is scratch of w*h*3 floats owned by the caller (allocated once, not per frame). */
void film_post_frame(Frame *f, float *lin, int w, int h, int set, int night, float expo, unsigned seed);
/* Planar reflection (route C, docs/research/PLANAR_REFLECTION.md): env-gated
   (WU_PLANAR_REFL strength, WU_PLANAR_RIPPLE); no-op when unset. Reflects the
   cast mesh (one AABB) in up-facing floor pixels of the shaded frame. */
void film_planar_cast(Frame *f, Cam *cam, const Mesh *m, M4 xform);

/* Multiply the display bytes by k (1.0 is a no-op): the opening and closing fade, applied after the grade. */
void film_post_fade(Frame *f, float k);

#endif
void film_post_rain(Frame *f, double t, float amount);
/* ONE ACCENT HUE, THE REST MUTED. The genre's own colour discipline (see docs/research/ACCENT.md): the plot-critical
   prop owns the only saturated colour in a muted frame -- the reference short is 26 shots of grey-blue rain with a
   yellow raincoat, barrel, car, tunnel and cup as the only saturated thing in every one. Without an engine door for it,
   every film saturates uniformly and none can say "this object is the story". `hue_deg` is the accent in degrees
   (0 = red, 120 = green); pixels within `keep_deg` of it keep their saturation, everything else is scaled toward
   `world` (1.0 = untouched, 0.5 = half). Opt-in: a film that does not set TOON_ACCENT_DEG is pixel-identical. */
void film_post_accent(Frame *f, float hue_deg, float keep_deg, float world);
