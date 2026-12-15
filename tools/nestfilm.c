/* nestfilm.c — WU BU MATH 02: WU BU NESTING
 *
 * This film is about the architecture that is ours: nested hyperbolic levels at one curvature, with a learned
 * scale per level and a rotation-mediated transition between levels. The equations on screen are the ones in
 * ENCODERS/hash-mind/wubu_nesting_impl.py, and the numbers on screen were checked against that file's own
 * arithmetic before a single frame was drawn:
 *
 *   exp_0^c,s(v) = tanh(s*sqrt(c)*|v|/2) * v / (sqrt(c)*|v|)
 *   log_0^c,s(y) = (2/s) * atanh(sqrt(c)*|y|) / (sqrt(c)*|y|) * y        <- the "2" is the fix
 *
 * With c = 1 and |v| = 0.9: exp gives r = 0.4219, the file's log map returns 0.4500 (exactly half), and the
 * corrected map returns 0.9000. The film states the error rather than hiding it, because a lab that shows its
 * own bug and its own fix is the only kind of lab whose other claims are worth reading.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

/* scene boundaries: set from the measured length of each narration line, not from a guess */
#define T1 5.90f
#define T2 12.20f
#define T3 18.90f
#define T4 25.60f
#define FILM_SECONDS 35.0f

static void dot(u8 *B, float x, float y, float r, const u8 c[3], float a) {
    for (int j = (int)(y - r); j <= (int)(y + r); ++j) {
        float dy = (float)j - y;
        float w = sqrtf(r * r - dy * dy);
        if (w < 0) continue;
        line(B, x - w, (float)j + 0.5f, x + w, (float)j + 0.5f, 1.0f, c, a);
    }
}

static void arrow(u8 *B, float x0, float y0, float x1, float y1, float th, const u8 c[3], float a) {
    line(B, x0, y0, x1, y1, th, c, a);
    float dx = x1 - x0, dy = y1 - y0, n = sqrtf(dx * dx + dy * dy);
    if (n < 1e-4f) return;
    dx /= n; dy /= n;
    const float L = 13.0f, W = 6.0f;
    line(B, x1, y1, x1 - dx * L - dy * W, y1 - dy * L + dx * W, th, c, a);
    line(B, x1, y1, x1 - dx * L + dy * W, y1 - dy * L - dx * W, th, c, a);
}

/* the boundary of the ball: everything inside is hyperbolic space, the circle itself is at infinite distance */
static void ball(u8 *B, float cx, float cy, float R, float a) {
    arc(B, cx, cy, R, 0, 2 * MPIF, 1.5f, INK, 0.55f * a);
    for (int i = 1; i <= 3; ++i) arc(B, cx, cy, R * i / 4.0f, 0, 2 * MPIF, 1.0f, LINE, 0.5f * a);
}

/* ---------------------------------------------------------------- scene 1: title */
static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    float wnum = mono_width(11, "WUBU MATH") + 9 * 2.6f;
    mono(B, 56 + wnum + 14, 60, 11, "/ 02", AMB, hdr * 0.9f);
    float wd = mono_width(11, "2026-12-14");
    mono(B, 664 - wd, 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    /* the ball breathes behind the title while it arrives */
    float grow = ease_out(clampf(t / 2.4f, 0, 1));
    arc(B, 360, 620, 210 * grow + 40, 0, 2 * MPIF, 1.2f, TEAL, 0.22f * grow);
    arc(B, 360, 620, 150 * grow + 30, 0, 2 * MPIF, 1.0f, TEAL, 0.12f * grow);

    float a_rule = smooth(0.45f, 1.55f, t);
    line(B, 360 - 130 * a_rule, 500, 360 + 130 * a_rule, 500, 1.4f, AMB, 0.9f);

    anton_c(B, 360, 540, 62, "WU BU", INK, smooth(0.8f, 1.6f, t));
    anton_c(B, 360, 614, 62, "NESTING", AMB, smooth(1.1f, 1.9f, t));
    mono_c(B, 360, 704, 13, "nested hyperbolic levels", DIM, smooth(2.0f, 2.7f, t));
    mono_c(B, 360, 730, 12, "one curvature, a learned radius per level", DIM, smooth(2.3f, 3.0f, t));

    mono_c(B, 360, 1180, 11, "the equations on screen are from ENCODERS/hash-mind/wubu_nesting_impl.py",
           DIM, smooth(2.6f, 3.3f, t) * 0.9f);
}

