/* film_post — see film_post.h for the double-gamma trap this module exists to keep in one place. */
#include "../src/wu_f16.h"
#include "film_post.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
/* PROFPP: attribution inside film_post_frame (decode/glow/post_process/grade), WU_PROF-gated
   like PROFBS/PROFST. Print-only; no arithmetic changes. */
static double pp_t0 = 0.0;
#define PROFPP_MS_PER_SEC 1000.0
static void prof_pp(const char *label)
{
    static int on = -1;
    double t = (double)clock() / (double)CLOCKS_PER_SEC;
    if (on < 0) on = getenv("WU_PROF") ? 1 : 0;
    if (on) fprintf(stderr, "PROFPP %-12s %7.2f ms\n", label, (t - pp_t0) * PROFPP_MS_PER_SEC);
    pp_t0 = t;
}
#include <stdlib.h>
#include "../src/wu_glow.h"
#include "../src/wu_post.h"
#include "../src/wu_film.h"
#define PLANAR_AXES 3         /* xyz components */
#define PLANAR_PAR_EPS 1e-12f /* ray/axis parallel epsilon */
#define PLANAR_TAU 6.28318f     /* ripple phase full turn */
#define PLANAR_FAR 1e30f        /* ray/box far sentinels */
#define PLANAR_CHMAX 255.0f     /* display-byte clamp */
#define PLANAR_BANDS 3          /* albedo height bands over the cast AABB */
#define PLANAR_CORNERS 4        /* quad corners */
#define PLANAR_FLOOR_NY 0.9f    /* G-buffer normal.y that counts as floor */
#define PLANAR_MIN_UP 0.001f      /* reflected ray must leave the surface */
#define PLANAR_RAY_EPS 0.002f     /* self-hit offset along the reflected ray */
#define PLANAR_FADE_K 0.12f       /* distance fade of the reflection blend */
#define PLANAR_RIPPLE_KX 1.7f     /* ripple phase rates (per metre) */
#define PLANAR_RIPPLE_KZ 2.3f

/* The exterior value is not a taste: it is what makes the woodland's mean luminance match the reference's, measured with a
   three-point sweep each time the lighting changed. 0.350 measures 87.2 against a 87.1 target — see docs/METER.md. */
#define FILM_POST_WOODS_EXPO 0.283f
/* Night is calibrated separately: the reference night measures 65.9 mean luminance against the day's 87.1, and a
   night rendered at the day exposure came out at 13.8 — four times too dark. */
#define FILM_POST_NIGHT_EXPO 0.682f
/* Shared post constants (values unchanged): the rain hash's 24-bit unit fraction, the
   daylight-street chroma push, and the hue-sector/full-circle degrees. */
#define POST_HASH24         16777216.0f /* 2^24: (hash >> 8) / POST_HASH24 in [0,1) */
#define POST_CHROMA_STREET  1.42f       /* daylight-street chroma push */
#define POST_HUE_SECTOR     60.0f       /* degrees per hue sector */
#define POST_HUE_FULL       360.0f      /* degrees in the hue circle */
#define FP_SHADOW_PULL      0.030f      /* warm-floor pull rate, all channels */
#define FP_CH               3           /* RGB channels per pixel */
#define POST_BYTE_MAX       255.0f      /* byte scale/maximum in the post stages */

