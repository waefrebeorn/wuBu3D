/* osfilm.c — WU BU MATH 09: A CLEAN CLONE DOES NOT BUILD
 *
 * Measured on 2026-12-14 against github.com/waefrebeorn/WuBuOS (git clone --depth 1, 122 MB, 3,943 files):
 *
 *   test targets in mk/tests.mk ....... 763   (README and STATE.md both say 512)
 *   make hosted ....................... exit 2, "No rule to make target 'src/compiler/holyd_semantic.c'"
 *   why ............................... src/compiler is a symlink to /home/wubu/wubunos, an absolute path on one box
 *   sample of 24 targets .............. 14 exit 0, 10 exit 2
 *     of the 10: 4 missing wayland/vulkan headers, 1 uninitialised submodule,
 *                4 implicit-declaration errors that gcc 14 makes fatal, 1 the repo's own standards gate
 *   fixes verified here ............... list_cb typed bool -> test_fat32 23/23; <stdio.h> in vbe.c and
 *                                       <stdlib.h> in jit_deep_opt_test.c -> those units compile, then link fails
 *                                       with 33 undefined references (first: wubu_drm_sysfs_ok)
 *
 * The film does not claim the tree is broken beyond repair; it claims a clean clone cannot build it today, and it
 * prints the list of why, because a list is a work item and "512 targets pass" was never checked from zero.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 9.30f
#define T2 21.00f
#define T3 36.37f
#define T4 46.73f
#define FILM_SECONDS 57.0f

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU MATH") + 9 * 2.6f + 14, 60, 11, "/ 09", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    mono_track(B, 56, 430, 11, "WUBUOS, CLONED TODAY", 2.2f, DIM, smooth(0.3f, 0.9f, t));
    anton_c(B, 360, 492, 50, "A CLEAN CLONE", INK, smooth(0.5f, 1.4f, t));
    anton_c(B, 360, 558, 50, "DOES NOT BUILD", AMB, smooth(0.8f, 1.7f, t));

    /* 763 vs 512 */
    if (t > 2.0f) {
        mono(B, 96, 686, 52, "763", AMB, smooth(2.0f, 2.8f, t));
        mono(B, 96, 756, 11.5f, "test targets in mk/tests.mk", DIM, 0.85f * smooth(2.2f, 3.0f, t));
        mono(B, 390, 686, 52, "512", INK, smooth(2.4f, 3.2f, t));
        mono(B, 390, 756, 11.5f, "targets claimed on the front page", DIM, 0.85f * smooth(2.6f, 3.4f, t));
        line(B, 96, 790, 96 + 480 * ease_out(clampf((t - 3.0f) / 1.2f, 0, 1)), 604, 1.0f, LINE, 0.6f);
    }
    if (t > 3.8f) mono(B, 96, 826, 12, "neither number survives contact with a machine that is not his", DIM,
                       0.85f * smooth(3.8f, 4.6f, t));
}

/* ---------------------------------------------------------------- scene 2: the symlink */
static void scene_symlink(u8 *B, float t) {
    mono_track(B, 56, 380, 11, "WHY, LINE ONE", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 450, 15, "$ make hosted", INK, 0.9f * smooth(0.5f, 1.2f, t));
    mono(B, 56, 486, 13, "No rule to make target 'src/compiler/holyd_semantic.c'", AMB, 0.9f * smooth(0.9f, 1.7f, t));

    if (t > 2.0f) {
        mono_track(B, 56, 572, 10.5f, "AND THE REASON", 2.2f, DIM, 0.85f * smooth(2.0f, 2.6f, t));
        mono(B, 56, 612, 16, "src/compiler -> /home/wubu/wubunos", INK, 0.95f * smooth(2.2f, 3.0f, t));
        mono(B, 56, 652, 11.5f, "a symlink to an absolute path on one machine", DIM, 0.85f * smooth(2.6f, 3.4f, t));
        mono(B, 56, 680, 11.5f, "every other submodule is declared; this one is a path", DIM, 0.85f * smooth(2.9f, 3.7f, t));
    }
    if (t > 4.2f) {
        mono(B, 56, 776, 13, "eleven submodules in .gitmodules, and the twelfth is a shortcut", AMB, 0.9f * smooth(4.2f, 5.0f, t));
        mono(B, 56, 816, 12, "the clone is portable everywhere except the directory that compiles things", DIM,
             0.85f * smooth(4.8f, 5.6f, t));
    }
}

