/* progfilm.c — WU BU 11: 45 PROGRAMS, NO OPERATING SYSTEM
 *
 * Every number on screen comes from one run on 2026-12-14:
 *   ./test_usermode_native > native.log        (wemu at 6df625c + the fork_clone assertion fix)
 *   raw/wemu_applets.json                      (parsed from that log: name, bytes, exit, syscalls)
 *
 *   45 applets, 1,150 system calls total, max 39 (id), denied 0 on every one, exit codes match the host,
 *   stdout byte-identical to a host execve of the same static busybox.
 *
 * The subject is the capability, not the bookkeeping: real programs, no kernel underneath them, and a test
 * anyone can run to disagree with.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 4.80f
#define T2 14.20f
#define T3 20.90f
#define T4 32.80f
#define FILM_SECONDS 41.0f

static const char *APPLETS[45] = {
    "awk", "base64", "basename", "cat", "cut", "date", "dirname", "echo", "env",
    "expand", "expr", "false", "fold", "grep", "head", "hexdump", "hostname", "id",
    "ls", "md5sum", "nl", "nproc", "od", "paste", "pwd", "readlink", "realpath",
    "rev", "sed", "seq", "sh", "sha256sum", "sort", "stat", "tac", "tail",
    "test-false", "test-true", "true", "uname", "uniq", "wc", "which", "whoami", "xxd"};

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU") + 9 * 2.6f + 14, 60, 11, "/ WEMU", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    anton_c(B, 360, 350, 88, "45", AMB, smooth(0.4f, 1.4f, t));
    anton_c(B, 360, 486, 44, "PROGRAMS", INK, smooth(0.7f, 1.6f, t));
    anton_c(B, 360, 566, 44, "NO OPERATING SYSTEM", INK, smooth(1.0f, 1.9f, t));

    mono_c(B, 360, 668, 12, "static busybox binaries, running on an emulator that is standing in for the kernel",
           DIM, 0.85f * smooth(1.8f, 2.8f, t));
    if (t > 2.6f)
        mono_c(B, 360, 880, 13, "45 applets   1,150 system calls   0 refused", AMB, 0.9f * smooth(2.6f, 3.4f, t));
}

/* ---------------------------------------------------------------- scene 2: what has to happen */
static void scene_mechanism(u8 *B, float t) {
    mono_track(B, 56, 250, 11, "WHAT A PROGRAM NEEDS", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 310, 13, "busybox echo hello-wemu", INK, 0.9f * smooth(0.4f, 1.1f, t));
    if (t > 1.6f) mono(B, 88, 356, 12.5f, "syscall: write(1, \"hello-wemu\\n\", 11)", AMB, 0.9f * smooth(1.6f, 2.4f, t));
    if (t > 2.8f) mono(B, 88, 402, 12.5f, "the emulator performs it and returns 11", INK, 0.9f * smooth(2.8f, 3.6f, t));
    if (t > 3.8f) mono(B, 88, 448, 12.5f, "no kernel, no host process, no libc in the guest's way", INK, 0.9f * smooth(3.8f, 4.6f, t));

    if (t > 5.0f) {
        line(B, 56, 528, 664, 528, 1.0f, LINE, 0.9f * smooth(5.0f, 5.6f, t));
        mono(B, 56, 560, 12, "hello-wemu", INK, 0.9f * smooth(5.2f, 5.9f, t));
        mono(B, 56 + mono_width(12, "hello-wemu") + 18, 560, 11.5f, "11 bytes, exit 0", DIM, 0.85f * smooth(5.5f, 6.2f, t));
        mono(B, 56, 596, 11.5f, "21 system calls answered · 0 refused", AMB, 0.9f * smooth(6.0f, 6.8f, t));
    }
    if (t > 7.4f) mono(B, 56, 680, 12, "that is trivial. the interesting part is that the same thing is true", DIM,
                       0.85f * smooth(7.4f, 8.2f, t));
    if (t > 7.8f) mono(B, 56, 708, 12, "for forty four programs that actually do work", DIM, 0.85f * smooth(7.8f, 8.6f, t));
}