float film_post_exposure(int set, int night, float expo_override)
{
    /* WU_EXPO multiplies whatever the shot asked for. Diagnostics only: it is how a set gets its exposure MEASURED
       against the corpus instead of guessed. The rail set rendered at luma 54.9 against a form floor of 65.1 -- the first
       genuinely dark shot this engine made, and the first one out of range. */
    const char *e = getenv("WU_EXPO");
    float mult = (e && *e) ? (float)atof(e) : 1.0f;
    /* THE 0.85 TRIPWIRE IS GONE. It fired only for a shot that asked for exactly 0.85, and no film has ever asked for
       0.85 -- the emitted default was 0.660 -- so the calibrated values below it were unreachable. Now that a document
       CAN set a per-shot exposure, leaving it in would turn the legitimate value 0.85 into a hidden mode three times
       darker than the shot next to it, which is the exact class of bug this file has already produced once. The woods
       calibration lives in the document default (0.660, the value the six films were graded with); the night and woods
       constants below stay as the record of how that number was reached. */
    /* `night` no longer changes the exposure here: the night films are lit and cleared for night by the rig, and a
       second, hidden scale for it is what this file is being cured of. */
    (void)FILM_POST_WOODS_EXPO; (void)FILM_POST_NIGHT_EXPO; (void)night;
    /* THE RAIL AT DUSK. Measured at luma 54.9 against a form floor of 65.1 -- the only shot this engine has produced that
       is outside the corpus on the dark side. Measured up the ramp: x1.6 -> 68.6, x2.0 -> 76.9, x2.4 -> 84.7, with
       clipping flat at 0.3% the whole way (it is dark, so there is nothing to blow out). 2.0 puts it at 76.9, inside the
       form with headroom, and the saturation rises with it (0.421 -> 0.554), which is the other half of what was wrong. */
    if (set == WU_SET_RAIL) return expo_override * 2.0f * mult;
    return expo_override * mult;
}