/* ---------------------------------------------------------------- scene 2: the ball */
static void scene_ball(u8 *B, float t) {
    const float cx = 360, cy = 640, R = 300;
    ball(B, cx, cy, R, smooth(0.0f, 0.8f, t));

    /* equal steps of hyperbolic distance crowd toward the rim: that is the whole point of the model */
    for (int k = 0; k < 4; ++k) {
        float u = clampf((t - 0.5f - k * 0.55f) / 1.4f, 0, 1);
        if (u <= 0) continue;
        /* radius grows like tanh of the hyperbolic distance, normalised so the outermost ring sits at 0.86R */
        float d = 0.55f * (k + 1) * u;
        float r = R * tanhf(d) / tanhf(2.2f);
        arc(B, cx, cy, r, 0, 2 * MPIF, 1.1f, AMB, 0.30f * u);
    }

    dot(B, cx, cy, 4.0f, INK, 0.9f);
    mono_c(B, cx, cy + 34, 11, "the centre", DIM, smooth(1.0f, 1.6f, t));

    float lab = smooth(2.0f, 2.8f, t);
    mono_c(B, 360, 250, 11.5f, "the rim is at infinite distance", DIM, 0.9f * lab);
    arrow(B, 520, 268, 545, 400, 1.0f, DIM, 0.5f * lab);

    mono_c(B, 360, 1052, 13, "inside the ball, distance is not what a ruler says", DIM, smooth(2.6f, 3.3f, t) * 0.95f);
    mono_c(B, 360, 1078, 11.5f, "step toward the rim and each step covers less ground", DIM, smooth(3.0f, 3.7f, t) * 0.7f);
}

/* ---------------------------------------------------------------- scene 3: nesting by scale */
static void scene_nest(u8 *B, float t) {
    const float cx = 360, cy = 600, R = 300;
    /* these radii are the checked values: tanh(s*0.5)/sqrt(c) for |v| = 1, c = 1, s = 1,2,3 */
    const float rr[3] = {0.4621f, 0.7616f, 0.9051f};
    const char *sl[3] = {"s = 1", "s = 2", "s = 3"};
    const char *rl[3] = {"r = 0.462", "r = 0.762", "r = 0.905"};

    arc(B, cx, cy, R, 0, 2 * MPIF, 1.2f, INK, 0.30f);
    for (int i = 0; i < 3; ++i) {
        float ti = t - 0.30f - i * 0.55f;
        if (ti <= 0) break;
        float g = ease_out(clampf(ti / 1.0f, 0, 1));
        const u8 *col = (i == 2) ? AMB : TEAL;
        arc(B, cx, cy, R * rr[i], -MPIF * 0.5f, -MPIF * 0.5f + 2 * MPIF * g, 2.2f, col, 0.92f);
    }

    /* legend, not labels riding on the strokes: text on a circle is unreadable at phone size */
    float lg = smooth(1.6f, 2.3f, t);
    for (int i = 0; i < 3; ++i) {
        const u8 *col = (i == 2) ? AMB : TEAL;
        float y = 950 + i * 30;
        line(B, 90, y - 4, 118, y - 4, 3.0f, col, 0.9f * lg);
        mono(B, 130, y, 12, sl[i], INK, 0.9f * lg);
        mono(B, 210, y, 12, rl[i], DIM, 0.85f * lg);
    }

    float f = smooth(2.6f, 3.3f, t);
    mono_c(B, 360, 1070, 13.5f, "r = tanh( s * sqrt(c) * |v| / 2 ) / sqrt(c)", AMB, 0.95f * f);
    mono_c(B, 360, 1100, 11.5f, "hold |v| = 1 and c = 1: only the learned scale moves", DIM, 0.85f * f);
    mono_c(B, 360, 1140, 13, "same tangent vector, three scales, three radii", DIM, 0.9f * smooth(3.0f, 3.8f, t));
}

