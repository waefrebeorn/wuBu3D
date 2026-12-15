/* curvfilm.c — WU BU MATH 03: THE CURVATURE IS A RULER
 *
 * The subject is the correction in jobsearch/math/WuBu_MATH_CORRECTIONS.md: a level of the WuBu nesting cannot
 * carry its own curvature, because constant curvature is an intrinsic property of the metric. The film proves it
 * with the scaling identity rather than asserting it, and then credits the two papers that already own the words
 * "mixed curvature" and "nested hyperbolic spaces".
 *
 * Checked before the render (numbers on screen come from this):
 *   d_c(x,y) = (1/sqrt(c)) arcosh(1 + 2c|x-y|^2 / ((1-c|x|^2)(1-c|y|^2)))
 *   identity  d_c(x,y) = (1/sqrt(c)) d_1(sqrt(c)x, sqrt(c)y)      residual 0.0e+00 for c = 0.25, 1, 4
 *   points (0.2,0) and (0.45,0):  d = 0.514325 / 0.563935 / 1.048571 for c = 0.25 / 1 / 4   (factor 2.039)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 4.70f
#define T2 10.50f
#define T3 17.90f
#define T4 24.50f
#define FILM_SECONDS 35.0f

static void dot(u8 *B, float x, float y, float r, const u8 c[3], float a) {
    for (int j = (int)(y - r); j <= (int)(y + r); ++j) {
        float dy = (float)j - y;
        float w = sqrtf(r * r - dy * dy);
        if (w < 0) continue;
        line(B, x - w, (float)j + 0.5f, x + w, (float)j + 0.5f, 1.0f, c, a);
    }
}

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    float wnum = mono_width(11, "WUBU MATH") + 9 * 2.6f;
    mono(B, 56 + wnum + 14, 60, 11, "/ 03", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    /* a single ball behind the title: the whole film is about one ball and what it can hold */
    float g = ease_out(clampf(t / 2.2f, 0, 1));
    arc(B, 360, 600, 40 + 200 * g, 0, 2 * MPIF, 1.3f, TEAL, 0.25f * g);

    float a_rule = smooth(0.45f, 1.55f, t);
    line(B, 360 - 130 * a_rule, 470, 360 + 130 * a_rule, 470, 1.4f, AMB, 0.9f);

    anton_c(B, 360, 510, 58, "THE CURVATURE", INK, smooth(0.8f, 1.6f, t));
    anton_c(B, 360, 580, 58, "IS A RULER", AMB, smooth(1.1f, 1.9f, t));
    mono_c(B, 360, 672, 13, "a level cannot carry its own c", DIM, smooth(2.0f, 2.7f, t));
    mono_c(B, 360, 698, 11.5f, "one ball, one curvature, many radii", DIM, smooth(2.3f, 3.0f, t));
    mono_c(B, 360, 1180, 11, "checked against WuBu_MATH_CORRECTIONS, section 3", DIM, smooth(2.6f, 3.3f, t) * 0.9f);
}

/* ---------------------------------------------------------------- scene 2: same picture, different distance */
static void scene_pair(u8 *B, float t) {
    const float R = 152, y = 560;
    const float cx[2] = {196, 524};
    const float c[2] = {1.0f, 4.0f};
    const char *lab[2] = {"c = 1", "c = 4"};

    for (int i = 0; i < 2; ++i) {
        float g = ease_out(clampf((t - 0.2f - i * 0.3f) / 0.9f, 0, 1));
        arc(B, cx[i], y, R, 0, 2 * MPIF, 1.5f, INK, 0.55f * g);
        /* the two points sit at 0.2 and 0.45 of the radius in both pictures: identical geometry drawn twice */
        dot(B, cx[i] + 0.20f * R, y, 5.0f, AMB, 0.95f * g);
        dot(B, cx[i] + 0.45f * R, y - 0.10f * R, 5.0f, AMB, 0.95f * g);
        line(B, cx[i] + 0.20f * R, y, cx[i] + 0.45f * R, y - 0.10f * R, 1.2f, AMB, 0.5f * g);
        mono_c(B, cx[i], y - R - 26, 13, lab[i], INK, 0.9f * g);
    }

    mono_c(B, 360, 750, 13, "the same coordinates, drawn the same way, in two curvatures", DIM, smooth(1.0f, 1.7f, t));
    mono_c(B, 360, 778, 11.5f, "the picture cannot show the difference. the distance can.", DIM, smooth(1.3f, 2.0f, t) * 0.85f);

    float n = smooth(1.8f, 2.6f, t);
    mono(B, 120, 852, 12, "d(0.2 , 0.45) at c = 1  ->  0.563935", INK, 0.9f * n);
    mono(B, 120, 884, 12, "d(0.2 , 0.45) at c = 4  ->  1.048571", AMB, 0.95f * n);
    mono_c(B, 360, 956, 13, "a factor of 2.04 for moving a number", DIM, smooth(2.4f, 3.2f, t));
}