void film_post_frame(Frame *f, float *lin, int w, int h, int set, int night, float expo, unsigned seed)
{
    /* G-BUFFER PROBE: what actually won this pixel, whichever pipeline drew it. */
    {
        static int px = -1, py = -2;
        if (px == -1) {
            px = py = -2;
            const char *e = getenv("WU_PICK");
            if (e && sscanf(e, "%d,%d", &px, &py) != 2) px = py = -2;
        }
        if (f && f->alb && px >= 0 && px < f->w && py >= 0 && py < f->h) {
            int i = py * f->w + px;
            fprintf(stderr, "PICK gbuf alb %d %d %d z %.3f world %.2f %.2f %.2f at %d,%d\n",
                    f->alb[i * FP_CH], f->alb[i * FP_CH + 1], f->alb[i * FP_CH + 2], (double)f->zb[i],
                    f->gwp ? (double)f->gwp[i * FP_CH] : 0.0, f->gwp ? (double)f->gwp[i * FP_CH + 1] : 0.0,
                    f->gwp ? (double)f->gwp[i * FP_CH + 2] : 0.0, px, py);
            px = -2;
        }
    }
    if (!f || !lin) return;
    pp_t0 = (double)clock() / (double)CLOCKS_PER_SEC;
    /* Decode to linear FIRST. shade_pass already wrote display-referred sRGB; applying ACES to that and encoding again is
       double gamma on top of a tone curve. LUT: the input is a BYTE, so the table is exact (same powf values,
       computed once) where the per-byte powf cost 1.5M calls/frame at 540x960. */
    {
        static float lut[256]; static int lut_init = 0;
        if (!lut_init) {
            for (int i = 0; i < 256; ++i) lut[i] = post_srgb_decode((float)i * (1.0f / POST_BYTE_MAX));
            lut_init = 1;
        }
        for (int p = 0; p < w * h * FP_CH; ++p)
            lin[p] = lut[f->rgb[p]];
    }
    prof_pp("decode");
    if (!getenv("WU_NO_GLOW")) glow_add(f, lin, w * h * FP_CH);   /* probe: glow off */
    prof_pp("glow");

    PostParams pp;
    post_defaults(&pp);
    pp.exposure = film_post_exposure(set, night, expo);
    pp.tonemap = 1;
    /* The bright cyan bar along the character's shoulder was BLOOM, not geometry. The pixel on the row measured
       (113,229,231) against sky (173,211,226) above and torso (1,121,140) below — brighter than BOTH, which no blend
       or lit surface can produce; only an additive term can. A low threshold let the pale sky itself emit, and the
       blur bled it one row into every dark shape below the horizon. Threshold up, strength down: highlights still
       glow, silhouettes stay clean. */
    pp.bloom_threshold = 0.92f;
    pp.bloom_strength = getenv("WU_NO_BLOOM") ? 0.0f : 0.38f;   /* 1.25/0.30 was tried while chasing the chest dashes; it changed the picture and did not
                                    remove them, so it is reverted rather than kept as an unverified change. */
    pp.bloom_radius = 10;
    pp.grain = 0.006f;
    /* SATURATION, calibrated against the corpus rather than by eye. The delivered short measured 0.328 mean
       (max-min)/max; the reference form lives at 0.478 (range 0.354-0.613). Below the bottom of the range is not a taste
       question, it is outside the form. 1.0 = untouched; WU_SAT overrides for measuring, the constant is what ships. */
    /* 1.2, not the 1.9 that would hit the corpus MEAN of 0.478. A pure chroma gain cannot get there: past about 1.8 the
       statistic stops moving (0.459 at 1.9, 0.458 at 2.1, 0.464 at 2.4) while clipped highlights climb from 5% to 18%,
       because once max is 255 the ratio is capped by min alone. The street is grey by albedo -- asphalt covers 40% of the
       frame at (87,75,80), which is a saturation of 0.14 no gain can fix. 1.2 puts the film just inside the form's range
       (0.407) for one point of highlight cost over 1.35, and the rest has to come from albedo -- repainting surface
       colours, which two attempts at (the road constant, the pavement constant) moved by 0.002 between them, so the
       dominant grey is a surface I have not identified yet. That is a census job, not a guess job. */
    /* 1.5 IS A STREET VALUE. It was calibrated on asphalt and brick, where the base is near-neutral and the gain buys
       colour without clipping. On a green woodland a flat 1.5 drives the grass albedo's red and blue to the floor: measured,
       the ground held at (10,182,19) with the street grade already gated off. Other sets get a gain that respects a base
       which is already chromatic. */
    pp.saturation = (!night && (set == WU_SET_CITY || set == WU_SET_RAIL || set == WU_SET_WORKSHOP)) ? 1.5f : 1.12f;
    {
        const char *e = getenv("WU_SAT");
        if (e && *e) pp.saturation = (float)atof(e);
    }
    pp.seed = seed;                      /* quantised upstream, or the grain re-rolls on a held frame */
    post_process(lin, w, h, pp);
    prof_pp("postproc");

    /* THE CHROMA OF THE STREET GRADE WAS APPLIED TO EVERY FILM. The ×1.62 gain is the exposure lift every set was tuned
       against -- gating it off took thelamphill from 85.9 mean luma to 63.1, below the 75 floor -- but the 1.42 chroma push
       and the warm/cool split are authored for daylight asphalt. On a green woodland that stack drove red and blue negative
       and clamped them to zero: measured on themark frame 100 the ground went from a graded (98,178,101) to (0,237,0), with
       192,476 pure-green pixels in the frame -- a neon woodland for a film about a chalk mark. Gain for everyone, chroma for
       the sets it was authored for. */
    const int daylight_street = !night && (set == WU_SET_CITY || set == WU_SET_RAIL || set == WU_SET_WORKSHOP);
    /* ONE GAIN CANNOT SERVE A NIGHT ROOM AND A SUNLIT WOOD. 1.62 is what the night and interior sets were metered with
       (without it thelamphill falls to 63.1, below the 75 floor); a day woodland under a 2.6 key needs less, and at 1.62 it
       metered 148.3 against a 136 ceiling. Day exteriors get 1.35, everything else keeps the metered 1.62. */
    const float gain = (!night && set == WU_SET_WOODS) ? 1.22f : 1.62f;
    if (getenv("WU_POSTDBG")) fprintf(stderr, "post: set %d night %d gain %.2f sat %.2f street %d\n", set, night, (double)gain, (double)pp.saturation, daylight_street);
    for (int p2 = 0; p2 < w * h; ++p2) {
        float r = lin[p2 * FP_CH] * gain, g = lin[p2 * FP_CH + 1] * gain, b = lin[p2 * FP_CH + 2] * gain;
        if (daylight_street) {
            float L = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            /* shadow tint: WARM. Cool shadows were the single biggest palette miss: measured against ref22 our frames
               averaged (61,54,67) and (39,35,53) — blue-violet — while the reference's dark tones are (53,47,42) and
               (14,12,13). Shadows go to a warm brown floor at a 1.00 : 0.89 : 0.79 ratio, which is the reference's. */
            float sh = 1.0f - (L < 1.0f ? L : 1.0f);
            r += FP_SHADOW_PULL * sh * (0.400f - r);
            g += FP_SHADOW_PULL * sh * (0.356f - g);
            b += FP_SHADOW_PULL * sh * (0.316f - b);
            float hi = L * L;                    /* highlight warmth */
            r *= 1.0f + 0.10f * hi;
            g *= 1.0f + 0.03f * hi;
            b *= 1.0f - 0.06f * hi;
            r = L + (r - L) * POST_CHROMA_STREET;             /* chroma: 1.42 measured against the references' 0.39-0.42 */
            g = L + (g - L) * POST_CHROMA_STREET;
            b = L + (b - L) * POST_CHROMA_STREET;
        }
        lin[p2 * FP_CH] = r < 0.0f ? 0.0f : r;
        lin[p2 * FP_CH + 1] = g < 0.0f ? 0.0f : g;
        lin[p2 * FP_CH + 2] = b < 0.0f ? 0.0f : b;
    }
    prof_pp("grade");
    post_encode(lin, f->rgb, w * h);
    prof_pp("encode");
}

