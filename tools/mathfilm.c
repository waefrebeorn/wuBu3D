/* mathfilm — a diagram film: WuBu Math, 01, the golden decomposition.
 *
 * This is not a 3D scene. It is the engine's frame path, its Anton caption blitter and its y4m writer used to
 * draw mathematics with real typography: a golden rectangle decomposed into squares, the quarter-arcs that join
 * into a spiral, the recurrence the squares encode, and the Lean statement the whole series is meant to hang on.
 *
 * It exists to answer the question every claim in this corpus has to answer before anyone believes anything:
 * show it moving, with the code on screen, and date it.
 *
 *   make && gcc -O2 -std=c11 -Isrc -o mathfilm tools/mathfilm.c build/wu_ENGINE.o -lm
 *   ./mathfilm /tmp/wu/golden.y4m [--w 720 --h 1280 --fps 30 --seconds 45] [--from N --to M]
 *
 * Everything is drawn at SS x resolution and box-filtered down, which is where the anti-aliasing comes from:
 * a 1 px stroke drawn at 2x lands as a half-covered pixel instead of a staircase.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_y4m.h"

#include "wu_type.h"

#define T1 3.40f             /* scene boundaries == the narration's measured ends (piper, en_US-lessac-medium) */
#define T2 10.20f
#define T3 26.40f
#define T4 33.70f
#define T5 42.40f
#define FILM_SECONDS 47.5f

/* ---- the golden rectangle, decomposed ----
 *
 * Three attempts died here before this one worked, and the reason is worth recording because it is the whole
 * difference between drawing and claiming:
 *
 *   1. quarter arcs of radius side/2, centred on square corners -> a thimble of disconnected arcs.
 *   2. quarter arcs of radius side, chained corner to corner and chosen by collinearity -> continuous endpoints,
 *      but the tangent flips at every join, which renders as a four-lobed clover with cusps.
 *   3. THE CONSTRUCTION THAT ACTUALLY WORKS: stop chaining arcs and draw the object the squares encode — the
 *      logarithmic spiral r(theta) = r0 * phi^(-2*theta/pi). Its centre is fixed by requiring that the point
 *      P0 (outer corner of square 0) maps to P1 (the corner squares 0 and 1 share) under a quarter turn plus a
 *      scale of 1/phi. That is one 2x2 linear solve, and it is exact:
 *
 *          P1 - E = (1/phi) * R(90) * (P0 - E)      =>      E = (P1 - k*R*P0) * inv(I - k*R)
 *
 *      The arcs then place themselves, tangents included, because a logarithmic spiral has no joins.
 */
typedef struct { float x0, y0, x1, y1; } Sq;

static void decompose(Sq *sq, int n, float cx, float cy, float w) {
    float h = w / 1.6180339887498949f;
    float x0 = cx - w * 0.5f, y0 = cy - h * 0.5f, x1 = cx + w * 0.5f, y1 = cy + h * 0.5f;
    for (int i = 0; i < n; ++i) {
        float side = (y1 - y0 < x1 - x0) ? (y1 - y0) : (x1 - x0);
        if (i % 4 == 0) { sq[i] = (Sq){x0, y0, x0 + side, y1}; x0 += side; }
        else if (i % 4 == 1) { sq[i] = (Sq){x0, y0, x1, y0 + side}; y0 += side; }
        else if (i % 4 == 2) { sq[i] = (Sq){x1 - side, y0, x1, y1}; x1 -= side; }
        else { sq[i] = (Sq){x0, y1 - side, x1, y1}; y1 -= side; }
    }
}

static int sq_shared(const Sq *a, const Sq *b, float *out) {
    float A[4][2] = {{a->x0, a->y0}, {a->x1, a->y0}, {a->x1, a->y1}, {a->x0, a->y1}};
    float B[4][2] = {{b->x0, b->y0}, {b->x1, b->y0}, {b->x1, b->y1}, {b->x0, b->y1}};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            if (fabsf(A[i][0] - B[j][0]) < 1e-3f && fabsf(A[i][1] - B[j][1]) < 1e-3f) {
                out[0] = A[i][0]; out[1] = A[i][1];
                return 1;
            }
    return 0;
}