/* ---------------------------------------------------------------- scene 4: the hop between levels */
static void scene_hop(u8 *B, float t) {
    const float cx = 360, cy = 850, R = 300;
    const float px0 = 372, py0 = 118, px1 = 676, py1 = 392;  /* the tangent-plane panel */
    const float ox = (px0 + px1) * 0.5f, oy = py1 - 26;      /* origin of the plane, bottom centre */

    /* only the rim here: the inner rings of ball() would be mistaken for the two level radii */
    arc(B, cx, cy, R, 0, 2 * MPIF, 1.4f, INK, 0.5f);
    arc(B, cx, cy, R * 0.995f, 0, 2 * MPIF, 1.0f, LINE, 0.3f);

    float a_r = clampf((t - 0.3f) / 1.0f, 0, 1);
    float rot = clampf((t - 1.6f) / 1.8f, 0, 1);
    float back = clampf((t - 3.5f) / 1.3f, 0, 1);

    const float r1 = R * 0.4621f, r2 = R * 0.7616f;
    const float a1 = -1.05f, a2 = -0.35f;                    /* where the two points sit on their circles */
    float ax = cx + r1 * cosf(a1), ay = cy + r1 * sinf(a1);
    float bx = cx + r2 * cosf(a2), by = cy + r2 * sinf(a2);

    arc(B, cx, cy, r1, 0, 2 * MPIF, 1.0f, TEAL, 0.35f * a_r);
    dot(B, ax, ay, 5.5f, AMB, 0.95f * a_r);
    if (a_r > 0.5f) mono(B, ax + 12, ay + 4, 11, "level 1  r 0.462", DIM, 0.8f);

    /* the plane panel: a box with an origin, and one vector that rotates in it */
    float pl = smooth(0.6f, 1.4f, t);
    rect_stroke(B, px0, py0, px1, py1, 1.2f, LINE, 0.9f * pl);
    line(B, px0 + 16, oy, px1 - 16, oy, 1.0f, LINE, 0.8f * pl);
    line(B, ox, py0 + 16, ox, py1 - 16, 1.0f, LINE, 0.8f * pl);
    mono(B, px0 + 12, py0 + 18, 10.5f, "tangent plane at the origin", DIM, 0.75f * pl);

    float th = -MPIF * 0.5f * ease_out(rot);                 /* 0 -> 90 degrees above the axis */
    float vlen = 120.0f * ease_out(clampf((t - 1.1f) / 1.0f, 0, 1));
    float vx = ox + vlen * cosf(th), vy = oy + vlen * sinf(th);
    if (t > 1.1f) {
        arrow(B, ox, oy, vx, vy, 2.0f, INK, 0.9f * pl);
        if (rot > 0.05f) mono(B, px0 + 12, py1 - 46, 10.5f, "rotate", TEAL, 0.85f * rot);
    }

    /* lift: level 1 point up into the plane; drop: the rotated vector back into level 2 */
    if (t > 1.2f) {
        line(B, ax, ay, px0 + 10, py1 - 4, 1.0f, TEAL, 0.35f * pl);
        mono(B, (ax + px0) * 0.5f + 6, (ay + py1) * 0.5f, 10.5f, "log", TEAL, 0.8f * pl);
    }
    if (back > 0) {
        line(B, px1 - 8, py0 + 40, bx, by, 1.0f, AMB, 0.4f * back);
        dot(B, bx, by, 6.5f, AMB, 0.98f * back);
        mono(B, bx + 12, by + 4, 11, "level 2  r 0.762", AMB, 0.9f * back);
    }

    if (t > 0.6f) mono_c(B, 360, 1170, 11.5f, "lift, rotate, drop: the transition happens in the flat space", DIM,
                         0.9f * smooth(3.2f, 4.0f, t));
}

/* ---------------------------------------------------------------- scene 5: our own error */
static void scene_error(u8 *B, float t) {
    float a = smooth(0.2f, 1.0f, t);
    mono_track(B, 56, 300, 12, "THE FIX", 2.4f, AMB, a);
    anton_c(B, 360, 396, 46, "OFF BY EXACTLY TWO", INK, smooth(0.5f, 1.3f, t));

    mono_c(B, 360, 528, 22, "log(exp(v)) = v / 2", AMB, smooth(1.0f, 1.8f, t));
    mono_c(B, 360, 574, 12, "for every scale s: the pair was not inverse", DIM, smooth(1.4f, 2.2f, t));

    line(B, 150, 630, 570, 630, 1.0f, LINE, 0.9f * smooth(1.8f, 2.4f, t));
    mono(B, 90, 668, 11, "checked values", DIM, smooth(2.0f, 2.6f, t) * 0.6f);
    mono(B, 90, 700, 11, "s = 1, |v| = 0.9", DIM, smooth(2.0f, 2.6f, t) * 0.85f);
    mono(B, 90, 728, 11, "exp      ->  r = 0.4219", INK, smooth(2.1f, 2.7f, t) * 0.9f);
    mono(B, 90, 756, 11, "file log ->  0.4500", AMB, smooth(2.2f, 2.8f, t) * 0.95f);
    mono(B, 90, 784, 11, "fixed    ->  0.9000", INK, smooth(2.3f, 2.9f, t) * 0.9f);

    mono_c(B, 360, 872, 13, "the factor of two belongs in the log map", DIM, 0.95f * smooth(3.0f, 3.8f, t));
    mono_c(B, 360, 900, 11.5f, "written up as WuBu_MATH_CORRECTIONS, section 4", DIM,
           0.8f * smooth(3.2f, 4.0f, t));

    mono_c(B, 360, 990, 13, "the error is ours, and so is the correction", AMB, smooth(3.8f, 4.6f, t));

    mono(B, 56, 1180, 11, "github.com/waefrebeorn/wubuwizard", DIM, smooth(4.2f, 5.0f, t) * 0.85f);
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/nest.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "nestfilm: width %d too large\n", DW); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "nestfilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_ball(B, t - T1);
        else if (t < T3) scene_nest(B, t - T2);
        else if (t < T4) scene_hop(B, t - T3);
        else scene_error(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "nestfilm: write failed at %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rnestfilm %d/%d", fr, to);
    }
    fprintf(stderr, "\nnestfilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
