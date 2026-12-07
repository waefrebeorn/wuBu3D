/* capprobe -- how many pixels a caption card actually occupies, without rendering a film.

   Every caption defect this tree has had was argued from a contact sheet: a frame sampled at one instant, read by eye, and
   a conclusion drawn about a device that changes on the beat. The plate overflow found on NOT FOR ME ("THE BOARD SAID
   9:40" running off both edges of a 720 px frame) could not be settled that way, and rendering a whole shot to test one
   number costs ten minutes because the shot planner reframes every shot before it draws one.

   This draws the caption onto a blank frame at the film's own size and measures the ink: left and right margins, cap
   height, and whether the card touches an edge. Milliseconds, no scene, no camera.

   usage: capprobe "<card>" [w] [h] [max_frac_h] [max_frac_w]
          capprobe --style=card|word "<card>" ...

   exit: 0 if the ink clears a 12 px margin on both sides, 1 if it does not.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wu_frame.h"
#include "toon_titles.h"

/* Unset-margin sentinel: globals and per-run locals must agree on "no probe yet". */
#define CP_UNSET_MARGIN 9999
#define CP_CH 3

static int capprobe_last_l = CP_UNSET_MARGIN, capprobe_last_r = CP_UNSET_MARGIN;   /* margins of the last probe, read by probe_header */

static void fill(Frame *f, unsigned char v)
{
    memset(f->rgb, v, (size_t)f->w * (size_t)f->h * CP_CH);
}

static int probe_one(const char *cap, int w, int h, int card, float mh, float mw, int quiet);

