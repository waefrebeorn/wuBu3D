/* isafilm.c — WU BU 12: ELEVEN MACHINES, ONE ANSWER
 *
 * Every number from one run: ./test_isa_driver (WuBuNOS at HEAD, built here 2026-12-14 with OS_ROOT pointed at a
 * WuBuOS checkout) → 449 lines, 18 test sections, 13 registered drivers, 405/407 checks passing.
 *
 *   thirteen drivers registered (x86-64, 8086, m68k, 6502, riscv, z80, mips, 8051, avr, pic, amdgpu, ptx, arm64)
 *   "return 42" comes back 42 from eleven of them; ptx and arm64 fail to compile here (no ptxas, no arm64 toolchain)
 *   1.5 + 2.25 = 0x40700000 on 6502, riscv, z80, 8051 and mips — identical bits, four decades apart
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 4.50f
#define T2 21.00f
#define T3 35.60f
#define T4 45.40f
#define FILM_SECONDS 53.5f

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU") + 9 * 2.6f + 14, 60, 11, "/ WUBUNOS", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    mono_track(B, 56, 400, 11, "ONE C FUNCTION", 2.2f, DIM, smooth(0.3f, 0.9f, t));
    anton_c(B, 360, 450, 64, "ONE PROGRAM", INK, smooth(0.5f, 1.4f, t));
    anton_c(B, 360, 540, 64, "13 MACHINES", AMB, smooth(0.9f, 1.9f, t));
    mono_c(B, 360, 660, 12.5f, "and eleven of them return the same number", DIM, 0.85f * smooth(1.8f, 2.6f, t));
}

/* ---------------------------------------------------------------- scene 2: the registry */
static void scene_registry(u8 *B, float t) {
    mono_track(B, 56, 340, 11, "WHAT IS REGISTERED IN THE DRIVER SPACE", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    struct { const char *n, *how; int gives42; } d[13] = {
        {"x86-64", "native", 1},   {"arm64", "native-jit", 0},  {"8086", "interpreted", 1},
        {"m68k", "interpreted", 1}, {"6502", "interpreted", 1}, {"riscv", "interpreted", 1},
        {"z80", "interpreted", 1}, {"mips", "interpreted", 1},  {"8051", "interpreter", 1},
        {"avr", "interpreter", 1}, {"pic", "interpreter", 1},   {"amdgpu", "gpu", 1},
        {"ptx", "gpu", 0}};

    for (int i = 0; i < 13; ++i) {
        int col = i / 7, row = i % 7;
        float a = smooth(0.4f + i * 0.22f, 1.1f + i * 0.22f, t);
        float x = 56 + col * 300, y = 400.0f + row * 62.0f;
        mono(B, x, y, 15, d[i].n, d[i].gives42 ? INK : LINE, 0.92f * a);
        mono(B, x, y + 22, 10, d[i].how, DIM, 0.75f * a);
        if (d[i].gives42 && t > 3.4f) mono(B, x + mono_width(15, d[i].n) + 12, y, 11, "42", AMB,
                                          0.9f * smooth(3.4f, 4.2f, t));
    }

    if (t > 5.2f) {
        line(B, 56, 850, 664, 850, 1.0f, LINE, 0.9f * smooth(5.2f, 5.8f, t));
        mono(B, 56, 880, 12.5f, "return 42;", AMB, 0.9f * smooth(5.4f, 6.2f, t));
        mono(B, 56, 918, 12, "eleven return 42. ptx and arm64 do not compile on this machine:", INK,
             0.9f * smooth(6.0f, 6.8f, t));
        mono(B, 56, 950, 12, "no ptxas, no arm64 assembler", DIM, 0.85f * smooth(6.4f, 7.2f, t));
        mono(B, 56, 976, 12, "not a wrong answer: an absent tool", DIM, 0.85f * smooth(6.8f, 7.6f, t));
    }
}

/* ---------------------------------------------------------------- scene 3: the float */
static void scene_float(u8 *B, float t) {
    mono_track(B, 56, 360, 11, "NOW A NUMBER THAT CAN GO WRONG", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 420, 30, "1.5 + 2.25", INK, 0.95f * smooth(0.4f, 1.2f, t));
    if (t > 1.4f) mono_c(B, 360, 520, 44, "3.75", AMB, smooth(1.4f, 2.2f, t));
    if (t > 2.2f) mono_c(B, 360, 590, 15, "0x40700000", AMB, 0.95f * smooth(2.2f, 3.0f, t));
    if (t > 2.8f) mono_c(B, 360, 630, 11, "the same four bytes, on every machine that got that far", DIM,
                         0.85f * smooth(2.8f, 3.6f, t));

    const char *m[5] = {"6502", "z80", "8051", "mips", "riscv"};
    const char *year[5] = {"1975", "1976", "1980", "1985", "2010s"};
    for (int i = 0; i < 5; ++i) {
        float a = smooth(3.4f + i * 0.4f, 4.1f + i * 0.4f, t);
        float x = 56 + i * 124;
        mono(B, x, 740, 16, m[i], INK, 0.92f * a);
        mono(B, x, 766, 10, year[i], DIM, 0.8f * a);
        mono(B, x, 810, 11, "40700000", AMB, 0.9f * a);
    }
    if (t > 6.4f) mono_c(B, 360, 910, 12, "same source, same result, four decades of silicon apart", LINE,
                         0.9f * smooth(6.4f, 7.2f, t));
}

/* ---------------------------------------------------------------- scene 4: the tally */
static void scene_tally(u8 *B, float t) {
    mono_track(B, 56, 480, 11, "THE WHOLE SUITE", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 70, 540, 56, "405", AMB, smooth(0.4f, 1.2f, t));
    mono(B, 380, 540, 56, "407", INK, smooth(0.6f, 1.4f, t));
    mono(B, 70, 608, 11, "checks passed", DIM, 0.85f * smooth(0.6f, 1.3f, t));
    mono(B, 380, 608, 11, "checks run", DIM, 0.85f * smooth(0.8f, 1.5f, t));

    if (t > 2.2f) {
        mono(B, 56, 700, 12.5f, "eighteen sections: constants, memory, calls, arithmetic,", INK,
             0.9f * smooth(2.2f, 3.0f, t));
        mono(B, 56, 728, 12.5f, "comparisons, bitwise, shifts, division, modulo, branches, loops", INK,
             0.9f * smooth(2.5f, 3.3f, t));
    }
    if (t > 3.6f) {
        mono(B, 56, 800, 12.5f, "the two failures are ptx (ptxas absent) and arm64 (assembler absent)", AMB,
             0.9f * smooth(3.6f, 4.4f, t));
        mono(B, 56, 830, 11.5f, "every backend that could run, agreed", DIM, 0.85f * smooth(4.0f, 4.8f, t));
    }
}

/* ---------------------------------------------------------------- scene 5: the close */
static void scene_close(u8 *B, float t) {
    anton_c(B, 360, 540, 40, "ONE FRONT END", INK, smooth(0.3f, 1.1f, t));
    anton_c(B, 360, 606, 40, "THIRTEEN ENCODINGS", AMB, smooth(0.6f, 1.4f, t));
    mono_c(B, 360, 700, 12, "a 6502 and a GPU, from the same intermediate representation", DIM,
           0.85f * smooth(1.4f, 2.2f, t));
    mono(B, 56, 1150, 11, "wubunos · test_isa_driver · 2026-12-14", DIM, 0.75f * smooth(2.4f, 3.2f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/isa.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "isafilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "isafilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_registry(B, t - T1);
        else if (t < T3) scene_float(B, t - T2);
        else if (t < T4) scene_tally(B, t - T3);
        else scene_close(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "isafilm write failed at frame %d\n", fr); return 1; }
        if ((fr % 120) == 0) fprintf(stderr, "isafilm %d/%d\n", fr, to);
    }
    fprintf(stderr, "isafilm: %s %d frames %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
