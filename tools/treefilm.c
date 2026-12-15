/* treefilm.c — WU BU MATH 04: TREE LEVEL OR NOT
 *
 * The subject is the loop-rationality dichotomy from WuBu_MATH_CORRECTIONS section 5: in a 26-row atlas of measured
 * observables, exactly 16 coefficients decompose over the declared atom set (alpha, m_e/m_p, pi, zeta(3), ...) and
 * exactly 10 do not - and every one of the 10 carries a loop integral, a soft/collinear logarithm, a renormalisation
 * scale, or a transcendental root. The rows and the pass/fail labels on screen are read straight out of
 * jobsearch/osint/atlas_test.json, not retyped from memory: Counter over the file gives 16 pass, 10 fail, 26 total.
 *
 * The film also states what part of this is not new: tree amplitudes are rational functions and loop amplitudes need
 * a larger function space (Badger, Henn, Plefka, Zoia, arXiv:2306.05976). The audit over 26 measured rows is the part
 * that is theirs, and the film says so on the credit card rather than in a footnote.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 6.20f
#define T2 13.90f
#define T3 20.00f
#define T4 27.10f
#define FILM_SECONDS 36.0f

/* index, name, closed(1)/open(0) — order is the atlas order, which puts the clean block first */
static const struct { const char *name; int closed; } ROWS[26] = {
    /* ATLAS ORDER, not grouped: row 25 is a pass sitting between two open rows, and the grid says so. */
    {"Hydrogenic energy E_n", 1},      {"Bohr radius a0", 1},           {"Polarizability (H 1s)", 1},
    {"Einstein A (dipole)", 1},        {"Larmor power P", 1},           {"de Broglie", 1},
    {"Hawking T_H", 1},                {"Unruh T_U", 1},                {"de Sitter T_dS", 1},
    {"Thomson cross section", 1},      {"Rutherford", 1},               {"Rayleigh", 1},
    {"Casimir pressure", 1},           {"Photon density n_gamma", 1},   {"Unruh-DeWitt rate", 1},
    {"Electron anomaly a_e", 0},       {"Lamb shift (leading logs)", 0}, {"Euler-Heisenberg L_eff", 0},
    {"Wien peak", 0},                  {"Running alpha(q2)", 0},        {"Bremsstrahlung spectrum", 0},
    {"Bethe stopping power", 0},       {"Vacuum polarization", 0},      {"Delbruck scattering", 0},
    {"Photoionization threshold", 1},  {"van der Waals C6", 0}
};

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU MATH") + 9 * 2.6f + 14, 60, 11, "/ 04", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    float a_rule = smooth(0.45f, 1.55f, t);
    line(B, 360 - 150 * a_rule, 430, 360 + 150 * a_rule, 430, 1.4f, AMB, 0.9f);

    anton_c(B, 360, 470, 64, "TREE LEVEL", INK, smooth(0.8f, 1.6f, t));
    anton_c(B, 360, 544, 64, "OR NOT", AMB, smooth(1.1f, 1.9f, t));
    mono_c(B, 360, 646, 13, "the boundary of our own postulate", DIM, smooth(1.9f, 2.6f, t));
    mono_c(B, 360, 672, 11.5f, "26 measured observables, 16 closed, 10 open", DIM, smooth(2.2f, 2.9f, t));

    /* the count drawn as a proportion bar: 16 of 26 */
    float g = ease_out(clampf((t - 2.6f) / 1.4f, 0, 1));
    if (g > 0) {
        float x0 = 108, x1 = 612, w = 16.0f / 26.0f;
        line(B, x0, 760, x0 + (x1 - x0) * g, 760, 5.0f, LINE, 0.9f);
        line(B, x0, 760, x0 + (x1 - x0) * w * g, 760, 5.0f, AMB, 0.95f);
        mono(B, x0, 792, 11, "16 closed", AMB, 0.9f * g);
        mono(B, x1 - mono_width(11, "10 open"), 792, 11, "10 open", DIM, 0.9f * g);
    }
    mono_c(B, 360, 1180, 11, "rows in atlas order, from osint/atlas_test.json", DIM, smooth(2.6f, 3.3f, t) * 0.85f);
}

