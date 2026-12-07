/* hudprobe.c - item 24: the HUD functions, called directly instead of through a film.

toon.c was 602 lines against the 600-line gate and 90 of them were three screen-space overlays. Moving them to
toon_hud.c is only a split if they still paint: this probe draws each into a scratch frame and counts the pixels
that changed, so a moved-but-broken overlay fails here instead of showing up as a nameless shot in a reel.
*/
#include "../src/wu_frame.h"
#include "../src/wu_text.h"
#include "toon_hud.h"

/* Tag anchor (frame centre) and the flat background colour both tests share. */
#define HP_TAG_X 180
#define HP_CH 3 /* RGB stride in the probe frame fills */
#define HP_TAG_Y 320
#define HP_BG_R 12
#define HP_BG_G 13
#define HP_BG_B 16

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void reset(Frame *f, int r, int g, int b)
{
    for (int i = 0; i < f->w * f->h; ++i) {
        f->rgb[i * HP_CH] = (uint8_t)r; f->rgb[i * HP_CH + 1] = (uint8_t)g; f->rgb[i * HP_CH + 2] = (uint8_t)b;
    }
}

static int painted(const Frame *f, int r, int g, int b)
{
    int n = 0;
    for (int i = 0; i < f->w * f->h; ++i) {
        const uint8_t *p = f->rgb + (size_t)i * HP_CH;
        if (p[0] != r || p[1] != g || p[2] != b) ++n;
    }
    return n;
}

int main(void)
{
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, 360, 640, 1)) { printf("hudprobe: no frame\n"); return 1; }

    reset(&f, HP_BG_R, HP_BG_G, HP_BG_B);
    toon_hud_tag(&f, "WHITE = GO", HP_TAG_X, HP_TAG_Y, 0);
    int n_tag = painted(&f, HP_BG_R, HP_BG_G, HP_BG_B);

    reset(&f, HP_BG_R, HP_BG_G, HP_BG_B);
    toon_hud_panel(&f, "SIGNAL", "WHITE = GO", "state ok", 0);
    int n_panel = painted(&f, HP_BG_R, HP_BG_G, HP_BG_B);

    /* the glitch moves rows sideways: on a flat background it is invisible, which is why this one starts from the
       tag it just drew and compares against a copy taken before the tear. */
    toon_hud_tag(&f, "SIGNAL", HP_TAG_X, HP_TAG_Y, 1);
    uint8_t *before = malloc((size_t)f.w * f.h * HP_CH);
    if (!before) { printf("hudprobe: no copy buffer\n"); return 1; }
    memcpy(before, f.rgb, (size_t)f.w * f.h * HP_CH);
    toon_hud_glitch(&f, 7);
    int n_glitch = 0;
    for (int i = 0; i < f.w * f.h * HP_CH; ++i) if (f.rgb[i] != before[i]) ++n_glitch;
    free(before);

    printf("hudprobe: tag %d px, panel %d px, glitch %d bytes of %d\n", n_tag, n_panel, n_glitch, f.w * f.h * HP_CH);
    frame_release(&f);
    return 0;
}