/* The opening and closing fade, on DISPLAY bytes and after the grade — a cartoon that cuts from a black frame to a
   lit one at 30 fps reads as a dropout, not as an opening. It lives in the post chain because it is the last thing
   that touches the picture; the host used to carry a copy beside its loop (item 27). */
void film_post_fade(Frame *f, float k)
{
    if (!f || k >= 0.999f) return;
    if (k < 0.0f) k = 0.0f;
    size_t n = (size_t)f->w * f->h * FP_CH;
    for (size_t i = 0; i < n; ++i) f->rgb[i] = (uint8_t)((float)f->rgb[i] * k);
}

/* RAIN, DRAWN NOT SIMULATED. The reference shorts make weather a character: in the 146 s Roblox
   story the whole second half is rain and it does more for the picture than any camera move.
   Geometry rain (thousands of quads) would cost more than the frame; this is a screen-space
   pass over the graded buffer, so it costs one blend per streak. Each streak owns a phase and a
   speed from a hash of its index, so the same rain falls at the same places every render --
   no rand(), and two runs of the same frame are identical. */
static uint32_t rain_hash(uint32_t a)
{
    a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16;
    return a;
}

void film_post_rain(Frame *f, double t, float amount)
{
    if (!f || !f->rgb || amount <= 0.0f) return;
    int w = f->w, h = f->h;
    /* DENSITY IS THE WHOLE LOOK, AND IT WAS 195 STREAKS. `amount * w*h / 2600` gave 195 streaks on a
       720x1280 frame -- one per 47 px of width, which reads as a few scratches, not weather. Measured against
       the reference short (26 shots, 60 s, heavy rain in every one): the streaks are ~1 per 8 px of width,
       two pixels wide, at roughly 40 % opacity, and there are ring ripples on the wet ground underneath them.
       One per 700 px of area is that density; the cap is high enough that a phone-sized frame is never clipped. */
    int n = (int)(amount * (float)(w * h) / 700.0f);
    if (n > 5000) n = 5000;
    /* WET IS A GRADE, NOT JUST STREAKS. In the reference the rain changes the colour of everything
       under it -- the ground goes cool and dark, the distance washes out. Doing it here keeps the
       weather in one place: the same flag that draws the rain also wets the frame. */
    size_t npx = (size_t)w * (size_t)h;
    for (size_t i = 0; i < npx; ++i) {
        uint8_t *q = &f->rgb[i * FP_CH];
        q[0] = (uint8_t)((float)q[0] * 0.87f);
        q[1] = (uint8_t)((float)q[1] * 0.90f);
        q[2] = (uint8_t)((float)q[2] * 0.95f + 6.0f);
    }
    /* STREAK LENGTH FOLLOWS SPEED. Every source on the subject gives the same law -- a 180-degree shutter smears a
       drop over half a frame, so length = speed x frame_time x 0.5, aligned to travel (docs/research/RAIN.md). Here the
       smear was a flat 7.5 % of frame height for every drop, which is why the field read as a texture rather than as
       drops: fast and slow rain drew identical strokes. The x5 is stylisation -- a physically exact 0.5-frame smear is
       0.9-2.2 % of height at these speeds, a hairline, and the reference short's own streaks are much longer than that.
       With the factor, the slowest drop draws 4.6 % and the fastest 10.8 %, mean ~7.4 %: the old look, now correlated. */
    const float shutter = (1.0f / 60.0f) * 5.0f;   /* half-frame shutter, stylised five times for the reference look */
    for (int i = 0; i < n; ++i) {
        uint32_t h1 = rain_hash((uint32_t)i * 2654435761u + 12345u);
        uint32_t h2 = rain_hash((uint32_t)i * 40503u + 977u);
        uint32_t h3 = rain_hash((uint32_t)i * 2246822519u + 7u);
        float x = (float)(h1 >> 8) / POST_HASH24 * (float)w;
        float y0 = (float)(h2 >> 8) / POST_HASH24;
        float speed = 0.55f + 0.75f * ((float)(h3 >> 8) / POST_HASH24);   /* frame heights per second */
        float len = speed * shutter * (float)h;
        float yy = (float)h * (y0 + (float)t * speed);
        yy = fmodf(yy, (float)h + 2.0f * len) - len;                      /* wrap above the frame */
        float dx = -0.20f * len;                                          /* slant: wind from the left */
        float alpha = 0.40f;                                              /* per streak, over the graded RGB */
        /* RAIN DREW THROUGH THE ACTOR. Every streak was composited over the finished frame with one alpha, so a drop
           five metres behind a man two metres from the lens was painted across his face: measured on notforme's contact
           sheet, the streaks crossed the subject at the same brightness as the streaks in open air, which reads as a
           filter over the picture rather than weather in the world. The frame already carries the raster's depth buffer
           (f->zb, smaller = nearer, cleared to 1e30), so a drop has a depth and a pixel nearer than the drop rejects it.
           The depth also sets the alpha, because the far field of drops is not as bright as the near field -- that is
           what turns a flat veil into a volume. */
        uint32_t h4 = rain_hash((uint32_t)i * 1103515245u + 12345u);
        /* WU_RAIN_NODEPTH=1 draws every drop through the scene, which is the pre-depth behaviour and the control for
           counting what the depth test actually removes: with the switch the streaks over a subject are the same density
           as the streaks in the sky behind him, and without it they are not. */
        static int no_depth = -1;
        if (no_depth < 0) no_depth = getenv("WU_RAIN_NODEPTH") != NULL;
        float depth = 1.5f + 40.0f * ((float)(h4 >> 8) / POST_HASH24) * ((float)(h4 >> 8) / POST_HASH24);
        alpha = 0.46f - 0.26f * (depth / 41.5f);                          /* near drops brighter, far drops dimmer */
        for (float s2 = 0.0f; s2 < len; s2 += 1.0f) {
            float px = x + dx * (s2 / len);
            float py = yy + s2;
            int ix = (int)px, iy = (int)py;
            if (ix < 0 || ix >= w || iy < 0 || iy >= h) continue;
            float taper = 1.0f - fabsf(s2 / len - 0.5f) * 1.4f;           /* bright middle, soft ends */
            if (taper <= 0.0f) continue;
            if (f->zb && !no_depth) {
                const float zscene = f->zb[(size_t)iy * (size_t)w + (size_t)ix];
                if (zscene > 0.0f && zscene < depth) continue;            /* the scene is in front of this drop */
            }
            float a2 = alpha * taper;
            uint8_t *q = &f->rgb[((size_t)iy * (size_t)w + (size_t)ix) * FP_CH];
            q[0] = (uint8_t)((float)q[0] * (1.0f - a2) + 236.0f * a2);
            q[1] = (uint8_t)((float)q[1] * (1.0f - a2) + 240.0f * a2);
            q[2] = (uint8_t)((float)q[2] * (1.0f - a2) + POST_BYTE_MAX * a2);
            /* TWO PIXELS, not one: a one-pixel streak disappears into the grain at 720 wide. The second
               column is dimmer, which is what makes it read as a lit drop rather than a hairline. */
            if (ix + 1 < w) {
                uint8_t *q2 = &f->rgb[((size_t)iy * (size_t)w + (size_t)(ix + 1)) * FP_CH];
                float b2 = a2 * 0.55f;
                q2[0] = (uint8_t)((float)q2[0] * (1.0f - b2) + 236.0f * b2);
                q2[1] = (uint8_t)((float)q2[1] * (1.0f - b2) + 240.0f * b2);
                q2[2] = (uint8_t)((float)q2[2] * (1.0f - b2) + POST_BYTE_MAX * b2);
            }
        }
    }
    /* RIPPLE RINGS ON THE GROUND. The reference does not sell rain by the streaks in the air -- it sells it by
       the rings spreading on the wet floor under the character. A ring is an ellipse (perspective squashes it),
       its radius grows with the drop's phase and it fades out as it grows, which is exactly what a splash does.
       Drawn here so the same flag that wets the grade also ripples it. */
    /* One ring per twenty streaks. At n/8 the floor read as polka dots (measured on thegreen frame 680): the
       reference short keeps a few dozen rings on screen at once, not a hundred and forty. */
    const int nr = n / 20;
    for (int i = 0; i < nr; ++i) {
        uint32_t r1 = rain_hash((uint32_t)i * 668265263u + 915u);
        uint32_t r2 = rain_hash((uint32_t)i * 374761393u + 331u);
        uint32_t r3 = rain_hash((uint32_t)i * 1103515245u + 63u);
        float cx = (float)(r1 >> 8) / POST_HASH24 * (float)w;
        /* THE GROUND BAND, NOT THE LOWER HALF. Measured on thegreen frame 615: rings spread over 55-100 % of the
           frame height mostly landed behind the character or off the bottom edge, and the ones that survived were
           5-31 px across -- smaller than the grain. A splash that reads is 20-60 px on a 720x1280 frame, and it
           lives in the band of floor the camera can actually see, which at a close-up is the last quarter. */
        float cy = (float)h * (0.72f + 0.28f * ((float)(r2 >> 8) / POST_HASH24));
        float ph = fmodf((float)t * (0.6f + 0.8f * ((float)(r3 >> 8) / POST_HASH24)) + (float)(r3 & 255) / POST_BYTE_MAX, 1.0f);
        float rad = (0.010f + 0.042f * ph) * (float)h;
        float a_ring = 0.45f * (1.0f - ph);                                          /* fades as it spreads */
        int steps = (int)(rad * 6.6f) + 12;
        for (int k = 0; k < steps; ++k) {
            float ang = 6.2831853f * (float)k / (float)steps;
            float rx2 = cx + cosf(ang) * rad;
            float ry2 = cy + sinf(ang) * rad * 0.30f;                                /* ground plane squash */
            int ix = (int)rx2, iy = (int)ry2;
            if (ix < 0 || ix >= w || iy < 0 || iy >= h) continue;
            uint8_t *q = &f->rgb[((size_t)iy * (size_t)w + (size_t)ix) * FP_CH];
            q[0] = (uint8_t)((float)q[0] * (1.0f - a_ring) + 226.0f * a_ring);
            q[1] = (uint8_t)((float)q[1] * (1.0f - a_ring) + 236.0f * a_ring);
            q[2] = (uint8_t)((float)q[2] * (1.0f - a_ring) + 250.0f * a_ring);
        }
    }
}