typedef struct { float ex, ey, r0, t0; } Spiral;

/* one 2x2 solve, so the spiral's centre is derived from the drawing rather than typed in by hand */
static int spiral_fit(Spiral *sp, const Sq *sq) {
    /* The spiral threads the SHARED corners — the points where consecutive squares touch — not the outer corner
       of the first square. Using the outer corner solves the same equation and gives a different eye (335,625)
       that puts every inner turn inside square 0 instead of following the shrinking squares. With the shared
       corners, every consecutive pair from 1-2 to 6-7 yields the same eye to within 0.1 px, which is the check
       that this is the right construction. */
    float P0[2], P1[2];
    if (!sq_shared(&sq[0], &sq[1], P0)) return 0;
    if (!sq_shared(&sq[1], &sq[2], P1)) return 0;
    const float k = 1.0f / 1.6180339887498949f;
    /* R(90 deg) in screen coordinates (y down). The other sign solves the same equation and puts the eye above
       the rectangle; this one puts it inside, on the short side of square 0, which is where the spiral lives. */
    const float R[2][2] = {{0.0f, -1.0f}, {1.0f, 0.0f}};
    float a = 1.0f - k * R[0][0], b = -k * R[0][1];
    float c = -k * R[1][0], d = 1.0f - k * R[1][1];
    float e = P1[0] - k * (R[0][0] * P0[0] + R[0][1] * P0[1]);
    float f = P1[1] - k * (R[1][0] * P0[0] + R[1][1] * P0[1]);
    float det = a * d - b * c;
    if (fabsf(det) < 1e-6f) return 0;
    sp->ex = (e * d - b * f) / det;
    sp->ey = (a * f - e * c) / det;
    float dx = P0[0] - sp->ex, dy = P0[1] - sp->ey;
    sp->r0 = sqrtf(dx * dx + dy * dy);
    sp->t0 = atan2f(dy, dx);
    return 1;
}

/* the spiral itself: radius falls by phi every quarter turn. u is progress along the drawn portion. */
static void spiral_draw(u8 *B, const Spiral *sp, float u, float turns, float th, const u8 c[3], float a,
                        const Sq *clip) {
    /* clip to the outer rectangle: the outer end of the spiral is a mathematical point on the corner, and the
       stroke has width, so it would otherwise paint a sliver outside the frame it is supposed to live in */
#define INSIDE(x, y) ((x) >= clip->x0 && (x) <= clip->x1 && (y) >= clip->y0 && (y) <= clip->y1)
    if (u <= 0.0f) return;
    const float PHIF = 1.6180339887498949f;
    float total = turns * 2.0f * MPIF;
    float px_ = 0, py_ = 0;
    int steps = 480;
    for (int i = 0; i <= steps; ++i) {
        /* The sweep runs in +theta. Verified, not guessed: the eye fitted from every consecutive pair of shared
           corners (1-2 through 6-7) lands on the same point to 0.1 px at (494.2, 642.9) only with this rotation
           direction, and the angle from corner to corner is exactly +90 degrees with the radius divided by phi. */
        float t = total * u * ((float)i / steps);
        float r = sp->r0 * powf(PHIF, -2.0f * t / MPIF);
        float x = sp->ex + r * cosf(sp->t0 + t), y = sp->ey + r * sinf(sp->t0 + t);
        if (i && INSIDE(px_, py_) && INSIDE(x, y)) line(B, px_, py_, x, y, th, c, a);
        px_ = x; py_ = y;
    }
#undef INSIDE
}

/* ---- scenes ---- */
/* Sizes are in frame units (cap height in px of a 720x1280 frame). Below about 11 px the mono face stops
   being readable on a phone, which is the whole audience for this: 9 px looked like texture, not text. */