/* ---------------------------------------------------------------- scene 3: the identity */
static void scene_identity(u8 *B, float t) {
    mono_track(B, 56, 250, 12, "WHY", 2.4f, AMB, smooth(0.2f, 0.9f, t));
    mono_c(B, 360, 340, 18, "d_c(x,y)  =  (1/sqrt(c)) d_1( sqrt(c)x , sqrt(c)y )", INK, smooth(0.5f, 1.4f, t));
    mono_c(B, 360, 380, 11.5f, "scale the coordinates, divide the distance: nothing has changed", DIM, smooth(0.9f, 1.6f, t));
    line(B, 90, 424, 630, 424, 1.0f, LINE, 0.9f * smooth(1.2f, 1.8f, t));

    const char *rows[3] = {"c = 0.25   0.644358 = 0.644358",
                           "c = 1      0.684279 = 0.684279",
                           "c = 4      0.977706 = 0.977706"};
    for (int i = 0; i < 3; ++i)
        mono(B, 96, 470 + i * 34, 12.5f, rows[i], INK, 0.9f * smooth(1.6f + i * 0.22f, 2.3f + i * 0.22f, t));
    mono(B, 96, 590, 11.5f, "left: measured at c      right: measured at 1 after rescaling", DIM, 0.7f * smooth(2.6f, 3.3f, t));
    mono(B, 96, 616, 11.5f, "residual 0.0e+00 in all three rows", AMB, 0.85f * smooth(2.9f, 3.6f, t));

    mono_c(B, 360, 700, 13, "curvature is a choice of unit, not a second degree of freedom", DIM, smooth(3.2f, 4.0f, t));
    mono_c(B, 360, 760, 12, "two curvatures describe the same geometry twice", DIM, 0.8f * smooth(3.6f, 4.4f, t));
    mono_c(B, 360, 788, 12, "so neither can sit inside the other as a metric subspace", AMB, 0.9f * smooth(4.0f, 4.8f, t));
}

/* ---------------------------------------------------------------- scene 4: what a level actually is */
static void scene_levels(u8 *B, float t) {
    const float cx = 360, cy = 620, R = 280;
    arc(B, cx, cy, R, 0, 2 * MPIF, 1.4f, INK, 0.55f);
    const float rr[3] = {0.4621f, 0.7616f, 0.9051f};
    for (int i = 0; i < 3; ++i) {
        float g = ease_out(clampf((t - 0.25f - i * 0.45f) / 0.9f, 0, 1));
        const u8 *col = (i == 2) ? AMB : TEAL;
        arc(B, cx, cy, R * rr[i], -MPIF * 0.5f, -MPIF * 0.5f + 2 * MPIF * g, 2.2f, col, 0.92f);
    }
    mono_c(B, 360, 250, 12.5f, "one c for the whole ball", DIM, smooth(0.6f, 1.3f, t));
    mono_c(B, 360, 980, 14, "a level is a radius, not a curvature", AMB, smooth(1.2f, 2.0f, t));
    mono_c(B, 360, 1012, 11.5f, "the same c, three learned scales, three reach depths", DIM, 0.85f * smooth(1.6f, 2.4f, t));
}

/* ---------------------------------------------------------------- scene 5: credit */
static void scene_credit(u8 *B, float t) {
    mono_track(B, 56, 300, 12, "PRIOR ART, NAMED", 2.4f, AMB, smooth(0.2f, 0.9f, t));

    const char *a[3] = {"mixed curvature by product space   Gu, Sala, Gunel, Re    ICLR 2019",
                        "the name nested hyperbolic spaces  Fan, Yang, Vemuri      arXiv 2112.03402, 2021",
                        "the Poincare ball itself           Nickel, Kiela           2017"};
    for (int i = 0; i < 3; ++i)
        mono(B, 56, 372 + i * 42, 11, a[i], DIM, 0.9f * smooth(0.9f + i * 0.3f, 1.7f + i * 0.3f, t));

    line(B, 56, 524, 664, 524, 1.0f, LINE, 0.9f * smooth(2.0f, 2.6f, t));

    mono(B, 56, 570, 12, "ours", AMB, 0.9f * smooth(2.4f, 3.1f, t));
    mono(B, 56, 600, 11.5f, "radius nesting at one c, a learned scale per level,", INK, 0.9f * smooth(2.6f, 3.3f, t));
    mono(B, 56, 626, 11.5f, "and an SO(n) rotation in the tangent plane between levels", INK, 0.9f * smooth(2.8f, 3.5f, t));
    mono(B, 56, 652, 11, "the code that does it: ENCODERS/hash-mind/wubu_nesting_impl.py", DIM, 0.8f * smooth(3.0f, 3.7f, t));

    mono_c(B, 360, 820, 13, "the honest version of the claim is the one that names the competition", DIM,
           0.9f * smooth(3.8f, 4.7f, t));
    mono_c(B, 360, 850, 11.5f, "and then says exactly which part is new", AMB, 0.9f * smooth(4.2f, 5.1f, t));

    mono(B, 56, 1180, 11, "github.com/waefrebeorn", DIM, 0.85f * smooth(5.0f, 6.0f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/curv.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "curvfilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "curvfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_pair(B, t - T1);
        else if (t < T3) scene_identity(B, t - T2);
        else if (t < T4) scene_levels(B, t - T3);
        else scene_credit(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "curvfilm: write failed at %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rcurvfilm %d/%d", fr, to);
    }
    fprintf(stderr, "\ncurvfilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