void film_post_accent(Frame *f, float hue_deg, float keep_deg, float world)
{
    if (!f || !f->rgb || world >= 1.0f) return;
    size_t npx = (size_t)f->w * (size_t)f->h;
    for (size_t i = 0; i < npx; ++i) {
        uint8_t *q = &f->rgb[i * FP_CH];
        float r = (float)q[0], g = (float)q[1], b = (float)q[2];
        float mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
        float mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
        float d = mx - mn;
        if (mx <= 1.0f || d <= 1.0f) continue;                 /* grey stays grey: nothing to mute */
        /* hue of the pixel, 0..360 */
        float hdeg;
        if (mx == r)      hdeg = POST_HUE_SECTOR * fmodf((g - b) / d, 6.0f);
        else if (mx == g) hdeg = POST_HUE_SECTOR * (((b - r) / d) + 2.0f);
        else              hdeg = POST_HUE_SECTOR * (((r - g) / d) + 4.0f);
        if (hdeg < 0.0f) hdeg += POST_HUE_FULL;
        float dd = fabsf(hdeg - hue_deg);
        if (dd > 180.0f) dd = POST_HUE_FULL - dd;
        if (dd <= keep_deg) continue;                          /* the accent itself is left alone */
        /* outside the accent cone: scale chroma toward the pixel's own luma, harder the further the hue */
        /* The falloff is squared rather than linear. Measured on themark frame 234 with a linear ramp: a brown trunk
           ninety degrees off a green accent only lost 16 % of its chroma, so the frame looked untouched -- the mute has
           to leave the accent cone quickly or it is invisible. Squaring takes that same trunk to 59 % of the way to
           `world`, which is the strength the reference's structure actually needs. */
        float t = (dd - keep_deg) / (180.0f - keep_deg);
        if (t > 1.0f) t = 1.0f;
        t = 1.0f - (1.0f - t) * (1.0f - t);
        float w2 = 1.0f - (1.0f - world) * t;
        float luma = 0.299f * r + 0.587f * g + 0.114f * b;
        q[0] = (uint8_t)(luma + (r - luma) * w2);
        q[1] = (uint8_t)(luma + (g - luma) * w2);
        q[2] = (uint8_t)(luma + (b - luma) * w2);
    }
}

