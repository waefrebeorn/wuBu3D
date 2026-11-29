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
#define FILM_POST_NIGHT_EXPO 0.688f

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
    pp.bloom_threshold = 0.42f;
    pp.bloom_strength = 0.55f;
    pp.bloom_radius = 10;
    pp.grain = 0.006f;
    pp.seed = seed;                      /* quantised upstream, or the grain re-rolls on a held frame */
    post_process(lin, w, h, pp);
    post_encode(lin, f->rgb, w * h);
}
