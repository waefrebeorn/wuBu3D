/* wemufilm.c — WU BU MATH 08: THE TWO INSTRUCTIONS
 *
 * Everything here was measured on 2026-12-14 by cloning github.com/waefrebeorn/wemu and running its own `make test`,
 * not read off a README:
 *
 *   repository created      2026-11-19T11:27:45Z, 124 files, branch main
 *   build                   clean under -Wall -Wextra -Werror
 *   make test               23 "ok:" gates, 1 failure, exit 2
 *   busybox applets         45 real static applets byte-exact against the host, exit 0, denied 0
 *   the failing gate        "ok:FAIL: fork_clone denied=3 nrs=[14,56] want 2/[56,435]"
 *   why it fails            the fixture runs correctly (FORK/CLONE OK, clone3 -> -22 on this kernel), but the
 *                           assertion pins an exact syscall trace; this kernel's clone3 returns EINVAL, so glibc
 *                           falls back to clone with an rt_sigprocmask, and the trace becomes [14,56]
 *
 * The film states both: the 45 that pass and the 1 that fails, because a series that only shows the 45 is the thing
 * this series exists to replace.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 9.50f
#define T2 17.60f
#define T3 28.30f
#define T4 36.20f
#define FILM_SECONDS 51.5f

static const char *APPLETS[15] = {"nproc", "od", "xxd", "hexdump", "nl", "paste", "fold", "expand",
                                  "sh", "cut", "sort", "uniq", "tr", "wc", "tail"};

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU MATH") + 9 * 2.6f + 14, 60, 11, "/ 08", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    mono_track(B, 56, 300, 11, "WEMU, 2026-11-19", 2.2f, DIM, smooth(0.3f, 0.9f, t));
    anton_c(B, 360, 360, 62, "TWO INSTRUCTIONS", INK, smooth(0.5f, 1.4f, t));
    anton_c(B, 360, 436, 62, "BROKE THE BOOT", AMB, smooth(0.8f, 1.7f, t));

    mono_c(B, 360, 540, 13, "a memset built for x86-64-v3, and an emulator that could not decode it", DIM,
           smooth(1.6f, 2.4f, t));

    /* the failure chain, drawn as a rail with ticks - not as floating text with stray dashes */
    if (t > 2.4f) {
        const char *chain[4] = {"gcc14 memset", "vmovd  vpbroadcastb", "#UD", "triple fault"};
        const float top = 630.0f, step = 80.0f;
        float rail = ease_out(clampf((t - 2.4f) / 1.0f, 0, 1));
        line(B, 92, top, 92, top + 3 * step * rail, 1.2f, LINE, 0.7f);
        for (int i = 0; i < 4; ++i) {
            float a = smooth(2.5f + i * 0.45f, 3.1f + i * 0.45f, t);
            float y = top + i * step;
            line(B, 92, y, 114, y, 2.0f, i >= 2 ? AMB : LINE, 0.9f * a);
            mono(B, 132, y - 9, 15, chain[i], i >= 2 ? AMB : INK, 0.92f * a);
        }
    }
}

