/* shotqa -- per-shot exposure and saturation, split at detected cuts.
 *
 * WHY THIS EXISTS: every measurement in this project has been of the WHOLE film (filmstat) or of ONE frame chosen by
 * hand. Neither answers the question a director asks -- "is this shot hot compared with the rest of the film?" -- and
 * answering it by rendering fifteen windows one process at a time costs fifteen startups and fifteen full renders.
 * This reads the stream once, finds the cuts with the same relative-plus-lookahead test cutscan uses (a cut is a spike
 * that ENDS: the frame after it does not differ much from the frame it cut to), and reports mean luma, p95, mean
 * saturation and the clip fraction for every shot.
 *
 * usage: shotqa <w> <h> <fps> [thr] [min_gap] < raw rgb24 frames
 * prints: shot <n> <t0>-<t1> <sec>  luma <mean> p95 <v>  sat <mean>  clipped <pct>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double luma_sum, sat_sum; long n; int hist[256]; double clip; } Acc;

static double luma_of(const unsigned char *p)
{
    return (double)((77 * p[0] + 150 * p[1] + 29 * p[2]) >> 8);
}

static double sat_of(const unsigned char *p)
{
    const int r = p[0], g = p[1], b = p[2];
    const int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    const int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return mx > 0 ? (double)(mx - mn) / (double)mx : 0.0;
}

static double p95_of(const Acc *a)
{
    long total = 0;
    for (int i = 0; i < 256; ++i) total += a->hist[i];
    if (total <= 0) return 0.0;
    const long want = (long)(0.95 * (double)total);
    long run = 0;
    for (int i = 0; i < 256; ++i) {
        run += a->hist[i];
        if (run >= want) return (double)i;
    }
    return 255.0;
}

static void accumulate(Acc *a, const unsigned char *f, int w, int h)
{
    for (int i = 0; i < w * h; ++i) {
        const unsigned char *p = f + (size_t)i * 3;
        const double L = luma_of(p);
        a->luma_sum += L;
        a->sat_sum += sat_of(p);
        a->n += 1.0;
        a->hist[(int)L & 255] += 1;
        if (L > 250.0) a->clip += 1.0;
    }
}

static double mean_diff(const unsigned char *x, const unsigned char *y, int w, int h)
{
    long long acc = 0;
    for (int i = 0; i < w * h; ++i) {
        const double lx = luma_of(x + (size_t)i * 3), ly = luma_of(y + (size_t)i * 3);
        acc += (long long)(ly > lx ? ly - lx : lx - ly);
    }
    return (double)acc / (double)(w * h);
}

static void emit(const Acc *a, int idx, long f0, long f1, double fps)
{
    if (!a->n) return;
    printf("shot %2d  %6.2f-%6.2f s  %5.2f s   luma %6.2f  p95 %3.0f   sat %5.3f   clipped %5.2f%%\n",
           idx, (double)f0 / fps, (double)f1 / fps, (double)(f1 - f0) / fps,
           a->luma_sum / (double)a->n, p95_of(a), a->sat_sum / (double)a->n,
           100.0 * a->clip / (double)a->n);
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: shotqa <w> <h> <fps> [thr] [min_gap]  (rgb24 on stdin)\n"); return 2; }
    const int w = atoi(argv[1]), h = atoi(argv[2]);
    const double fps = atof(argv[3]);
    const double thr = (argc > 4) ? atof(argv[4]) : 8.0;
    const int gap = (argc > 5) ? atoi(argv[5]) : 15;
    const size_t n = (size_t)w * (size_t)h * 3;
    if (w <= 0 || h <= 0 || fps <= 0.0) { fprintf(stderr, "shotqa: bad geometry\n"); return 2; }

    unsigned char *a = malloc(n), *b = malloc(n), *c = malloc(n);
    if (!a || !b || !c) { fprintf(stderr, "shotqa: out of memory\n"); return 1; }
    if (fread(a, 1, n, stdin) != n || fread(b, 1, n, stdin) != n) {
        fprintf(stderr, "shotqa: need at least two frames\n");
        return 1;
    }

    long frames = 2;              /* a = frame 0, b = frame 1 */
    long shot_start = 0;
    int shot = 0, cuts = 0;
    long last_cut = -1000000;
    double ring[15];
    int rn = 0, ri = 0;
    Acc acc;
    memset(&acc, 0, sizeof acc);
    accumulate(&acc, a, w, h);

    while (fread(c, 1, n, stdin) == n) {
        ++frames;
        const double d_now = mean_diff(a, b, w, h);
        const double d_after = mean_diff(b, c, w, h);
        double med = 0.0;
        if (rn > 4) {
            double tmp[15];
            memcpy(tmp, ring, sizeof tmp);
            for (int i = 0; i < rn; ++i)
                for (int j = i + 1; j < rn; ++j)
                    if (tmp[j] < tmp[i]) { double t = tmp[i]; tmp[i] = tmp[j]; tmp[j] = t; }
            med = tmp[rn / 2];
        }
        const long cut_idx = frames - 2;                 /* b's frame number */
        const double quiet = d_after > 0.5 ? d_after : 0.5;
        if (d_now > thr && d_now > 2.5 * med && d_now > 2.5 * quiet && cut_idx - last_cut >= gap) {
            emit(&acc, shot, shot_start, cut_idx, fps);
            ++shot; ++cuts; last_cut = cut_idx; shot_start = cut_idx;
            memset(&acc, 0, sizeof acc);
        }
        accumulate(&acc, b, w, h);                       /* b belongs to the shot that is running */
        if (rn < 15) ring[rn++] = d_now; else { ring[ri] = d_now; ri = (ri + 1) % 15; }
        unsigned char *t = a; a = b; b = c; c = t;
    }
    accumulate(&acc, b, w, h);                           /* the last frame never got accumulated above */
    emit(&acc, shot, shot_start, frames, fps);
    fprintf(stderr, "shotqa: %ld frames, %d cuts, %d shots\n", frames, cuts, shot + 1);
    free(a); free(b); free(c);
    return 0;
}
