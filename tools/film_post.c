/* film_post — see film_post.h for the double-gamma trap this module exists to keep in one place. */
#include "film_post.h"
#include "../src/wu_glow.h"
#include "../src/wu_post.h"
#include "../src/wu_film.h"

/* The exterior value is not a taste: it is what makes the woodland's mean luminance match the reference's, measured with a
   three-point sweep each time the lighting changed. 0.350 measures 87.2 against a 87.1 target — see docs/METER.md. */
#define FILM_POST_WOODS_EXPO 0.283f
/* Night is calibrated separately: the reference night measures 65.9 mean luminance against the day's 87.1, and a
   night rendered at the day exposure came out at 13.8 — four times too dark. */
#define FILM_POST_NIGHT_EXPO 0.682f

float film_post_exposure(int set, int night, float expo_override)
{
    if (set == WU_SET_WOODS && expo_override == 0.85f)   /* 0.85 is the engine default */
        return night ? FILM_POST_NIGHT_EXPO : FILM_POST_WOODS_EXPO;
    return expo_override;
}

void film_post_frame(Frame *f, float *lin, int w, int h, int set, int night, float expo, unsigned seed)
{
    if (!f || !lin) return;
    /* Decode to linear FIRST. shade_pass already wrote display-referred sRGB; applying ACES to that and encoding again is
       double gamma on top of a tone curve. */
    for (int p = 0; p < w * h * 3; ++p)
        lin[p] = post_srgb_decode((float)f->rgb[p] * (1.0f / 255.0f));
    glow_add(f, lin, w * h * 3);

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
    pp.bloom_strength = 0.38f;
    pp.bloom_radius = 10;
    pp.grain = 0.006f;
    pp.seed = seed;                      /* quantised upstream, or the grain re-rolls on a held frame */
    post_process(lin, w, h, pp);

    /* DAYLIGHT GRADE. Every street frame was rendered neutral, and neutral daylight in a linear tonemap reads as
       grey-blue: the references are warm — orange brick, gold sun, violet shadow. This is a lift/gamma/gain look
       applied to linear: warm the highlights, cool and slightly lift the shadows, and add ~15% saturation. It is a
       grade, not a relight, so it costs one pass over the pixels and no render time. */
    {
        for (int p2 = 0; p2 < w * h; ++p2) {
            /* 1.28 gain: every street frame measured 40-60 mean luma against the references' 90-120, so the films read
               underexposed next to them. Gain first, then the look, so the grade is not fighting the exposure. */
            float r = lin[p2 * 3] * 1.28f, g = lin[p2 * 3 + 1] * 1.28f, b = lin[p2 * 3 + 2] * 1.28f;
            float L = 0.2126f * r + 0.7152f * g + 0.0722f * b;
            /* shadow tint: cool, with a small lift so black cloth is not a hole */
            float sh = 1.0f - (L < 1.0f ? L : 1.0f);
            r += 0.012f * sh * (0.4f - r);
            g += 0.010f * sh * (0.5f - g);
            b += 0.022f * sh * (1.0f - b);
            /* highlight warmth */
            float hi = L * L;
            r *= 1.0f + 0.10f * hi;
            g *= 1.0f + 0.03f * hi;
            b *= 1.0f - 0.06f * hi;
            /* saturation */
            r = L + (r - L) * 1.16f;
            g = L + (g - L) * 1.16f;
            b = L + (b - L) * 1.16f;
            lin[p2 * 3] = r < 0.0f ? 0.0f : r;
            lin[p2 * 3 + 1] = g < 0.0f ? 0.0f : g;
            lin[p2 * 3 + 2] = b < 0.0f ? 0.0f : b;
        }
    }
    post_encode(lin, f->rgb, w * h);
}