static void scene_grid(u8 *B, float t) {
    mono_track(B, 56, 300, 11, "THE ATLAS, ROW BY ROW", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    for (int i = 0; i < 26; ++i) {
        int col = (i < 13) ? 0 : 1, row = i % 13;
        float x = col ? 372.0f : 56.0f;
        float y = 392.0f + row * 36.0f;
        float a = smooth(0.35f + i * 0.21f, 0.75f + i * 0.21f, t);
        if (a <= 0) continue;
        const u8 *col_c = ROWS[i].closed ? INK : AMB;
        char num[8];
        snprintf(num, sizeof num, "%02d", i + 1);
        mono(B, x, y, 10, num, DIM, a * 0.55f);
        mono(B, x + 30, y, 11, ROWS[i].name, col_c, a * (ROWS[i].closed ? 0.92f : 0.95f));
    }
    mono(B, 56, 980, 11, "closed: a finite product of declared atoms", INK, 0.75f * smooth(5.6f, 6.4f, t));
    mono(B, 372, 980, 11, "open: something outside the set", AMB, 0.75f * smooth(5.8f, 6.6f, t));
}

static void scene_count(u8 *B, float t) {
    mono_track(B, 56, 240, 11, "THE COUNT", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    anton_c(B, 360, 300, 52, "16 AND 10", INK, smooth(0.4f, 1.2f, t));
    mono_c(B, 360, 380, 12, "of twenty six, with no row in between", DIM, smooth(0.8f, 1.5f, t));

    const char *kinds[4] = {"a loop integral", "a logarithm of a scale", "a soft or collinear log", "a transcendental root"};
    for (int i = 0; i < 4; ++i) {
        float a = smooth(1.4f + i * 0.45f, 2.1f + i * 0.45f, t);
        line(B, 90, 470 + i * 52, 120, 470 + i * 52, 3.0f, AMB, 0.9f * a);
        mono(B, 136, 470 + i * 52 + 4, 13, kinds[i], INK, 0.9f * a);
    }
    mono_c(B, 360, 730, 12.5f, "every open row carries at least one of these", DIM, 0.9f * smooth(3.4f, 4.2f, t));
    mono_c(B, 360, 770, 12.5f, "not one closed row carries any", AMB, 0.9f * smooth(3.8f, 4.6f, t));
}

static void scene_falsify(u8 *B, float t) {
    anton_c(B, 360, 400, 44, "WHAT WOULD KILL IT", INK, smooth(0.3f, 1.1f, t));
    mono_c(B, 360, 520, 15, "one loop level observable", AMB, smooth(1.0f, 1.8f, t));
    mono_c(B, 360, 556, 15, "that decomposes exactly closedly", AMB, smooth(1.3f, 2.1f, t));
    line(B, 150, 610, 570, 610, 1.0f, LINE, 0.9f * smooth(1.8f, 2.4f, t));
    mono_c(B, 360, 660, 13, "find that row and the dichotomy dies", INK, 0.9f * smooth(2.2f, 3.0f, t));
    mono_c(B, 360, 700, 11.5f, "a rule that cannot be killed is not a rule", DIM, 0.85f * smooth(2.6f, 3.4f, t));
}

static void scene_credit(u8 *B, float t) {
    mono_track(B, 56, 300, 11, "WHAT IS NOT NEW", 2.2f, DIM, smooth(0.2f, 0.8f, t));
    mono(B, 56, 350, 11, "tree amplitudes are rational, loop amplitudes need a larger function space", INK,
         0.9f * smooth(0.6f, 1.4f, t));
    mono(B, 56, 376, 10.5f, "Badger, Henn, Plefka, Zoia, arXiv 2306.05976", DIM, 0.85f * smooth(0.9f, 1.7f, t));

    line(B, 56, 430, 664, 430, 1.0f, LINE, 0.9f * smooth(1.6f, 2.2f, t));

    mono_track(B, 56, 480, 11, "WHAT IS OURS", 2.2f, AMB, smooth(2.0f, 2.6f, t));
    mono(B, 56, 530, 12.5f, "the audit: 26 measured rows, 16 closed, 10 open, no exceptions", INK,
         0.9f * smooth(2.2f, 3.0f, t));
    mono(B, 56, 562, 11, "and the falsifier written down before anyone asks for it", DIM, 0.85f * smooth(2.6f, 3.4f, t));

    mono_c(B, 360, 700, 13, "a postulate that survives its own boundary test is worth more", DIM,
           0.9f * smooth(3.6f, 4.4f, t));
    mono_c(B, 360, 730, 13, "than one that was never tested at all", AMB, 0.9f * smooth(4.0f, 4.8f, t));

    mono(B, 56, 1180, 11, "WuBu_MATH_CORRECTIONS section 5", DIM, 0.85f * smooth(4.6f, 5.4f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/tree.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "treefilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "treefilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_grid(B, t - T1);
        else if (t < T3) scene_count(B, t - T2);
        else if (t < T4) scene_falsify(B, t - T3);
        else scene_credit(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "treefilm: write failed at %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rtreefilm %d/%d", fr, to);
    }
    fprintf(stderr, "\ntreefilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
