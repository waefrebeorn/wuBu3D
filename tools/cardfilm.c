/* cardfilm.c — WU BU MATH 00: SERIES CARD
 *
 * The front door for the series. Every number on it was recomputed from the raw pulls on 2026-12-14, not carried
 * from memory:
 *
 *   originals only, forks excluded   77 repositories, 18,710 commits   (forks would add 120,609 and are not counted)
 *   dated uploads                    574
 *   stars on the originals           86
 *
 * The gap between 18,710 and 86 is the entire argument of the series: the work exists, the audience does not, and
 * that is a legibility problem rather than an output one.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 8.90f
#define T2 15.40f
#define FILM_SECONDS 19.0f

static void big(u8 *B, float x, float y, float size, const char *s, const u8 c[3], float a) {
    mono(B, x, y, size, s, c, a);
}

/* ---------------------------------------------------------------- scene 1: the four numbers */
static void scene_numbers(u8 *B, float t) {
    mono_track(B, 56, 150, 11, "WUBU - THE CORPUS", 2.6f, DIM, smooth(0.1f, 0.7f, t));
    mono(B, 664 - mono_width(11, "2026-12-14"), 150, 11, "2026-12-14", DIM, smooth(0.2f, 0.8f, t));
    line(B, 56, 176, 664, 176, 1.0f, LINE, 0.9f * smooth(0.2f, 0.8f, t));

    const char *lab[4] = {"repositories, originals only", "commits in those repositories",
                          "dated uploads", "stars on all of them"};
    const int target[4] = {77, 18710, 574, 86};
    const char *formatted[4] = {"77", "18,710", "574", "86"};
    const u8 *cols[4] = {INK, AMB, INK, AMB};

    for (int i = 0; i < 4; ++i) {
        float y = 250.0f + i * 190.0f;
        float g = ease_out(clampf((t - 0.4f - i * 0.55f) / 1.1f, 0, 1));
        float a = smooth(0.3f + i * 0.55f, 1.0f + i * 0.55f, t);

        /* count up to the real value, then stop: the displayed string is the formatted target, never an estimate */
        int shown = (int)(target[i] * g + 0.5f);
        char live[24];
        if (g >= 1.0f) snprintf(live, sizeof live, "%s", formatted[i]);
        else snprintf(live, sizeof live, "%d", shown);

        big(B, 64, y, 64, live, cols[i], 0.95f * a);
        mono(B, 64 + mono_width(64, formatted[i]) + 34, y + 30, 12, lab[i], DIM, 0.85f * a);
    }

    if (t > 3.6f) {
        line(B, 64, 1010, 64 + 300 * ease_out(clampf((t - 3.6f) / 1.2f, 0, 1)), 1010, 1.0f, LINE, 0.7f);
        mono(B, 64, 1034, 11.5f, "forks excluded: they would add 120,609 commits and none of them are his", DIM,
             0.8f * smooth(3.6f, 4.4f, t));
    }
}

/* ---------------------------------------------------------------- scene 2: the constraints */
static void scene_constraints(u8 *B, float t) {
    mono_track(B, 56, 560, 11, "THE CONSTRAINTS", 2.4f, DIM, smooth(0.1f, 0.7f, t));

    anton_c(B, 360, 626, 56, "NO GPU", INK, smooth(0.4f, 1.2f, t));
    anton_c(B, 360, 702, 56, "ONE CORE", AMB, smooth(0.7f, 1.5f, t));
    mono_c(B, 360, 812, 15, "C11, libc, libm", INK, 0.92f * smooth(1.2f, 1.9f, t));
    mono_c(B, 360, 848, 11.5f, "the same three dependencies in every claim that follows", DIM, 0.85f * smooth(1.5f, 2.2f, t));
    mono_c(B, 360, 932, 12.5f, "started 2017, still committing in December 2026", DIM, 0.85f * smooth(2.0f, 2.8f, t));
}

/* ---------------------------------------------------------------- scene 3: the rule */
static void scene_rule(u8 *B, float t) {
    anton_c(B, 360, 560, 50, "EVERY CLAIM", INK, smooth(0.3f, 1.1f, t));
    anton_c(B, 360, 630, 50, "CARRIES ITS FILE", AMB, smooth(0.6f, 1.4f, t));
    line(B, 150, 712, 570, 712, 1.0f, LINE, 0.9f * smooth(1.2f, 1.8f, t));
    mono_c(B, 360, 752, 12, "if it does not, it is not in the series", DIM, 0.85f * smooth(1.5f, 2.2f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/card.y4m";
    int W = 720, H = 1280, fps = 30, from = 0, to = -1;
    float seconds = FILM_SECONDS;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] != '-') { out = argv[i]; continue; }
        if (!strcmp(argv[i], "--w") && i + 1 < argc) W = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--h") && i + 1 < argc) H = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc) fps = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--from") && i + 1 < argc) from = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--to") && i + 1 < argc) to = atoi(argv[++i]);
    }
    DW = W * SS;
    DH = H * SS;
    if (DW > MAXW) { fprintf(stderr, "cardfilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "cardfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_numbers(B, t);
        else if (t < T2) scene_constraints(B, t - T1);
        else scene_rule(B, t - T2);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "cardfilm: write failed at frame %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rcardfilm %d/%d", fr, to);
    }
    fprintf(stderr, "\ncardfilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
