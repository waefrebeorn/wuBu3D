/* driftfilm.c — WU BU MATH 10: THE NUMBERS ARE TOO SMALL
 *
 * Source: COUNT_DRIFT.md, every row recomputed on 2026-12-14 from a fresh clone.
 *
 *   WuBuOS test targets      512 claimed  ->    763 in mk/tests.mk
 *   WuBuNOS ISA backends      11 (description) / 14 (README)  -> 16 in the tree
 *   WuBuNOS source size       25,208 lines -> 72,827 across 288 C/H files
 *   WuBuOS size               750,001 LOC  -> 493,824 plain clone, 1,495,549 with all eleven submodules
 *
 * The direction is the story: every stale count was too low. The exception is the one number that matches neither
 * measured configuration, and it is the only row in the table that the film cannot resolve.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 5.60f
#define T2 14.60f
#define T3 19.00f
#define T4 31.50f
#define FILM_SECONDS 39.0f

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU MATH") + 9 * 2.6f + 14, 60, 11, "/ 10", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    mono_track(B, 56, 400, 11, "TEN CLAIMS, RECOMPUTED", 2.2f, DIM, smooth(0.3f, 0.9f, t));
    anton_c(B, 360, 456, 52, "EVERY STALE", INK, smooth(0.5f, 1.3f, t));
    anton_c(B, 360, 522, 52, "NUMBER", INK, smooth(0.7f, 1.5f, t));
    anton_c(B, 360, 588, 52, "WAS TOO SMALL", AMB, smooth(0.9f, 1.7f, t));

    mono_c(B, 360, 700, 12, "not one of them flattered him", DIM, 0.85f * smooth(1.8f, 2.6f, t));
}

/* ---------------------------------------------------------------- scene 2: the three drifts */
static void scene_drift(u8 *B, float t) {
    mono_track(B, 56, 320, 11, "CLAIMED AGAINST COUNTED", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    struct { const char *what; const char *from; const char *to; float frac; } rows[3] = {
        {"test targets, WuBuOS", "512", "763", 512.0f / 763.0f},
        {"ISA backends, WuBuNOS", "11", "16", 11.0f / 16.0f},
        {"lines of code, WuBuNOS", "25,208", "72,827", 25208.0f / 72827.0f},
    };
    const float x0 = 96, maxw = 420;
    for (int i = 0; i < 3; ++i) {
        float y = 400.0f + i * 176.0f;
        float a = smooth(0.4f + i * 0.6f, 1.2f + i * 0.6f, t);
        float g = ease_out(clampf((t - 0.9f - i * 0.6f) / 1.0f, 0, 1));
        mono(B, x0, y, 12, rows[i].what, DIM, 0.85f * a);

        /* claimed: a thin grey bar, sitting above the counted one so the growth is visible as a length, not a shade */
        line(B, x0, y + 74, x0 + maxw * rows[i].frac * g, y + 74, 7.0f, LINE, 0.85f * a);
        mono(B, x0 + maxw * rows[i].frac * g + 12, y + 68, 11, rows[i].from, LINE, 0.9f * a);

        line(B, x0, y + 106, x0 + maxw * g, y + 106, 17.0f, AMB, 0.85f * a);
        mono(B, x0 + maxw * g + 14, y + 94, 20, rows[i].to, AMB, 0.95f * g);
    }
    if (t > 3.6f) mono(B, 56, 950, 11.5f, "thin grey: what the readme said. thick amber: what the tree holds", DIM,
                       0.8f * smooth(3.6f, 4.4f, t));
    if (t > 4.4f) mono(B, 56, 982, 10.5f, "763 = test_ target definitions at 1b6e839. make's own database: 768 goals.", DIM,
                       0.8f * smooth(4.4f, 5.2f, t));
}

/* ---------------------------------------------------------------- scene 3: the point */
static void scene_point(u8 *B, float t) {
    anton_c(B, 360, 520, 44, "UNDER REPORTING", INK, smooth(0.3f, 1.1f, t));
    anton_c(B, 360, 586, 44, "IS STILL A CLAIM", AMB, smooth(0.6f, 1.4f, t));
    mono_c(B, 360, 680, 12.5f, "and it is the failure a hostile reader never checks for", DIM, 0.85f * smooth(1.4f, 2.2f, t));
}

/* ---------------------------------------------------------------- scene 4: the exception */
static void scene_exception(u8 *B, float t) {
    mono_track(B, 56, 240, 11, "THE ONE NUMBER THAT DOES NOT FIT", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    mono(B, 56, 296, 13, "WuBuOS, lines of code in src/", INK, 0.9f * smooth(0.4f, 1.1f, t));

    struct { const char *n; const char *lab; int hot; } v[3] = {
        {"750,001", "claimed, 2026-11-11", 0},
        {"493,824", "plain clone, today", 1},
        {"1,495,549", "all eleven submodules, today", 1},
    };
    for (int i = 0; i < 3; ++i) {
        float a = smooth(1.0f + i * 0.55f, 1.8f + i * 0.55f, t);
        mono(B, 96, 380 + i * 96, 40, v[i].n, v[i].hot ? AMB : LINE, 0.95f * a);
        mono(B, 96, 434 + i * 96, 11.5f, v[i].lab, DIM, 0.85f * a);
    }
    if (t > 3.6f) mono(B, 56, 720, 12.5f, "the claim is not too small and not too large. it matches neither", AMB,
                       0.9f * smooth(3.6f, 4.4f, t));
    if (t > 4.4f) mono(B, 56, 760, 11.5f, "so it needs its include set written down, or it needs replacing", DIM,
                       0.85f * smooth(4.4f, 5.2f, t));
}

/* ---------------------------------------------------------------- scene 5: the rule */
static void scene_rule(u8 *B, float t) {
    anton_c(B, 360, 440, 42, "EVERY NUMBER NOW CARRIES", INK, smooth(0.3f, 1.1f, t));

    const char *three[3] = {"the command that produces it", "the date it was last run",
                            "the procedure: clone depth, submodules, toolchain"};
    for (int i = 0; i < 3; ++i) {
        float a = smooth(1.0f + i * 0.5f, 1.7f + i * 0.5f, t);
        line(B, 88, 560 + i * 62, 118, 560 + i * 62, 3.0f, AMB, 0.9f * a);
        mono(B, 134, 560 + i * 62 + 4, 13, three[i], INK, 0.9f * a);
    }
    if (t > 3.2f) mono_c(B, 360, 800, 13, "a number without those is a rumour with a font", AMB,
                         0.92f * smooth(3.2f, 4.2f, t));
    mono(B, 56, 1180, 11, "COUNT_DRIFT.md", DIM, 0.8f * smooth(3.8f, 4.6f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/drift.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "driftfilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "driftfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_drift(B, t - T1);
        else if (t < T3) scene_point(B, t - T2);
        else if (t < T4) scene_exception(B, t - T3);
        else scene_rule(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "driftfilm write failed at frame %d\n", fr); return 1; }
    }
    fprintf(stderr, "driftfilm: %s %d frames %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
