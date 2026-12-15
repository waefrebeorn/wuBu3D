/* sgdffilm.c — WU BU MATH 05: IT LOST
 *
 * The subject is GradRetentionNet / EnhancedSGD, and the result is negative. Every number on screen is read out of
 * results/all_results.json in the repository (MNIST, final epoch):
 *
 *   EnhancedSGD  acc 0.9778  loss 0.067169  epoch_time 14.3845
 *   SGD          acc 0.9883  loss 0.048305  epoch_time 14.0721
 *   AdamW        acc 0.9850  loss 0.042189  epoch_time 13.8333
 *   RMSprop      acc 0.9873  loss 0.040377  epoch_time 13.9280
 *   Adam         acc 0.9897  loss 0.043656  epoch_time 13.7806
 *
 * EnhancedSGD is last on accuracy, last on loss, and slowest. The film says so, then explains the mechanism from the
 * code: QLearningController starts with epsilon = 0.5 (half of every step is a random action), the state is a
 * rounded 5-tuple whose last entry is a constant (layer_depth = 1 in EnhancedSGD.step), and the whole run is 2 epochs.
 *
 * The controller itself is prior art: Hansen, "Using Deep Q-Learning to Control Optimization Hyperparameters",
 * arXiv:1602.04062, 2016-02-12. Adaptive clipping is Brock et al., arXiv:2102.06171. Variance-scaled LR is Adam.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_frame.h"
#include "wu_y4m.h"
#include "wu_type.h"

#define T1 6.20f
#define T2 12.70f
#define T3 16.70f
#define T4 25.00f
#define FILM_SECONDS 35.5f

static const char *NAMES[5] = {"EnhancedSGD", "SGD", "AdamW", "RMSprop", "Adam"};
static const float ACC[5] = {97.78f, 98.83f, 98.50f, 98.73f, 98.97f};
static const float LOSS[5] = {0.067169f, 0.048305f, 0.042189f, 0.040377f, 0.043656f};
static const float SECS[5] = {14.3845f, 14.0721f, 13.8333f, 13.9280f, 13.7806f};

static void scene_title(u8 *B, float t) {
    float hdr = smooth(0.1f, 0.7f, t);
    mono_track(B, 56, 60, 11, "WUBU MATH", 2.6f, DIM, hdr);
    mono(B, 56 + mono_width(11, "WUBU MATH") + 9 * 2.6f + 14, 60, 11, "/ 05", AMB, hdr * 0.9f);
    mono(B, 664 - mono_width(11, "2026-12-14"), 60, 11, "2026-12-14", DIM, hdr);
    line(B, 56, 84, 664, 84, 1.0f, LINE, 0.9f * hdr);

    float a_rule = smooth(0.45f, 1.55f, t);
    line(B, 360 - 140 * a_rule, 460, 360 + 140 * a_rule, 460, 1.4f, AMB, 0.9f);

    anton_c(B, 360, 500, 60, "WE BUILT IT", INK, smooth(0.8f, 1.6f, t));
    anton_c(B, 360, 572, 60, "AND IT LOST", AMB, smooth(1.1f, 1.9f, t));
    mono_c(B, 360, 672, 13, "EnhancedSGD against four baselines, MNIST, two epochs", DIM, smooth(1.9f, 2.6f, t));
    mono_c(B, 360, 698, 11.5f, "the numbers are from the repository's own results file", DIM, smooth(2.2f, 2.9f, t));
    mono_c(B, 360, 1180, 11, "results/all_results.json", DIM, smooth(2.6f, 3.3f, t) * 0.85f);
}

/* ---------------------------------------------------------------- scene 2: accuracy bars */
static void scene_bars(u8 *B, float t) {
    const float x0 = 210, maxw = 372, lo = 97.0f, hi = 99.3f;
    mono_track(B, 56, 250, 11, "ACCURACY, FINAL EPOCH", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    mono(B, 56, 278, 10.5f, "longer is better; the scale starts at 97", DIM, 0.6f * smooth(0.4f, 1.0f, t));

    for (int i = 0; i < 5; ++i) {
        float y = 400.0f + i * 88.0f;
        float g = ease_out(clampf((t - 0.3f - i * 0.22f) / 0.9f, 0, 1));
        float w = (ACC[i] - lo) / (hi - lo) * maxw;
        const u8 *col = (i == 0) ? AMB : INK;
        mono(B, 56, y + 6, 12, NAMES[i], col, 0.92f * g);
        line(B, x0, y - 4, x0, y + 36, 1.0f, LINE, 0.5f * g);
        if (w * g > 1.0f) line(B, x0, y + 16, x0 + w * g, y + 16, 22.0f, col, (i == 0 ? 0.95f : 0.55f) * g);
        char val[16];
        snprintf(val, sizeof val, "%.2f", (double)ACC[i]);
        mono(B, 660 - mono_width(12, val), y + 6, 12, val, col, 0.9f * g);
    }

    if (t > 2.2f) mono_c(B, 360, 960, 13, "the amber bar is ours, and it is the shortest", AMB, 0.9f * smooth(2.2f, 2.9f, t));
    if (t > 2.8f) mono_c(B, 360, 992, 11.5f, "1.19 points behind Adam, on the same data and the same budget", DIM,
                         0.85f * smooth(2.8f, 3.6f, t));
}

/* ---------------------------------------------------------------- scene 3: it was also slowest */
static void scene_table(u8 *B, float t) {
    mono_track(B, 56, 300, 11, "AND NOT JUST ONCE", 2.2f, DIM, smooth(0.1f, 0.7f, t));
    mono(B, 56, 344, 11, "optimizer        loss       seconds", DIM, 0.7f * smooth(0.4f, 1.0f, t));
    line(B, 56, 366, 664, 366, 1.0f, LINE, 0.7f * smooth(0.5f, 1.1f, t));

    for (int i = 0; i < 5; ++i) {
        float a = smooth(0.7f + i * 0.28f, 1.3f + i * 0.28f, t);
        char row[64];
        snprintf(row, sizeof row, "%-14s  %.6f   %.2f", NAMES[i], (double)LOSS[i], (double)SECS[i]);
        mono(B, 56, 396 + i * 30, 11.5f, row, (i == 0) ? AMB : INK, 0.9f * a);
    }

    if (t > 2.4f) mono_c(B, 360, 610, 14, "last on accuracy, last on loss, slowest on time", AMB, 0.92f * smooth(2.4f, 3.2f, t));
    if (t > 3.2f) mono_c(B, 360, 654, 11.5f, "no axis where it wins, not even the one it was built for", DIM,
                         0.85f * smooth(3.2f, 3.9f, t));
}

/* ---------------------------------------------------------------- scene 4: why */
static void scene_why(u8 *B, float t) {
    mono_track(B, 56, 260, 11, "WHY, IN THE CODE", 2.2f, DIM, smooth(0.1f, 0.7f, t));

    mono(B, 56, 310, 12, "QLearningController(epsilon = 0.5, epsilon_decay = 0.998)", INK, 0.9f * smooth(0.5f, 1.2f, t));

    anton_c(B, 360, 400, 54, "HALF THE STEPS", INK, smooth(1.0f, 1.8f, t));
    anton_c(B, 360, 470, 54, "ARE COIN FLIPS", AMB, smooth(1.3f, 2.1f, t));

    mono(B, 56, 570, 11.5f, "random.uniform(0, 1) < 0.5  ->  random_action()", DIM, 0.85f * smooth(2.2f, 2.9f, t));
    mono(B, 56, 600, 11.5f, "state = (loss, grad_var, entropy, epoch, layer_depth)", DIM, 0.85f * smooth(2.5f, 3.2f, t));
    mono(B, 56, 630, 11.5f, "layer_depth = 1   # constant, so one of the five inputs is dead", DIM, 0.8f * smooth(2.8f, 3.5f, t));
    mono(B, 56, 660, 11.5f, "and the run is two epochs: too short for any table to fill", DIM, 0.8f * smooth(3.1f, 3.8f, t));

    if (t > 4.0f) mono_c(B, 360, 760, 13.5f, "a controller that explores half the time is a random walk with extra steps", AMB,
                         0.92f * smooth(4.0f, 4.9f, t));
    if (t > 4.8f) mono_c(B, 360, 800, 11.5f, "the fix is not a bigger table. it is epsilon at zero and a longer budget", DIM,
                         0.85f * smooth(4.8f, 5.6f, t));
}

/* ---------------------------------------------------------------- scene 5: what was already published */
static void scene_credit(u8 *B, float t) {
    mono_track(B, 56, 280, 11, "AND NONE OF IT WAS NEW", 2.2f, DIM, smooth(0.2f, 0.8f, t));

    const char *a[3] = {"a Q-network steering optimizer hyperparameters   Hansen      2016",
                        "adaptive gradient clipping                        Brock et al  2021",
                        "variance scaled learning rate                     Adam, RMSprop"};
    for (int i = 0; i < 3; ++i)
        mono(B, 56, 340 + i * 42, 11, a[i], DIM, 0.9f * smooth(0.8f + i * 0.3f, 1.6f + i * 0.3f, t));

    line(B, 56, 490, 664, 490, 1.0f, LINE, 0.9f * smooth(1.9f, 2.5f, t));

    mono_track(B, 56, 540, 11, "WHAT WE DID", 2.2f, AMB, smooth(2.2f, 2.8f, t));
    mono(B, 56, 588, 12, "composed them, ran them against the baselines,", INK, 0.9f * smooth(2.4f, 3.1f, t));
    mono(B, 56, 616, 12, "and published the number that lost", INK, 0.9f * smooth(2.6f, 3.3f, t));

    mono_c(B, 360, 720, 13, "a lab that only shows wins is showing you its filter", AMB, 0.92f * smooth(3.8f, 4.6f, t));
    mono_c(B, 360, 752, 11.5f, "this one shows the loss, the code, and the reason", DIM, 0.85f * smooth(4.2f, 5.0f, t));

    mono(B, 56, 1180, 11, "github.com/waefrebeorn/GradRetentionNet", DIM, 0.85f * smooth(4.8f, 5.6f, t));
}

int main(int argc, char **argv) {
    const char *out = "/tmp/wu/sgdf.y4m";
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
    if (DW > MAXW) { fprintf(stderr, "sgdffilm: width too large\n"); return 1; }

    Frame f;
    if (!frame_alloc(&f, W, H, 0)) return 1;
    u8 *B = (u8 *)malloc((size_t)DW * DH * 3);
    if (!B) return 1;

    int nframes = (int)(seconds * fps);
    if (to < 0 || to >= nframes) to = nframes - 1;
    Y4mWriter wr;
    if (!y4m_open(&wr, out, W, H, fps, 1)) { fprintf(stderr, "sgdffilm: cannot open %s\n", out); return 1; }

    for (int fr = from; fr <= to; ++fr) {
        float t = (float)fr / fps;
        wu_type_clear(B);
        if (t < T1) scene_title(B, t);
        else if (t < T2) scene_bars(B, t - T1);
        else if (t < T3) scene_table(B, t - T2);
        else if (t < T4) scene_why(B, t - T3);
        else scene_credit(B, t - T4);

        wu_type_resolve(B, &f);
        if (!y4m_frame(&wr, &f)) { fprintf(stderr, "sgdffilm: write failed at frame %d\n", fr); return 1; }
        if ((fr & 59) == 0) fprintf(stderr, "\rsgdffilm %d/%d", fr, to);
    }
    fprintf(stderr, "\nsgdffilm: %s, %d frames, %dx%d\n", out, to - from + 1, W, H);
    fclose(wr.f);
    free(B);
    frame_release(&f);
    return 0;
}