/* ---------------------------------------------------------------- scene 3: the sample */
static void scene_sample(u8 *B, float t) {
    mono_track(B, 56, 380, 11, "TWENTY FOUR TARGETS, RUN FOR REAL", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 70, 430, 62, "14", INK, smooth(0.4f, 1.2f, t));
    mono(B, 190, 430, 62, "10", AMB, smooth(0.7f, 1.5f, t));
    mono(B, 70, 506, 11.5f, "exit zero", DIM, 0.85f * smooth(0.6f, 1.4f, t));
    mono(B, 190, 506, 11.5f, "exit two", DIM, 0.85f * smooth(0.9f, 1.7f, t));

    const char *why[4] = {"4  no wayland or vulkan headers", "1  a submodule nobody initialised",
                          "4  a stale wb_lv.h ahead of the current one", "1  the repo's own standards gate"};
    for (int i = 0; i < 4; ++i) {
        float a = smooth(1.8f + i * 0.45f, 2.5f + i * 0.45f, t);
        mono(B, 92, 600 + i * 44, 12.5f, why[i], INK, 0.9f * a);
    }
    if (t > 4.0f) mono(B, 56, 810, 12, "green ones include: ntsync 80 checks, spellbook 51, aead 41, firmware 23", DIM,
                       0.85f * smooth(4.0f, 4.8f, t));
    if (t > 5.0f) mono(B, 56, 850, 12, "the tree is not empty. it is unbuilt where nobody looked.", AMB,
                       0.9f * smooth(5.0f, 5.8f, t));
}

/* ---------------------------------------------------------------- scene 4: what the fixes did */
static void scene_fixes(u8 *B, float t) {
    mono_track(B, 56, 370, 11, "THEN WE FIXED THREE THINGS", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 430, 12, "1  list_cb: int -> bool", INK, 0.9f * smooth(0.5f, 1.2f, t));
    mono(B, 96, 460, 11.5f, "fat32 callback signature predates the bool return", DIM, 0.85f * smooth(0.8f, 1.5f, t));
    mono(B, 96, 486, 11.5f, "test_fat32: 23 of 23 pass", AMB, 0.9f * smooth(1.0f, 1.7f, t));

    mono(B, 56, 540, 12, "2  #include <stdio.h> in vbe.c", INK, 0.9f * smooth(1.6f, 2.3f, t));
    mono(B, 96, 570, 11.5f, "snprintf with no declaration", DIM, 0.85f * smooth(1.9f, 2.6f, t));
    mono(B, 56, 616, 12, "3  #include <stdlib.h> in jit_deep_opt_test.c", INK, 0.9f * smooth(2.3f, 3.0f, t));
    mono(B, 96, 646, 11.5f, "setenv and unsetenv, same reason", DIM, 0.85f * smooth(2.6f, 3.3f, t));

    if (t > 3.8f) {
        mono(B, 56, 726, 12.5f, "those units compile now, and stop at the linker:", INK, 0.9f * smooth(3.8f, 4.6f, t));
        mono(B, 56, 762, 13, "33 undefined references, first wubu_drm_sysfs_ok", AMB, 0.92f * smooth(4.1f, 4.9f, t));
    }
    if (t > 5.2f) mono(B, 56, 836, 12, "each fix reveals the next layer. that is what a build is.", DIM,
                       0.85f * smooth(5.2f, 6.0f, t));
}

/* ---------------------------------------------------------------- scene 5: the list */
static void scene_close(u8 *B, float t) {
    anton_c(B, 360, 380, 44, "THE FIX IS A LIST", INK, smooth(0.3f, 1.1f, t));
    mono_c(B, 360, 470, 13, "one symlink, four includes, one callback type, one submodule,", DIM, smooth(0.9f, 1.7f, t));
    mono_c(B, 360, 502, 13, "and a linker line that names every symbol it wants", DIM, smooth(1.2f, 2.0f, t));

    line(B, 150, 560, 570, 560, 1.0f, LINE, 0.9f * smooth(1.8f, 2.4f, t));

    mono_c(B, 360, 610, 13.5f, "seven hundred and fifty thousand lines, and it comes down to a page", AMB,
           0.92f * smooth(2.4f, 3.2f, t));
    mono_c(B, 360, 666, 12, "a repo you can clone and fix is worth more than one that only builds where it was written", DIM,
           0.85f * smooth(3.2f, 4.2f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/os.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "osfilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "osfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_symlink(B, t - T1);
        else if (t < T3) scene_sample(B, t - T2);
        else if (t < T4) scene_fixes(B, t - T3);
        else scene_close(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "osfilm write failed at frame %d\n", fr); return 1; }
        if ((fr % 60) == 0) fprintf(stderr, "osfilm %d/%d\n", fr, to);
    }
    fprintf(stderr, "osfilm: %s %d frames %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
