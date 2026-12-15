/* nosfilm.c — WU BU MATH 06: SIXTEEN, NOT ELEVEN
 *
 * The subject is WuBuNOS's own backend count, which disagrees with itself. Read on 2026-12-14:
 *
 *   GitHub repository description ....... "HolyC JIT with 11 ISA backends"
 *   README.md (branch wubu-integration) . "14 ISA backends"
 *   source tree ......................... 18 files matching wubu_isa_*.c, of which 3 are infrastructure
 *                                         (driver, jit stubs, ptx tgemm) -> 15 backends at the root
 *                                         + jit/wubu_isa_wasm.c -> 16
 *
 * The gauntlet numbers are the repository's own test_gauntlet/suites/test_manifest.json:
 *   integer 1516, control 765, bitwise 500, comparison 1331, float 252, memory 46, string 40, stress 0
 *   total 4450.
 *
 * The film counts from the tree, shows all three claims, and adopts 16. A count that drifts between three files is
 * a count nobody checked, and saying so is cheaper than being caught not having checked it.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 7.00f
#define T2 14.10f
#define T3 22.90f
#define T4 29.30f
#define FILM_SECONDS 37.5f

static const char *ISAS[16] = {"6502", "8051", "8086", "z80", "avr", "pic", "m68k", "mips",
                               "arm64", "riscv", "x86_64", "wasm", "ptx", "amdgpu", "spirv", "vulkan"};
static const char *CATS[7] = {"integer", "control", "bitwise", "comparison", "float", "memory", "string"};
static const int COUNTS[7] = {1516, 765, 500, 1331, 252, 46, 40};

static void big_number(u8 *B, float x, float y, float size, const char *s, const u8 c[3], float a) {
    /* mono at display size: the atlas upscales cleanly enough at these ratios because the face is uniform-stroke */
    mono(B, x, y, size, s, c, a);
}

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU MATH") + 9 * 2.6f + 14, 60, 11, "/ 06", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    mono_track(B, 56, 210, 11, "THE SAME REPOSITORY SAYS", 2.2f, DIM, smooth(0.3f, 0.9f, t));

    struct { const char *n; const char *src; int hot; } rows[3] = {
        {"11", "repository description", 0},
        {"14", "readme, the front page", 0},
        {"16", "the source tree, counted", 1},
    };
    for (int i = 0; i < 3; ++i) {
        float a = smooth(0.6f + i * 0.55f, 1.4f + i * 0.55f, t);
        const u8 *col = rows[i].hot ? AMB : INK;
        big_number(B, 96, 300 + i * 132, 84, rows[i].n, col, 0.95f * a);
        mono(B, 236, 340 + i * 132, 12, rows[i].src, DIM, 0.85f * a);
    }

    if (t > 2.8f) {
        line(B, 96, 730, 96 + 300 * ease_out(clampf((t - 2.8f) / 1.2f, 0, 1)), 730, 1.0f, LINE, 0.7f);
        mono(B, 96, 756, 11.5f, "one of these is a number somebody counted", DIM, 0.85f * smooth(2.8f, 3.6f, t));
    }
    mono(B, 56, 1180, 11, "WuBuNOS, branch wubu-integration", DIM, 0.8f * smooth(3.4f, 4.2f, t));
}

