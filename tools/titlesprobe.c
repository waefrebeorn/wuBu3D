/* titlesprobe.c - item 25: the title devices, called directly instead of through a film.

   The caption block, the three tag plates and the diagnostic panel left toon.c (621 lines against a 600-line gate,
   43 of them that block) for toon_titles.c. A move is only a move if the device still paints: this probe draws each
   into a blank frame and counts the pixels that changed.

   Built twice. The default build has TOON_TAG_PLATES=0 and TOON_HUD_PANEL=0 - the shipped configuration, because the
   references carry bare captions and no floating labels - so asked for tags it must paint NOTHING. The second build
   (-DTOON_TAG_PLATES=1 -DTOON_HUD_PANEL=1) is the same call with the switches on, so the off path is proven off and
   the on path is proven live instead of being dead code nobody compiles.
*/
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"
#include "toon_titles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BG_R 12
#define BG_G 13
#define BG_B 16
#define TP_W 360       /* probe frame: alloc and camera must agree */
#define TP_H 640
#define TP_HEAD_Y 1.62f /* both heads at chest-height framing */
#define TP_CH 3 /* RGB stride in the probe frame fills */

static void blank(Frame *f)
{
    for (int i = 0; i < f->w * f->h; ++i) {
        f->rgb[i * TP_CH] = BG_R; f->rgb[i * TP_CH + 1] = BG_G; f->rgb[i * TP_CH + 2] = BG_B;
    }
}

static int painted(const Frame *f)
{
    int n = 0;
    for (int i = 0; i < f->w * f->h; ++i) {
        const uint8_t *p = f->rgb + (size_t)i * TP_CH;
        if (p[0] != BG_R || p[1] != BG_G || p[2] != BG_B) ++n;
    }
    return n;
}

int main(void)
{
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, TP_W, TP_H, 1)) { printf("titlesprobe: no frame\n"); return 1; }

    /* A two-shot held at chest height, the way a caption frame is framed: both heads on screen, so a plate asked for
       would land on one of them. */
    Cam cam = cam_make(v3(0.0f, 1.55f, 2.4f), v3(0.0f, 1.50f, 0.0f), 40.0f, TP_W, TP_H);

    ToonTitles q;
    memset(&q, 0, sizeof q);
    q.cam = &cam;
    q.a = v3(-0.35f, TP_HEAD_Y, 0.0f);
    q.b = v3( 0.35f, TP_HEAD_Y, 0.0f);
    q.c = v3( 0.00f, 1.20f, -0.8f);
    q.tag_a = "JAMES";
    q.tag_b = "WUBU";
    q.tag_c = "SIGNAL";
    q.panel = "SIGNAL|WHITE = GO|state ok";

    blank(&f); q.cap = NULL;
    int n_none = toon_titles_draw(&f, &q);
    int px_none = painted(&f);

    blank(&f); q.cap = "white means go";
    int n_cap = toon_titles_draw(&f, &q);
    int px_cap = painted(&f);

    blank(&f); q.cap = NULL;
    ToonTitles d = q;
    d.tag_a = d.tag_b = d.tag_c = NULL;
    d.panel = NULL;
    int n_dry = toon_titles_draw(&f, &d);
    int px_dry = painted(&f);

    printf("titlesprobe: caption %d px (%d device), tags+panel %d px (%d devices), empty %d px (%d devices) of %d\n",
           px_cap, n_cap, px_none, n_none, px_dry, n_dry, f.w * f.h);
    frame_release(&f);
    return 0;
}