static int probe_header(const char *path, int card, float mh, float mw)
{
    FILE *fp = fopen(path, "r");
    if (!fp) { printf("capprobe: cannot read %s\n", path); return 2; }
    /* THE THREE LONGEST CARDS, not every card. The widest string is the one that can overflow, and a full pass costs
       240 ms a card because the outline routine is quadratic in cap height -- 46 cards of one header took 11 s, and
       twenty-one headers did not finish inside a five-minute command. */
    static char best[3][256];
    static size_t bestlen[3] = { 0, 0, 0 };
    char line[512];
    int n = 0, inword = 0;
    while (fgets(line, sizeof line, fp)) {
        /* ONLY THE TABLE THE HUD DRAWS. TOON_CAPTION holds the script's whole sentences and is not set on screen; the
           first pass measured those (38 characters, fitted to 0.025 of the frame) and reported a size no viewer sees. */
        if (strstr(line, "TOON_WORD[")) { inword = 1; continue; }
        if (inword && strstr(line, "};")) { inword = 0; continue; }
        if (!inword) continue;
        if (!strstr(line, "},")) continue;
        const char *q = strchr(line, '"');
        if (!q) continue;
        const char *e = strchr(q + 1, '"');
        if (!e || e == q + 1) continue;
        const size_t len = (size_t)(e - q - 1);
        if (len >= sizeof best[0]) continue;
        ++n;
        for (int k = 0; k < 3; ++k) {
            if (len > bestlen[k]) {
                for (int m = 2; m > k; --m) { memcpy(best[m], best[m - 1], sizeof best[0]); bestlen[m] = bestlen[m - 1]; }
                memcpy(best[k], q + 1, len); best[k][len] = 0; bestlen[k] = len;
                break;
            }
        }
    }
    fclose(fp);
    if (n == 0) { printf("capprobe: %s: no caption lines found\n", path); return 2; }
    int bad = 0, pl = CP_UNSET_MARGIN, pr = CP_UNSET_MARGIN;
    for (int k = 0; k < 3 && bestlen[k] > 0; ++k) {
        if (probe_one(best[k], 720, 1280, card, mh, mw, 1) != 0) ++bad;
        if (capprobe_last_l < pl) pl = capprobe_last_l;
        if (capprobe_last_r < pr) pr = capprobe_last_r;
    }
    printf("capprobe: %s: %d cards, longest %zu chars, worst margins L %d R %d\n", path, n, bestlen[0], pl, pr);
    printf("capprobe: %s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}

int main(int argc, char **argv)
{
    const char *cap = NULL;
    int w = 720, h = 1280;
    int card = 1;
    float mh = 0.072f, mw = 0.84f;
    char *pos[8];
    int npos = 0;
    const char *header = NULL;
    for (int i = 1; i < argc && npos < 8; ++i) {
        if (strncmp(argv[i], "--style=", 8) == 0) { card = strcmp(argv[i] + 8, "word") != 0; continue; }
        if (strncmp(argv[i], "--header=", 9) == 0) { header = argv[i] + 9; continue; }
        pos[npos++] = argv[i];
    }
    if (npos > 0) cap = pos[0];
    if (npos > 1) w = atoi(pos[1]);
    if (npos > 2) h = atoi(pos[2]);
    if (npos > 3) mh = (float)atof(pos[3]);
    if (npos > 4) mw = (float)atof(pos[4]);
    if (header) return probe_header(header, card, mh, mw);
    if (!cap) { printf("capprobe: usage: capprobe \"<card>\" [w] [h] [max_h] [max_w]   |   capprobe --header=<h>\n"); return 2; }

    return probe_one(cap, w, h, card, mh, mw, 0);
}

static int probe_one(const char *cap, int w, int h, int card, float mh, float mw, int quiet)
{
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, w, h, 1)) { if (!quiet) printf("capprobe: no frame\n"); return 2; }
    fill(&f, 0);

    ToonTitles q;
    memset(&q, 0, sizeof q);
    q.cap = cap;
    q.cap_a = 0.5f;
    q.card_mode = card;

    /* the size limits live in toon_titles.c's defaults; the probe can move them and measures what the setter does */
    q.cap_max_h = mh;
    q.cap_max_w = mw;
    const int drawn = toon_titles_draw(&f, &q);

    long ink = 0;
    int x0 = w, x1 = -1, y0 = h, y1 = -1;
    for (int y = 0; y < h; ++y) {
        const unsigned char *row = f.rgb + (size_t)y * (size_t)w * CP_CH;
        for (int x = 0; x < w; ++x) {
            const int r = row[x * CP_CH], g = row[x * CP_CH + 1], b = row[x * CP_CH + 2];
            if (r + g + b > 90) {
                ++ink;
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
        }
    }
    frame_release(&f);

    if (ink == 0) { printf("capprobe: \"%s\" drew NOTHING at %dx%d (%s mode)\n", cap, w, h, card ? "card" : "word"); return 1; }
    const int lmar = x0, rmar = w - 1 - x1;
    printf("capprobe: \"%s\" %dx%d %s mode: ink %ld px, box x %d..%d (%d wide, %.3f of frame), y %d..%d (%d tall, %.3f), margins L %d R %d\n",
           cap, w, h, card ? "card" : "word", ink, x0, x1, x1 - x0 + 1, (double)(x1 - x0 + 1) / (double)w,
           y0, y1, y1 - y0 + 1, (double)(y1 - y0 + 1) / (double)h, lmar, rmar);
    capprobe_last_l = lmar; capprobe_last_r = rmar;
    /* A CARD THE FITTER HAS SHRUNK PAST 3.2% OF THE FRAME IS NOT A CAPTION ANY MORE. The reference sets 5-6%; a 24-char
       card fits at 4-5%. Below the floor the fix is a shorter card, not a smaller one. */
    const float ink_h_frac = (float)(y1 - y0 + 1) / (float)h;
    const int ok = (drawn > 0 && lmar >= 12 && rmar >= 12 && ink_h_frac >= 0.032f);
    if (!quiet) printf("capprobe: %s (drawn %d, need 12 px clear on both sides and 3.2%% of the height)\n", ok ? "PASS" : "FAIL", drawn);
    else if (!ok) printf("capprobe: FAIL \"%s\": margins L %d R %d\n", cap, lmar, rmar);
    return ok ? 0 : 1;
}