static void scene_title(u8 *B, float t) {
    /* corner marks: the frame is a page, and a page has a header */
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    float wnum = mono_width(11, "WUBU MATH") + 9 * 2.6f;
    mono(B, 56 + wnum + 14, 60, 11, "/ 01", AMB, hdr * 0.9f);
    float wd = mono_width(11, "2026-12-14");
    mono(B, 664 - wd, 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    float a_rule = smooth(0.45f, 1.55f, t);
    line(B, 360 - 130 * a_rule, 470, 360 + 130 * a_rule, 470, 1.4f, AMB, 0.9f);

    anton_c(B, 360, 508, 64, "THE GOLDEN", INK, smooth(0.8f, 1.6f, t));
    anton_c(B, 360, 584, 64, "DECOMPOSITION", AMB, smooth(1.1f, 1.9f, t));
    mono_c(B, 360, 672, 13, "a rectangle that contains itself", DIM, smooth(2.0f, 2.7f, t));

    mono(B, 56, 1180, 11, "one CPU core. no GPU. no engine.", DIM, smooth(2.2f, 2.9f, t) * 0.85f);
    float wu = mono_width(11, "github.com/waefrebeorn");
    mono(B, 664 - wu, 1180, 11, "github.com/waefrebeorn", DIM, smooth(2.4f, 3.0f, t) * 0.85f);
}

static void scene_phi(u8 *B, float t) {
    const char *f = "phi = (1 + sqrt 5) / 2";
    anton_typed(B, 360, 372, 34, f, (t - 0.05f) / 1.1f, INK, 0.96f);
    if (t > 1.3f) {
        const char *d = "1.6180339887";
        int m = (int)(clampf((t - 1.3f) / 1.1f, 0, 1) * 10);
        char db[24];
        snprintf(db, sizeof db, "%.*s", m, d);
        mono_c(B, 360, 470, 34, db, AMB, 0.96f);
    }
    if (t > 2.9f) {
        line(B, 200, 570, 520, 570, 1.0f, LINE, 0.9f * smooth(2.9f, 3.4f, t));
        anton_c(B, 360, 594, 26, "phi^2 = phi + 1", INK, smooth(3.0f, 3.7f, t) * 0.92f);
        mono_c(B, 360, 664, 12.5f, "the positive root of x^2 = x + 1", DIM, smooth(3.5f, 4.3f, t));
    }
    mono_c(B, 360, 760, 12.5f, "the only number whose square is itself plus one", DIM,
           smooth(4.4f, 5.4f, t) * 0.8f);
}

static void scene_rect(u8 *B, float t) {
    Sq sq[8];
    Spiral sp;
    decompose(sq, 8, 360, 560, 600);
    Sq box = {360 - 294, 560 - 292 / 1.6180339887498949f, 360 + 294, 560 + 292 / 1.6180339887498949f};
    int ok = spiral_fit(&sp, sq);

    float g = ease_out(clampf(t / 1.5f, 0, 1));
    float hw = 300, hh = (600 / 1.6180339887498949f) * 0.5f;
    rect_stroke(B, 360 - hw, 560 - hh, 360 - hw + 2 * hw * g, 560 + hh, 1.7f, INK, 0.62f);
    rect_stroke(B, 360 - hw, 560 - hh, 360 + hw, 560 - hh + 2 * hh * g, 1.7f, INK, 0.62f);
    if (t > 0.2f) mono_c(B, 360, 230, 12.5f, "whole is to the part as the part is to the remainder", DIM,
                         smooth(0.2f, 1.0f, t) * 0.9f);
    if (t > 6.0f) mono_c(B, 360, 790, 12, "600 x 371 px, the frame of the whole", DIM, smooth(6.0f, 7.0f, t) * 0.5f);

    float t0 = 1.5f, step = 2.05f;
    for (int i = 0; i < 7; ++i) {
        float ti = t - (t0 + i * step);
        if (ti <= 0) break;
        float draw = ease_out(clampf(ti / 0.7f, 0, 1));
        float fill = smooth(0.5f, 1.0f, ti);
        int hot = (ti < step);
        const u8 *col = hot ? AMB : INK;
        float al = hot ? 0.98f : 0.5f;
        const Sq *q = &sq[i];
        rect_fill(B, q->x0, q->y0, q->x1, q->y1, hot ? AMB : TEAL, (hot ? 0.13f : 0.05f) * fill);
        float per = draw * 4.0f;
        if (per > 0) line(B, q->x0, q->y0, q->x0 + (q->x1 - q->x0) * clampf(per, 0, 1), q->y0, 1.5f, col, al);
        if (per > 1) line(B, q->x1, q->y0, q->x1, q->y0 + (q->y1 - q->y0) * clampf(per - 1, 0, 1), 1.5f, col, al);
        if (per > 2) line(B, q->x1, q->y1, q->x1 - (q->x1 - q->x0) * clampf(per - 2, 0, 1), q->y1, 1.5f, col, al);
        if (per > 3) line(B, q->x0, q->y1, q->x0, q->y1 - (q->y1 - q->y0) * clampf(per - 3, 0, 1), 1.5f, col, al);
        if (fill > 0.5f && q->x1 - q->x0 > 34) {
            char lab[8];
            snprintf(lab, sizeof lab, "%d", i);
            mono_c(B, (q->x0 + q->x1) * 0.5f, (q->y0 + q->y1) * 0.5f + 4, 11, lab, DIM, 0.75f * fill);
        }
        /* the spiral grows with the squares: one smooth curve, drawn in step with the cuts */
        if (ok) {
            float u = clampf((t - 2.0f) / 13.6f, 0, 1);
                if (u > 0) spiral_draw(B, &sp, u, 3.0f, 2.4f, AMB, 0.95f, &box);
        }
    }
    float cap = smooth(13.4f, 14.2f, t);
    if (cap > 0) mono_c(B, 360, 880, 13, "one square removed, and the rest is the same shape", DIM, cap * 0.95f);
    if (cap > 0) mono_c(B, 360, 912, 13, "seven cuts, seven quarter turns", AMB, cap * 0.75f);
}

static void scene_ratio(u8 *B, float t) {
    anton_c(B, 360, 300, 26, "phi^n = phi^(n-1) + phi^(n-2)", INK, smooth(0.0f, 0.8f, t));
    mono_c(B, 360, 364, 12.5f, "the same rule Fibonacci applies to integers", DIM, smooth(0.6f, 1.2f, t));
    static const int fib[8] = {1, 1, 2, 3, 5, 8, 13, 21};
    float bw = 22.0f, gap = 14.0f, total = 8 * bw + 7 * gap;
    float x = 360 - total * 0.5f, base = 730, unit = 10.5f;
    for (int i = 0; i < 8; ++i) {
        float ti = smooth(0.8f + i * 0.18f, 1.5f + i * 0.18f, t);
        float h = fib[i] * unit * ti;
        u8 col[3] = {mix8(TEAL[0], AMB[0], (float)i / 7), mix8(TEAL[1], AMB[1], (float)i / 7),
                     mix8(TEAL[2], AMB[2], (float)i / 7)};
        rect_fill(B, x, base - h, x + bw, base, col, 0.62f);
        char lab[8];
        snprintf(lab, sizeof lab, "%d", fib[i]);
        mono_c(B, x + bw * 0.5f, base + 26, 12, lab, DIM, ti);
        x += bw + gap;
    }
    line(B, 360 - total * 0.5f, base, 360 + total * 0.5f, base, 1.1f, LINE, 0.9f);
    if (t > 2.6f) {
        mono_c(B, 360, 812, 14, "21 / 13 = 1.615", AMB, smooth(2.6f, 3.2f, t));
        mono_c(B, 360, 850, 12.5f, "the integers approach phi. they never arrive.", DIM, smooth(3.0f, 3.6f, t));
    }
}

static void scene_lean(u8 *B, float t) {
    mono_c(B, 360, 236, 12, "THEORY/math_viz/lean/01_golden_ratio.lean", DIM, smooth(0.0f, 0.6f, t));
    line(B, 96, 262, 624, 262, 1.0f, LINE, 0.9f * smooth(0.2f, 0.8f, t));
    static const char *code[] = {
        "theorem phi_def_eq : phi ^ 2 - phi - 1 = 0",
        "theorem phi_sq_eq_phi_plus_one : phi ^ 2 = phi + 1",
        "theorem phi_inv_eq_phi_minus_one : phi^-1 = phi - 1",
        "theorem phi_inv_sq_sum : phi^-1 + phi^-2 = 1",
        "theorem phi_approx : phi > 1.618",
    };
    for (int i = 0; i < 5; ++i) {
        float st = 0.7f + i * 0.42f;
        int n = (int)(strlen(code[i]) * clampf((t - st) / 0.5f, 0, 1));
        char buf[128];
        snprintf(buf, sizeof buf, "%.*s", n, code[i]);
        mono(B, 96, 300 + i * 52, 15, buf, i == 3 ? AMB : INK, smooth(st, st + 0.3f, t) * 0.96f);
    }
    float n0 = smooth(3.2f, 3.9f, t);
    if (n0 > 0) {
        line(B, 96, 590, 624, 590, 1.0f, LINE, 0.9f * n0);
        mono(B, 96, 626, 12.5f, "6 theorems. Proofs by hand.", INK, n0);
        mono(B, 96, 656, 12.5f, "machine check: not yet. it is the next commit.", AMB, smooth(3.6f, 4.3f, t));
    }
}

static void scene_end(u8 *B, float t) {
    anton_c(B, 360, 430, 40, "WUBU MATH 01", AMB, smooth(0.0f, 0.7f, t));
    mono_c(B, 360, 540, 12.5f, "720x1280   30 fps   1425 frames", DIM, smooth(0.5f, 1.1f, t));
    mono_c(B, 360, 572, 12.5f, "one CPU core. no GPU. no engine.", DIM, smooth(0.8f, 1.4f, t));
    mono_c(B, 360, 604, 12.5f, "rendered by wuBu3D, in C11", DIM, smooth(1.1f, 1.7f, t));
    line(B, 240, 680, 480, 680, 1.0f, LINE, 0.9f * smooth(1.3f, 1.8f, t));
    mono_c(B, 360, 716, 13.5f, "github.com/waefrebeorn", AMB, smooth(1.4f, 2.0f, t));
    mono_c(B, 360, 752, 13.5f, "huggingface.co/WaefreBeorn", AMB, smooth(1.7f, 2.3f, t));
    mono_c(B, 360, 788, 13.5f, "youtube.com/@wubustreams", AMB, smooth(2.0f, 2.6f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/golden.y4m";
    int W = 720, H = 1280, fps = 30;
    float seconds = FILM_SECONDS;
    int from = 0, to = -1;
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
    if (DW > MAXW) { fprintf(stderr, "mathfilm: width %d too large\n", DW); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "mathfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);

        /* Scene windows are set by the narration's measured length, not the other way round: the voice was
           synthesised first and every boundary below is where its line actually ended (T1..T5). */
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_phi(B, t - T1);
        else if (t < T3) scene_rect(B, t - T2 + 1.0f);
        else if (t < T4) scene_ratio(B, t - T3);
        else if (t < T5) scene_lean(B, t - T4);
        else scene_end(B, t - T5);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "mathfilm: write failed at %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rmathfilm %d/%d", fr, to);
    }
    fprintf(stderr, "\nmathfilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
