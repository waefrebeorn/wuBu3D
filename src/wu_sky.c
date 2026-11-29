/* wu_sky implementation — see wu_sky.h for why the gradient and the disc are checked as laws, not as pictures. */
#define _POSIX_C_SOURCE 200809L
#include "wu_sky.h"
#include <stdio.h>
#include <string.h>

/* The far plane the rasteriser and frame_clear use. A pixel at or past it received no geometry. */
#define SKY_FAR 1e29f

/* Linear ramp with EXACT endpoints. `a + (b - a) * t` is right in the middle and can be one ulp off at t == 1;
   the whole point of the endpoint test is that zenith and horizon come back bit-identical, so the ends are
   branched rather than trusted to round. */
static float ramp(float a, float b, float t)
{
    return t <= 0.0f ? a : (t >= 1.0f ? b : a + (b - a) * t);
}

void sky_default(Sky *s)
{
    if (!s) return;
    s->zenith   = v3( 46.0f,  84.0f, 150.0f);
    s->horizon  = v3(206.0f, 178.0f, 156.0f);   /* warm haze: the horizon of a dusk is not the zenith, and not grey */
    s->ground   = v3( 58.0f,  52.0f,  50.0f);
    s->gamma    = 0.55f;
    /* Low and to the right of the demo's camera axis: 9.5 deg right, 14 deg up, inside a 46 deg vertical frame whose
       horizontal half-angle at 9:16 is 13.4 deg. The first value was (0.42, 0.22, -0.88) — 26 deg right, off the side
       of the frame, and the demo printed "disc 0 px". A sun that is never in shot is not a backdrop. */
    s->sun      = v3(0.16f, 0.24f, -0.96f);
    s->sun_radius = 0.021f;      /* 1.2 deg: the real sun is 0.27 deg, which is sub-pixel in a 540-wide frame */
    s->sun_soft   = 0.004f;
    s->sun_col  = v3(255.0f, 236.0f, 206.0f);
    s->glow       = 26.0f;
    s->glow_pow   = 24.0f;
    s->strength   = 1.0f;
}

V3 sky_gradient(const Sky *s, V3 dir)
{
    V3 d = vnorm(dir);                     /* a zero direction has no elevation; vnorm's fallback is +y */
    float y = clampf(d.y, -1.0f, 1.0f);
    float g = s->gamma > 0.0f ? s->gamma : 1.0f;
    float k = powf(fabsf(y), g);
    V3 pole = y >= 0.0f ? s->zenith : s->ground;
    return v3(ramp(s->horizon.x, pole.x, k),
              ramp(s->horizon.y, pole.y, k),
              ramp(s->horizon.z, pole.z, k));
}

float sky_disc_cover(const Sky *s, V3 dir)
{
    if (vlen(s->sun) < 1e-9f) return 0.0f;          /* no direction, no disc — not a disc at the nadir */
    V3 d = vnorm(dir);
    V3 sun = vnorm(s->sun);
    float cs = clampf(vdot(d, sun), -1.0f, 1.0f);
    float ang = acosf(cs);
    float half = 0.5f * s->sun_soft;
    if (s->sun_soft <= 0.0f) return ang <= s->sun_radius ? 1.0f : 0.0f;
    if (ang <= s->sun_radius - half) return 1.0f;
    if (ang >= s->sun_radius + half) return 0.0f;
    /* Linear in ANGLE, not in cos: a disc's edge is a line in the sky, and a pixel's footprint is a small angular
       square. Exactly 0.5 at ang == sun_radius, which is the value the rim test asserts. */
    return (s->sun_radius - ang) / s->sun_soft + 0.5f;
}

/* gradient -> disc -> halo, the order the pass composes them in. Returns the coverage it used. */
static V3 sky_sample(const Sky *s, V3 dir, float *cover_out)
{
    V3 d = vnorm(dir);
    V3 c = sky_gradient(s, d);
    float cov = sky_disc_cover(s, d);
    if (cov > 0.0f) {
        c.x = ramp(c.x, s->sun_col.x, cov);
        c.y = ramp(c.y, s->sun_col.y, cov);
        c.z = ramp(c.z, s->sun_col.z, cov);
    }
    if (s->glow > 0.0f && vlen(s->sun) > 1e-9f) {
        float cs = clampf(vdot(d, vnorm(s->sun)), 0.0f, 1.0f);
        float g = s->glow * powf(cs, s->glow_pow > 0.0f ? s->glow_pow : 1.0f);
        c.x += g; c.y += g; c.z += g;
    }
    c.x = clampf(c.x, 0.0f, 255.0f);
    c.y = clampf(c.y, 0.0f, 255.0f);
    c.z = clampf(c.z, 0.0f, 255.0f);
    if (cover_out) *cover_out = cov;
    return c;
}

V3 sky_radiance(const Sky *s, V3 dir)
{
    return sky_sample(s, dir, NULL);
}

V3 sky_ray(const Cam *cam, int x, int y)
{
#ifdef WU_SKY_NO_RAY
    /* The negative control: the sky as a flat plate of the camera's forward colour — what a "clear colour" is. Every
       pixel of the frame then gets one radiance, so the gradient across the frame and the disc's position both fail
       while the pure-function tests still pass. `make skyctl` runs it. */
    (void)x; (void)y;
    return cam->fwd;
#endif
    /* Inverse of cam_project: sx = cx + vx*f/vz, sy = cy - vy*f/vz, pixel centres at (x + 0.5, y + 0.5). */
    float vx = ((float)x + 0.5f - cam->cx) / cam->f;
    float vy = (cam->cy - ((float)y + 0.5f)) / cam->f;
    return vnorm(v3(cam->right.x * vx + cam->up.x * vy + cam->fwd.x,
                    cam->right.y * vx + cam->up.y * vy + cam->fwd.y,
                    cam->right.z * vx + cam->up.z * vy + cam->fwd.z));
}

int sky_apply(Frame *f, const Cam *cam, const Sky *s, SkyStats *st)
{
    if (st) memset(st, 0, sizeof(*st));
    if (!f || !cam || !s) return 0;
    if (!f->zb) {
        /* One printed line rather than a segment fault: a forward frame built by hand can have no depth buffer, and
           "the sky filled nothing" is a readable outcome while a crash is not. */
        fprintf(stderr, "wu_sky: frame has no depth buffer — sky_apply needs zb to know what is background\n");
        return 0;
    }
    if (s->strength <= 0.0f) return 0;

    float k = clampf(s->strength, 0.0f, 1.0f);
    int y0 = band_y0(f), y1 = band_y1(f), w = f->w;
    long written = 0, covered = 0, disc = 0;
    double lum = 0.0;
    for (int y = y0; y < y1; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            if (f->zb[i] < SKY_FAR) { covered++; continue; }
            float cov = 0.0f;
            V3 c = sky_sample(s, sky_ray(cam, x, y), &cov);
            uint8_t *p = f->rgb + i * 3;
            if (k >= 1.0f) {
                p[0] = to8(c.x); p[1] = to8(c.y); p[2] = to8(c.z);
            } else {
                p[0] = to8(ramp((float)p[0], c.x, k));
                p[1] = to8(ramp((float)p[1], c.y, k));
                p[2] = to8(ramp((float)p[2], c.z, k));
            }
            written++;
            if (cov >= 0.5f) disc++;
            lum += 0.2126 * (double)p[0] + 0.7152 * (double)p[1] + 0.0722 * (double)p[2];
        }
    }
    if (st) {
        st->pixels = written; st->covered = covered; st->disc = disc; st->lum_sum = lum;
    }
    return (int)written;
}
