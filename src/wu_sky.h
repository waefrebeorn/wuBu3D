/* wu_sky — the backdrop body: a gradient sky and a sun disc, evaluated per background pixel.

   docs/GAPS.md carried this as a capability that does not exist at all: "Sky / backdrop body — nothing. Fog colour
   around a lit box." That is exactly what a wu3d exterior was: the frame's clear colour, darkened by the post stack,
   behind geometry. The references are shot outdoors as often as not — the Moon disc, lit windows on a tower, a
   woodland sky above the treeline — and a frame whose background is one flat colour reads as a studio, not a place.

   So this is a sky *body*, not a skybox texture: a radiance function of the view direction, evaluated where the depth
   buffer says nothing was drawn. Two terms, each with an answer that can be checked without a reference image:

     gradient   — a function of elevation y alone: mix(horizon, zenith) with k = y^gamma above the horizon and
                  mix(horizon, ground) below it. Rotationally symmetric by construction, exact at both poles, so a
                  test can assert the endpoints byte-for-byte and that 64 azimuths at one elevation agree exactly.
     sun disc   — a cone of half-angle `sun_radius` about `sun`. The interesting quantity is the SOLID ANGLE: under
                  uniform sampling of the hemisphere, the fraction of directions inside a cone of half-angle t is
                  exactly (1 - cos t), and (1 - cos t)/2 of the full sphere. That is what `wu_tests_sky_31.c`
                  measures, because it fails loudly if the angular test is wrong, whereas "there is a bright blob"
                  does not.

   The rim is antialiased by a linear ramp of angular half-width `sun_soft`/2, which is the right filter for a disc:
   a pixel straddling the rim is covered by the fraction of its angular width that lies inside, and exactly at the rim
   the coverage is exactly 0.5, so `sky_disc_cover` can be asserted at that value rather than near it.

   Colour space: sRGB levels 0..255, the space `shade_pixel` already writes (`shade_pass` -> `to8`). A sky colour given
   in linear light and encoded here would be graded twice by the post stack; giving it in display space means the demo's
   LUT and grade treat the sky the way they treat every other pixel.
*/
#ifndef WU_WU_SKY_H
#define WU_WU_SKY_H

#include "wu_math.h"
#include "wu_frame.h"
#include "wu_camera.h"
#include "wu_film.h"     /* FilmSky: the record's copy of these numbers, converted below */

typedef struct {
    V3    zenith;      /* sRGB levels at y = +1 */
    V3    horizon;     /* sRGB levels at y = 0 */
    V3    ground;      /* sRGB levels at y = -1 (below-horizon haze, not a ground plane) */
    float gamma;       /* elevation exponent: k = |y|^gamma. 1 is linear; below 1 lifts the band at the horizon */
    V3    sun;         /* direction TOWARD the disc, world space. Normalised on use; zero means "no disc" */
    float sun_radius;  /* angular radius, radians */
    float sun_soft;    /* angular width of the antialiased rim, radians. 0 = a hard edge (cover is 0 or 1) */
    V3    sun_col;     /* sRGB levels at the disc centre */
    float glow;        /* peak level added at the disc centre by the halo */
    float glow_pow;    /* halo falloff: glow * cos^k of the angle to the sun */
    float strength;    /* 0..1: how much of the sky replaces what is behind. 0 is a no-op, 1 is the sky itself */
} Sky;

/* A dusk exterior: blue zenith, warm haze at the horizon, a low sun. Every field named, no hidden defaults. */
void sky_default(Sky *s);

/* The same look as a FILM RECORD, so a shot can carry a backdrop. `on` is left 0: a record that says nothing about its
   sky must render exactly the film it did before this field existed, which is what keeps every baseline hash still and
   forces a caller to opt in. The C description and the Lua binding both start here, so the two records cannot drift
   apart on the values neither of them states. */
void sky_film_default(FilmSky *fs);

/* Record -> pass. Returns 0 when the shot has no sky (off, or strength <= 0), so the caller branches on this and never
   runs a pass that would write no bytes. On success every Sky field is filled from the record; nothing is inherited
   from a previous shot. */
int sky_from_film(const FilmSky *fs, Sky *out);

/* The gradient alone — no disc, no halo. A function of elevation only. */
V3 sky_gradient(const Sky *s, V3 dir);

/* Disc coverage in 0..1. Exactly 0.5 on the rim when sun_soft > 0. 0 when there is no sun direction. */
float sky_disc_cover(const Sky *s, V3 dir);

/* The composed radiance the pass writes: gradient, disc, halo. sRGB levels 0..255, clamped. */
V3 sky_radiance(const Sky *s, V3 dir);

/* The unit direction through the centre of pixel (x, y) — the same convention `cam_project` uses (pixel centres at
   x + 0.5, y + 0.5, y down). Published so a test can compare a written pixel against the ray it claims to be. */
V3 sky_ray(const Cam *cam, int x, int y);

typedef struct {
    long   pixels;     /* background pixels written this call */
    long   covered;    /* pixels with geometry, left untouched */
    long   disc;       /* written pixels whose disc coverage was >= 0.5 */
    double lum_sum;    /* sum of the written luminance (Rec.709 on the levels), for a mean */
} SkyStats;

/* Fill every pixel whose depth is still the far plane. Returns `pixels`. Bands are honoured (y0/y1), so this can be
   called per row band like `shade_pass`. A frame with no depth buffer is refused with one printed line, not a crash. */
int sky_apply(Frame *f, const Cam *cam, const Sky *s, SkyStats *st);

#endif /* WU_WU_SKY_H */