/* ---------------------------------------------------------------- scene 2: the sixteen */
static void scene_isas(u8 *B, float t) {
    mono_track(B, 56, 320, 11, "SIXTEEN EMITTERS, ONE MID-LEVEL IR", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    for (int i = 0; i < 16; ++i) {
        int col = i % 4, row = i / 4;
        float x = 64.0f + col * 156.0f, y = 410.0f + row * 96.0f;
        float a = smooth(0.35f + i * 0.20f, 0.85f + i * 0.20f, t);
        line(B, x, y - 10, x + 40, y - 10, 2.0f, AMB, 0.75f * a);
        mono(B, x, y + 6, 15, ISAS[i], INK, 0.95f * a);
    }
    if (t > 4.2f) mono_c(B, 360, 882, 13, "one IR, sixteen emitters, every one of them a C file you can read", DIM,
                         0.9f * smooth(4.2f, 5.0f, t));
    if (t > 4.8f) mono_c(B, 360, 916, 11.5f, "18 files match wubu_isa_*.c; three of them are driver and glue, not backends", DIM,
                         0.8f * smooth(4.8f, 5.6f, t));
}

/* ---------------------------------------------------------------- scene 3: the gauntlet */
static void scene_gauntlet(u8 *B, float t) {
    mono_track(B, 56, 260, 11, "AND THE TESTS ARE OTHER PEOPLE'S", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    anton_c(B, 360, 300, 40, "THE GAUNTLET", INK, smooth(0.4f, 1.1f, t));

    const char *s[5] = {"GCC c-torture", "c-testsuite, the public C suite", "LLVM's suite",
                        "CompCert regression", "Fujitsu"};
    for (int i = 0; i < 5; ++i) {
        float a = smooth(0.9f + i * 0.45f, 1.6f + i * 0.45f, t);
        line(B, 96, 400 + i * 62, 126, 400 + i * 62, 3.0f, AMB, 0.9f * a);
        mono(B, 142, 400 + i * 62 + 4, 14, s[i], INK, 0.9f * a);
    }
    if (t > 3.6f) mono_c(B, 360, 760, 12.5f, "a compiler that only tests itself is a compiler that tests nothing", DIM,
                         0.9f * smooth(3.6f, 4.4f, t));
}

/* ---------------------------------------------------------------- scene 4: 4450 */
static void scene_counts(u8 *B, float t) {
    mono_track(B, 56, 260, 11, "CASES IN THE MANIFEST", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    big_number(B, 56, 290, 62, "4450", AMB, smooth(0.4f, 1.2f, t));

    const float x0 = 262, maxw = 282;
    for (int i = 0; i < 7; ++i) {
        float y = 420.0f + i * 62.0f;
        float a = smooth(1.0f + i * 0.25f, 1.7f + i * 0.25f, t);
        float w = (float)COUNTS[i] / 1516.0f * maxw;
        mono(B, 56, y + 2, 11, CATS[i], INK, 0.9f * a);
        if (w > 1) line(B, x0, y + 8, x0 + w * ease_out(clampf((t - 1.0f - i * 0.25f) / 0.8f, 0, 1)), y + 8,
                        14.0f, (i == 0) ? AMB : TEAL, 0.85f * a);
        char v[8];
        snprintf(v, sizeof v, "%d", COUNTS[i]);
        mono(B, 588, y + 2, 11.5f, v, DIM, 0.8f * a);
    }
    if (t > 3.4f) mono(B, 56, 910, 11, "stress 0, uncategorized 0: every case is filed", DIM, 0.8f * smooth(3.4f, 4.2f, t));
}

/* ---------------------------------------------------------------- scene 5: close */
static void scene_close(u8 *B, float t) {
    anton_c(B, 360, 400, 42, "A COUNT NOBODY CHECKED", INK, smooth(0.3f, 1.1f, t));
    mono_c(B, 360, 486, 14, "is a number that drifts in public", DIM, smooth(0.7f, 1.5f, t));
    line(B, 150, 540, 570, 540, 1.0f, LINE, 0.9f * smooth(1.4f, 2.0f, t));
    big_number(B, 300, 580, 84, "16", AMB, smooth(1.8f, 2.6f, t));
    mono_c(B, 360, 700, 13, "the number we use from now on", DIM, 0.9f * smooth(2.2f, 3.0f, t));
    mono_c(B, 360, 760, 11.5f, "eleven and fourteen are both still in the repository, and both are wrong", DIM,
           0.8f * smooth(2.6f, 3.4f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/nos.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "nosfilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "nosfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_isas(B, t - T1);
        else if (t < T3) scene_gauntlet(B, t - T2);
        else if (t < T4) scene_counts(B, t - T3);
        else scene_close(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "nosfilm: write failed at frame %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rnosfilm %d/%d", fr, to);
    }
    fprintf(stderr, "\nnosfilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