/* PLANAR REFLECTION (route C): for up-facing floor pixels, reflect the view ray
   about the floor normal and raycast the cast AABB; blend the hit colour in.
   Env: WU_PLANAR_REFL = strength 0..1 (unset = off, bit-identical programme),
   WU_PLANAR_RIPPLE = normal wobble amplitude. Runs on shaded bytes pre-post so
   the grade/bloom treat the reflection like any other surface light. */
static int film_planar_ray_box(V3 o, V3 d, V3 lo, V3 hi, float *t_out)
{
    float tmin = 0.0f, tmax = PLANAR_FAR;
    const float oo[PLANAR_AXES] = { o.x, o.y, o.z }, dd[PLANAR_AXES] = { d.x, d.y, d.z };
    const float l2[PLANAR_AXES] = { lo.x, lo.y, lo.z }, h2[PLANAR_AXES] = { hi.x, hi.y, hi.z };
    for (int k = 0; k < PLANAR_AXES; ++k) {
        if (fabsf(dd[k]) < PLANAR_PAR_EPS) { if (oo[k] < l2[k] || oo[k] > h2[k]) return 0; continue; }
        float t1 = (l2[k] - oo[k]) / dd[k], t2 = (h2[k] - oo[k]) / dd[k];
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return 0;
    }
    *t_out = tmin;
    return 1;
}