/* ---------------------------------------------------------------- scene 3: the wall and the tally */
static void scene_wall(u8 *B, float t) {
    mono_track(B, 56, 340, 11, "THE FORTY FIVE", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 70, 388, 54, "45", INK, smooth(0.4f, 1.2f, t));
    mono(B, 320, 388, 54, "1,150", AMB, smooth(0.7f, 1.5f, t));
    mono(B, 590, 388, 54, "0", INK, smooth(1.0f, 1.8f, t));
    mono(B, 70, 454, 11, "programs", DIM, 0.85f * smooth(0.6f, 1.3f, t));
    mono(B, 320, 454, 11, "system calls", DIM, 0.85f * smooth(0.9f, 1.6f, t));
    mono(B, 590, 454, 11, "refused", DIM, 0.85f * smooth(1.2f, 1.9f, t));

    line(B, 56, 496, 664, 496, 1.0f, LINE, 0.9f * smooth(1.4f, 2.0f, t));

    for (int i = 0; i < 45; ++i) {
        int col = i / 15, row = i % 15;
        float a = smooth(1.8f + (col * 15 + row) * 0.045f, 2.4f + (col * 15 + row) * 0.045f, t);
        mono(B, 56 + col * 208, 534 + row * 34, 11, APPLETS[i], (i % 7 == 3) ? AMB : INK, 0.88f * a);
    }

    if (t > 5.4f) mono(B, 56, 1020, 11.5f, "every exit code matched the host; every byte of stdout matched the host", DIM,
                       0.85f * smooth(5.4f, 6.2f, t));
}

/* ---------------------------------------------------------------- scene 4: the hard ones */
static void scene_hard(u8 *B, float t) {
    mono_track(B, 56, 350, 11, "NOT ONE OF THEM IS A PRINT", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    struct { const char *n, *note; int b, s; } row[6] = {
        {"sh", "runs a command through a shell", 14, 29},
        {"awk", "parses and evaluates a program", 17, 28},
        {"hexdump", "decodes binary into readable words", 296, 28},
        {"sha256sum", "105 bytes of digest", 105, 26},
        {"sed", "rewrites a file in place of yours", 57, 27},
        {"ls", "reads a directory, sorts it", 51, 37},
    };
    for (int i = 0; i < 6; ++i) {
        float a = smooth(0.5f + i * 0.5f, 1.2f + i * 0.5f, t);
        float y = 420.0f + i * 92.0f;
        mono(B, 56, y, 15, row[i].n, INK, 0.9f * a);
        mono(B, 56, y + 26, 10.5f, row[i].note, DIM, 0.8f * a);
        char buf[32];
        snprintf(buf, sizeof buf, "%d B", row[i].b);
        mono(B, 664 - mono_width(13, buf), y, 13, buf, AMB, 0.9f * a);
        snprintf(buf, sizeof buf, "%d calls", row[i].s);
        mono(B, 664 - mono_width(10.5f, buf), y + 26, 10.5f, buf, DIM, 0.8f * a);
    }
    if (t > 5.6f) mono_c(B, 360, 1010, 12, "each one: exit 0, denied 0, stdout identical to the host", AMB,
                         0.9f * smooth(5.6f, 6.4f, t));
}

/* ---------------------------------------------------------------- scene 5: the invitation */
static void scene_verify(u8 *B, float t) {
    anton_c(B, 360, 560, 40, "DO NOT BELIEVE IT", INK, smooth(0.3f, 1.1f, t));
    mono_c(B, 360, 650, 15, "$ make test", INK, 0.95f * smooth(0.9f, 1.7f, t));
    mono_c(B, 360, 706, 12, "forty five programs, byte for byte, against your own machine", DIM,
           0.85f * smooth(1.6f, 2.4f, t));

    line(B, 170, 762, 550, 762, 1.0f, LINE, 0.9f * smooth(2.2f, 2.8f, t));

    mono_c(B, 360, 814, 13, "that is the whole claim, and it has no adjectives in it", AMB, 0.92f * smooth(2.8f, 3.6f, t));
    mono(B, 56, 1150, 11, "wemu · static busybox 1.36.1 · 2026-12-14", INK, 0.75f * smooth(3.8f, 4.6f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/prog.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "progfilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "progfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_mechanism(B, t - T1);
        else if (t < T3) scene_wall(B, t - T2);
        else if (t < T4) scene_hard(B, t - T3);
        else scene_verify(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "progfilm write failed at frame %d\n", fr); return 1; }
    }
    fprintf(stderr, "progfilm: %s %d frames %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