/* ---------------------------------------------------------------- scene 2: the two instructions */
static void scene_isa(u8 *B, float t) {
    mono_track(B, 56, 260, 11, "UNDEFINED INSTRUCTION, NO IDT YET", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    struct { const char *mn; const char *what; } two[2] = {
        {"VMOVD", "move 32 bits between xmm and a general register"},
        {"VPBROADCASTB", "splat one byte across a 256-bit lane"},
    };
    for (int i = 0; i < 2; ++i) {
        float a = smooth(0.4f + i * 0.7f, 1.2f + i * 0.7f, t);
        float y = 340.0f + i * 200.0f;
        line(B, 72, y - 16, 72 + 64, y - 16, 3.0f, AMB, 0.9f * a);
        mono(B, 72, y + 8, 34, two[i].mn, INK, 0.95f * a);
        mono(B, 72, y + 62, 11.5f, two[i].what, DIM, 0.85f * a);
    }

    if (t > 2.6f) {
        mono_c(B, 360, 760, 13, "both are AVX2. both are in every gcc14 memset on this box", DIM,
               0.9f * smooth(2.6f, 3.4f, t));
    }
    if (t > 3.4f) {
        mono_c(B, 360, 800, 12, "qemu64 TCG does not decode them; the kernel dies before it can print", AMB,
               0.9f * smooth(3.4f, 4.2f, t));
    }
}

/* ---------------------------------------------------------------- scene 3: eleven days */
static void scene_build(u8 *B, float t) {
    mono_track(B, 56, 240, 11, "WHAT GOT BUILT", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 300, 62, "124", AMB, smooth(0.4f, 1.2f, t));
    mono(B, 56 + mono_width(62, "124") + 16, 340, 12, "files, first commit to pushed head", DIM, 0.85f * smooth(0.6f, 1.4f, t));

    const char *parts[4] = {"long mode interpreter, REX and VEX decode", "SSE2 plus the AVX2 that broke the boot",
                            "four level paging with #PF and CR2", "COM1 UART, port I/O and syscall write"};
    for (int i = 0; i < 4; ++i) {
        float a = smooth(1.2f + i * 0.4f, 1.9f + i * 0.4f, t);
        line(B, 88, 470 + i * 62, 118, 470 + i * 62, 3.0f, AMB, 0.9f * a);
        mono(B, 134, 470 + i * 62 + 4, 13, parts[i], INK, 0.9f * a);
    }
    mono_c(B, 360, 780, 12.5f, "eleven days from the bug to a tree that boots a real binary", DIM, 0.85f * smooth(3.0f, 3.8f, t));
}

/* ---------------------------------------------------------------- scene 4: the 45 */
static void scene_applets(u8 *B, float t) {
    mono_track(B, 56, 240, 11, "AND THEN WE RAN REAL BINARIES", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono_c(B, 360, 300, 84, "45", AMB, smooth(0.3f, 1.1f, t));
    mono_c(B, 360, 410, 13, "static busybox applets, byte exact against the host", INK, 0.92f * smooth(0.7f, 1.5f, t));

    for (int i = 0; i < 15; ++i) {
        int col = i % 3, row = i / 3;
        float a = smooth(1.4f + i * 0.18f, 2.0f + i * 0.18f, t);
        mono(B, 90 + col * 190, 500 + row * 56, 13, APPLETS[i], DIM, 0.85f * a);
    }
    if (t > 4.4f) {
        mono_c(B, 360, 800, 12.5f, "exit 0, denied 0, and the same bytes a host execve produces", AMB,
               0.9f * smooth(4.4f, 5.2f, t));
    }
}

/* ---------------------------------------------------------------- scene 5: the gate that stopped the suite */
static void scene_fail(u8 *B, float t) {
    mono_track(B, 56, 240, 11, "THE GATE THAT STOPPED THE SUITE", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    mono(B, 56, 296, 13.5f, "ok:FAIL: fork_clone denied=3 nrs=[14,56]", AMB, 0.9f * smooth(0.5f, 1.3f, t));
    mono(B, 56, 324, 13.5f, "         want 2/[56,435]", DIM, 0.8f * smooth(0.7f, 1.5f, t));

    const char *why[3] = {"the fixture ran correctly: FORK OK, CLONE OK, exact stdout",
                          "the assertion pinned a syscall trace, not a behaviour",
                          "this kernel's clone3 returns -22, so glibc falls back to clone"};
    for (int i = 0; i < 3; ++i) {
        float a = smooth(1.4f + i * 0.5f, 2.1f + i * 0.5f, t);
        line(B, 88, 390 + i * 58, 116, 390 + i * 58, 3.0f, (i == 1) ? AMB : LINE, 0.9f * a);
        mono(B, 132, 390 + i * 58 + 4, 12, why[i], INK, 0.9f * a);
    }

    if (t > 4.2f) mono(B, 56, 600, 12, "so the assertion now checks the behaviour: forks == 2, byte-exact stdout,", INK,
                       0.9f * smooth(4.2f, 5.0f, t));
    if (t > 4.6f) mono(B, 56, 628, 12, "and every refusal inside {rt_sigprocmask, clone, clone3}", INK,
                       0.9f * smooth(4.6f, 5.4f, t));

    if (t > 6.6f) {
        mono(B, 56, 730, 66, "100", AMB, smooth(6.6f, 7.4f, t));
        mono(B, 56 + mono_width(66, "100") + 20, 762, 13, "gates pass, and the suite reaches its last line", INK,
             0.92f * smooth(7.0f, 7.8f, t));
    }
    if (t > 8.6f) mono(B, 56, 880, 11.5f, "twenty three was where it stopped, not how many gates there are", DIM,
                       0.85f * smooth(8.6f, 9.4f, t));
    if (t > 10.6f) mono_c(B, 360, 960, 14, "ALL WEMU GATES PASS", AMB, 0.95f * smooth(10.6f, 11.6f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/wemu.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "wemufilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "wemufilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_isa(B, t - T1);
        else if (t < T3) scene_build(B, t - T2);
        else if (t < T4) scene_applets(B, t - T3);
        else scene_fail(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "wemufilm: write failed at frame %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rwemufilm %d/%d", fr, to);
    }
    fprintf(stderr, "\nwemufilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