void film_planar_cast(Frame *f, Cam *cam, const Mesh *m, M4 xform)
{
    const char *es = getenv("WU_PLANAR_REFL");
    if (!es || !f || !cam || !m || m->n < 1 || !f->gnrm || !f->gwp) return;
    const float strength = (float)atof(es);
    if (!(strength > 0.0f)) return;
    const char *er = getenv("WU_PLANAR_RIPPLE");
    const float ripple = er ? (float)atof(er) : 0.0f;
    /* cast AABB + average albedo in world space */
    V3 lo = v3(PLANAR_FAR, PLANAR_FAR, PLANAR_FAR), hi = v3(-PLANAR_FAR, -PLANAR_FAR, -PLANAR_FAR);
    for (int i = 0; i < m->n; ++i) {
        const Quad *q = mesh_at(m, i);
        for (int k = 0; k < PLANAR_CORNERS; ++k) {
            const V3 wp = m4_point(xform, q->v[k]);
            if (wp.x < lo.x) lo.x = wp.x;
            if (wp.y < lo.y) lo.y = wp.y;
            if (wp.z < lo.z) lo.z = wp.z;
            if (wp.x > hi.x) hi.x = wp.x;
            if (wp.y > hi.y) hi.y = wp.y;
            if (wp.z > hi.z) hi.z = wp.z;
        }
    }
    /* Height-banded albedo: a single average colour reads as a muddy shadow;
       three bands (legs / torso / head by world y thirds of the AABB) keep the
       reflection recognisably stacked like the probe's inverted gradient. */
    float band_col[PLANAR_BANDS][PLANAR_AXES] = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } };
    int band_n[PLANAR_BANDS] = { 0, 0, 0 };
    const float band_h = (hi.y > lo.y) ? (hi.y - lo.y) / (float)PLANAR_BANDS : 1.0f;
    for (int i = 0; i < m->n; ++i) {
        const Quad *q = mesh_at(m, i);
        const V3 c0 = m4_point(xform, q->v[0]);
        int bnd = band_h > 0.0f ? (int)((c0.y - lo.y) / band_h) : 1;
        if (bnd < 0) bnd = 0;
        if (bnd >= PLANAR_BANDS) bnd = PLANAR_BANDS - 1;
        band_col[bnd][0] += q->col[0];
        band_col[bnd][1] += q->col[1];
        band_col[bnd][2] += q->col[2];
        band_n[bnd]++;
    }
    for (int bnd = 0; bnd < PLANAR_BANDS; ++bnd)
        if (band_n[bnd] > 0)
            for (int k = 0; k < PLANAR_AXES; ++k) band_col[bnd][k] /= (float)band_n[bnd];
    const int y_lo = band_y0(f), y_hi = band_y1(f);
    for (int y = y_lo; y < y_hi; ++y)
        for (int x = 0; x < f->w; ++x) {
            const size_t i = (size_t)y * (size_t)f->w + (size_t)x;
            if (f->zb[i] >= PLANAR_FAR) continue;
            V3 n = v3(wu_f16_decode(f->gnrm[i * PLANAR_AXES]), wu_f16_decode(f->gnrm[i * PLANAR_AXES + 1]), wu_f16_decode(f->gnrm[i * PLANAR_AXES + 2]));
            if (n.y < PLANAR_FLOOR_NY) continue;
            const V3 P = v3(f->gwp[i * PLANAR_AXES], f->gwp[i * PLANAR_AXES + 1], f->gwp[i * PLANAR_AXES + 2]);
            const V3 vd = vnorm(vsub(P, cam->eye));
            V3 nn = n;
            if (ripple > 0.0f) {
                const float ph = PLANAR_TAU * (P.x * PLANAR_RIPPLE_KX + P.z * PLANAR_RIPPLE_KZ);
                nn = vnorm(v3(n.x + sinf(ph) * ripple, 1.0f, n.z + cosf(ph * PLANAR_RIPPLE_KX) * ripple));
            }
            const V3 rd = vsub(vd, vmul(nn, 2.0f * vdot(vd, nn)));
            if (rd.y <= PLANAR_MIN_UP) continue;
            float t;
            if (!film_planar_ray_box(vadd(P, vmul(rd, PLANAR_RAY_EPS)), rd, lo, hi, &t)) continue;
            const float fade = 1.0f / (1.0f + t * PLANAR_FADE_K);
            const float mixv = strength * fade;
            const V3 hitp = vadd(P, vmul(rd, t));
            int hb = band_h > 0.0f ? (int)((hitp.y - lo.y) / band_h) : 1;
            if (hb < 0) hb = 0;
            if (hb >= PLANAR_BANDS) hb = PLANAR_BANDS - 1;
            if (band_n[hb] == 0) hb = 1;
            for (int k = 0; k < PLANAR_AXES; ++k) {
                const float cur = f->rgb[i * PLANAR_AXES + k];
                float nv = cur + (band_col[hb][k] - cur) * mixv;
                f->rgb[i * PLANAR_AXES + k] = (uint8_t)(nv < 0.0f ? 0 : (nv > PLANAR_CHMAX ? (uint8_t)PLANAR_CHMAX : nv + 0.5f));
            }
        }
}
