/* corefilm.c — WU BU 13: TWO SECONDS A FRAME
 *
 * One thread, no GPU, measured on this box 2026-12-14 with the shipped ./wu3d binary:
 *   540x960  0.13 s/frame (518,400 px)   720x1280 0.22 s/frame (921,600 px)
 *   2160x3840 2.01 s/frame (8,294,400 px) — 1.84 s at four threads, i.e. this box barely parallelises
 * Resolution comes from WU_W/WU_H at runtime, so every number here is reproducible without a rebuild.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 5.00f
#define T2 10.40f
#define T3 20.40f
#define T4 28.50f
#define FILM_SECONDS 37.5f

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU") + 9 * 2.6f + 14, 60, 11, "/ WU3D", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    anton_c(B, 360, 420, 72, "NO GPU", AMB, smooth(0.4f, 1.4f, t));
    anton_c(B, 360, 506, 72, "ONE THREAD", INK, smooth(0.8f, 1.8f, t));
    mono_c(B, 360, 640, 12.5f, "and a 4K frame in two seconds", DIM, 0.85f * smooth(1.8f, 2.6f, t));
}

/* ---------------------------------------------------------------- scene 2: the small sizes */
static void scene_small(u8 *B, float t) {
    mono_track(B, 56, 470, 11, "THE FILM SIZES", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    struct { const char *r; const char *s; float frac; } row[2] = {
        {"540 x 960", "0.13 s", 0.13f / 2.01f}, {"720 x 1280", "0.22 s", 0.22f / 2.01f}};
    for (int i = 0; i < 2; ++i) {
        float a = smooth(0.5f + i * 0.8f, 1.2f + i * 0.8f, t);
        float y = 540.0f + i * 130.0f;
        mono(B, 56, y, 18, row[i].r, INK, 0.92f * a);
        mono(B, 664 - mono_width(16, row[i].s), y, 16, row[i].s, AMB, 0.92f * a);
        float w = 420.0f * row[i].frac;
        if (w < 14) w = 14;
        rect_fill(B, 56, y + 34, 56 + w, y + 46, AMB, 0.85f * a);
        rect_fill(B, 56 + w, y + 34, 476, y + 46, LINE, 0.5f * a);
    }
    if (t > 3.0f) mono(B, 56, 860, 11.5f, "same scene, same passes, same look", DIM, 0.85f * smooth(3.0f, 3.8f, t));
}

/* ---------------------------------------------------------------- scene 3: 4K */
static void scene_4k(u8 *B, float t) {
    mono_track(B, 56, 340, 11, "THE SAME BINARY, ASKED FOR MORE", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 410, 26, "2160 x 3840", INK, 0.95f * smooth(0.4f, 1.2f, t));
    mono(B, 56, 450, 11.5f, "8,294,400 pixels — twelve times the 540 x 960 frame", DIM, 0.85f * smooth(0.8f, 1.6f, t));

    mono(B, 70, 560, 64, "2.01", AMB, smooth(1.2f, 2.0f, t));
    mono(B, 70, 636, 11, "seconds a frame", DIM, 0.85f * smooth(1.5f, 2.2f, t));
    mono(B, 380, 560, 64, "0.5", INK, smooth(1.6f, 2.4f, t));
    mono(B, 380, 636, 11, "frames a second", DIM, 0.85f * smooth(1.9f, 2.6f, t));

    if (t > 3.4f) {
        line(B, 56, 710, 664, 710, 1.0f, LINE, 0.9f * smooth(3.4f, 4.0f, t));
        mono(B, 56, 742, 12, "four threads: 1.84 s — this box has one effective core,", INK, 0.9f * smooth(3.4f, 4.2f, t));
        mono(B, 56, 768, 12, "so the honest number is the single-thread one", INK, 0.9f * smooth(3.7f, 4.5f, t));
        mono(B, 56, 820, 11, "11,428 ink pixels: the type and the sign are drawn in 3D, not composited", DIM,
             0.85f * smooth(4.2f, 5.0f, t));
    }
}

/* ---------------------------------------------------------------- scene 4: the check */
static void scene_check(u8 *B, float t) {
    mono_track(B, 56, 430, 11, "AND YOU CAN RUN IT YOURSELF", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 490, 12, "$ WU_W=2160 WU_H=3840 ./wu3d --no-test", INK, 0.95f * smooth(0.4f, 1.2f, t));
    if (t > 1.4f) mono(B, 56, 530, 12, "wrote /tmp/wu3d.ppm (2160x3840, 11428 ink px)", AMB, 0.9f * smooth(1.4f, 2.2f, t));

    if (t > 2.6f) {
        mono(B, 56, 610, 12, "resolution is a runtime property, not a build flag:", INK, 0.9f * smooth(2.6f, 3.4f, t));
        mono(B, 56, 636, 12, "no rebuild, no second binary, no \"it only does vertical\"", INK, 0.9f * smooth(2.9f, 3.7f, t));
    }
    if (t > 4.0f) mono(B, 56, 730, 12, "the claim is checkable in one command, which is the only", DIM,
                       0.85f * smooth(4.0f, 4.8f, t));
    if (t > 4.3f) mono(B, 56, 756, 12, "kind of claim worth putting in a film", DIM, 0.85f * smooth(4.3f, 5.1f, t));
}

/* ---------------------------------------------------------------- scene 5: the close */
static void scene_close(u8 *B, float t) {
    anton_c(B, 360, 480, 38, "A MINUTE OF 4K", INK, smooth(0.3f, 1.1f, t));
    anton_c(B, 360, 544, 38, "IS AN HOUR OF RENDER", AMB, smooth(0.6f, 1.4f, t));
    mono_c(B, 360, 660, 12, "1,800 frames at 2.01 s, on a machine that costs less than the card", DIM,
           0.85f * smooth(1.4f, 2.2f, t));
    mono_c(B, 360, 686, 12, "it replaces — which is the trade this engine is built to make", DIM,
           0.85f * smooth(1.7f, 2.5f, t));
    mono(B, 56, 1150, 11, "wu3d · one thread · 2026-12-14", DIM, 0.75f * smooth(2.6f, 3.4f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/core.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "corefilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "corefilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_small(B, t - T1);
        else if (t < T3) scene_4k(B, t - T2);
        else if (t < T4) scene_check(B, t - T3);
        else scene_close(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "corefilm write failed at frame %d\n", fr); return 1; }
    }
    fprintf(stderr, "corefilm: %s %d frames %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
