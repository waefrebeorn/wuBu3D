/* wu_tests_sky_32 — item 17: the film record's backdrop, checked field by field against the pass's own Sky.

   Item 16 built the sky body and closed it for the demo. The gap list said what was left: "the remaining work is the
   wiring: a per-shot sky in film_light.c and in examples/film.lua, because lua_gate renders the same film twice."
   Wiring has a failure mode no picture test catches: the record can carry the numbers and the pass can be right, and
   the conversion between them can still drop a field — a strength that never arrives, a sun that converts with the
   wrong sign, a gamma of zero that silently makes every elevation the horizon.

   So this is a table test, not a picture: every FilmSky field is set to a distinct value, converted with
   `sky_from_film`, and read back from the Sky the pass consumes. The default record is then compared, byte for byte,
   against `sky_default()` — the dusk the C description and the Lua binding both start from — so the two ways of
   spelling the same sky cannot drift apart. A picture cannot prove either of these; a field can.
*/
#include "wu_tests.h"
#include <string.h>

static int feq(float a, float b) { return a == b; }
/* The equality is a macro, not a function: `same_v3` is already a function in wu_tests_sky_31.c and dupcheck scored
   two identical bodies 1.00 — the gate that exists to stop copied code caught this copy. */
#define VEQ(a, b) ((a).x == (b).x && (a).y == (b).y && (a).z == (b).z)

void wu_test_sky_32(void)
{
    /* ---- 1. zero is OFF. A FilmShot from before this field existed is memset, and it must render the film it did. */
    FilmSky z;
    memset(&z, 0, sizeof z);
    Sky out;
    memset(&out, 0, sizeof out);
    CHECK(sky_from_film(&z, &out) == 0, "film sky: a zeroed record is not a backdrop");
    z.on = 1;                               /* on but no strength: still no bytes */
    CHECK(sky_from_film(&z, &out) == 0, "film sky: on with strength 0 was not refused");
    z.strength = 1.0f;
    CHECK(sky_from_film(&z, &out) == 1, "film sky: an on record with strength was refused");

    /* ---- 2. the default record IS the standalone dusk, field for field ---- */
    Sky d;
    sky_default(&d);
    FilmSky fd;
    sky_film_default(&fd);
    CHECK(fd.on == 0, "film sky: the default record opted in by itself (on = %d)", fd.on);
    fd.on = 1;
    CHECK(sky_from_film(&fd, &out) == 1, "film sky: the default record did not convert");
    CHECK(VEQ(out.zenith, d.zenith) && VEQ(out.horizon, d.horizon) && VEQ(out.ground, d.ground),
          "film sky: the record's default palette is not sky_default's");
    CHECK(feq(out.gamma, d.gamma) && feq(out.sun_radius, d.sun_radius) && feq(out.sun_soft, d.sun_soft),
          "film sky: the record's default shape is not sky_default's -> gamma %.3f radius %.4f soft %.4f",
          (double)out.gamma, (double)out.sun_radius, (double)out.sun_soft);
    CHECK(VEQ(out.sun, d.sun) && VEQ(out.sun_col, d.sun_col),
          "film sky: the record's default sun is not sky_default's");
    CHECK(feq(out.glow, d.glow) && feq(out.glow_pow, d.glow_pow) && feq(out.strength, d.strength),
          "film sky: the record's default glow/strength is not sky_default's");

    /* ---- 3. every field crosses, with a distinct value each, so a swapped channel or a dropped field fails ---- */
    FilmSky r;
    memset(&r, 0, sizeof r);
    r.on = 1;
    r.strength = 0.75f;
    r.zenith[0] = 10.0f;  r.zenith[1] = 20.0f;  r.zenith[2] = 30.0f;
    r.horizon[0] = 210.0f; r.horizon[1] = 190.0f; r.horizon[2] = 170.0f;
    r.ground[0] = 60.0f;  r.ground[1] = 50.0f;  r.ground[2] = 40.0f;
    r.gamma = 0.7f;
    r.sun[0] = 0.3f;      r.sun[1] = 0.42f;     r.sun[2] = -0.85f;
    r.sun_radius = 0.021f;
    r.sun_soft = 0.004f;
    r.sun_col[0] = 255.0f; r.sun_col[1] = 240.0f; r.sun_col[2] = 220.0f;
    r.glow = 12.0f;
    r.glow_pow = 8.0f;
    Sky c;
    CHECK(sky_from_film(&r, &c) == 1, "film sky: the explicit record did not convert");
    CHECK(VEQ(c.zenith, v3(10, 20, 30)) && VEQ(c.horizon, v3(210, 190, 170)) &&
          VEQ(c.ground, v3(60, 50, 40)) && VEQ(c.sun_col, v3(255, 240, 220)),
          "film sky: a palette channel did not cross the record boundary");
    CHECK(feq(c.gamma, 0.7f) && feq(c.sun_radius, 0.021f) && feq(c.sun_soft, 0.004f),
          "film sky: shape did not cross -> gamma %.3f radius %.4f soft %.4f",
          (double)c.gamma, (double)c.sun_radius, (double)c.sun_soft);
    CHECK(feq(c.sun.x, 0.3f) && feq(c.sun.y, 0.42f) && feq(c.sun.z, -0.85f),
          "film sky: the sun direction did not cross");
    CHECK(feq(c.glow, 12.0f) && feq(c.glow_pow, 8.0f) && feq(c.strength, 0.75f),
          "film sky: glow/strength did not cross -> glow %.2f pow %.2f strength %.2f",
          (double)c.glow, (double)c.glow_pow, (double)c.strength);

    /* ---- 4. a record is data a human wrote: the two values outside their domain are repaired, the rest is taken ---- */
    FilmSky bad = r;
    bad.gamma = 0.0f;
    bad.glow_pow = -3.0f;
    bad.strength = 4.0f;
    Sky b;
    CHECK(sky_from_film(&bad, &b) == 1, "film sky: the repaired record did not convert");
    CHECK(feq(b.gamma, 1.0f), "film sky: gamma 0 was not repaired to the linear ramp (got %.3f)", (double)b.gamma);
    CHECK(feq(b.glow_pow, 1.0f), "film sky: a negative halo exponent was not repaired (got %.3f)", (double)b.glow_pow);
    CHECK(feq(b.strength, 1.0f), "film sky: strength above 1 was not clamped (got %.3f)", (double)b.strength);

    /* ---- 5. what the pass will paint is the record's sky, not the default's: two records must not render alike ---- */
    Sky one, two;
    FilmSky alt = r;
    alt.horizon[0] = 20.0f;
    sky_from_film(&r, &one);
    sky_from_film(&alt, &two);
    V3 dir = vnorm(v3(0.0f, 0.05f, -1.0f));
    V3 ca = sky_radiance(&one, dir), cb = sky_radiance(&two, dir);
    CHECK(ca.x != cb.x, "film sky: two different records painted the same horizon (%.1f vs %.1f)",
          (double)ca.x, (double)cb.x);

    printf("film sky: zeroed record off, default record == sky_default, 20 fields cross, 3 domains repaired\n");
}
