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

/* MEAN DIFFERENCE IS A BAD CUT STATISTIC UNDER RAIN. Rain repaints a few per cent of the frame every frame with bright
   streaks, which lifts the running median and the "quiet" floor the detector compares against; measured on the rain-cut
   THE GREEN, the same film that reported 17 cuts before the rain pass reported **14** after it -- three real cuts
   disappeared. A cut is not a large mean delta, it is a large *area* changing at once: rain moves ~2 % of the pixels
   hard, a cut moves a third of them. Both statistics come out of the same pass, and a cut now needs both. */
static double frame_cmp(const unsigned char *x, const unsigned char *y, int w, int h, double *moved, double *moved_small)
{
    long long acc = 0;
    long mv = 0, mv2 = 0;
    for (int i = 0; i < w * h; ++i) {
        const double lx = luma_of(x + (size_t)i * 3), ly = luma_of(y + (size_t)i * 3);
        const double d = ly > lx ? ly - lx : lx - ly;
        acc += (long long)d;
        if (d > 40.0) ++mv;
        if (d > 22.0) ++mv2;
    }
    if (moved) *moved = (double)mv / (double)(w * h);
    if (moved_small) *moved_small = (double)mv2 / (double)(w * h);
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
        double m_now = 0.0, m_soft = 0.0;
        const double d_now = frame_cmp(a, b, w, h, &m_now, &m_soft);
        const double d_after = frame_cmp(b, c, w, h, NULL, NULL);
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
        if (getenv("WU_CUTDBG"))
            fprintf(stderr, "f %ld d_now %.2f m_now %.3f m_soft %.3f d_after %.2f med %.2f\n", cut_idx, d_now, m_now, m_soft, d_after, med);
        const double quiet = d_after > 0.5 ? d_after : 0.5;
        /* THE CUT THAT ONLY MOVES THE ACTOR. THE GREEN 18.40 s is a cut between two setups with the same background
           where the character is on the other side of frame: the background is identical, so the mean delta stays low and
           the 40-level area test stays under 6 %. At 22 levels the actor's moved silhouette is counted, and a cut ends
           (m_after drops) where a pan does not. Measured on that boundary before the change: not detected, and the film
           reported 17 shots for 18. */
        const int area_cut = (m_now > 0.10 || m_soft > 0.16);
        /* THE 2.5x RULE IS UNREACHABLE UNDER RAIN. In the rain half the running median is ~8.9 because every frame
           differs from the last by the falling streaks, so 2.5x it is 22 -- and the 18.40 s cut measures 19.7. The test
           that still holds is the one the header always described: a cut is a SPIKE THAT ENDS. 19.7 against a 9.0
           baseline, followed by 9.0 on the other side, with a sixth of the frame changing area, is a cut; a pan keeps
           its delta on both sides and fails the ending test. */
        /* THE RELAXED PATH IS FOR SYNTHETIC RAIN ONLY, AND IT IS OPT-IN. It found all 18 cuts in THE GREEN (the 18.40 s
           cut measures 19.7 against a 8.9 rain baseline and ends at 9.0), and run against real footage it invented 14
           cuts in 60 s of live-action reference -- a camera move behind real rain satisfies "spike that ends" often
           enough to be useless as a gate. So: strict by default, WU_CUT_RAIN=1 for the films this engine renders. */
        static int g_rain_gate = -1;
        if (g_rain_gate < 0) g_rain_gate = getenv("WU_CUT_RAIN") ? 1 : 0;
        const int strict_cut = (d_now > thr && d_now > 2.5 * med && d_now > 2.5 * quiet);
        const int rain_cut = (g_rain_gate && d_now > 1.5 * med && d_after < 0.6 * d_now && d_now > 6.0 && area_cut);
        /* the area test belongs to the relaxed path only: applied to the strict one it turned a 60 s live-action
           reference from 26 shots into 36, because fast motion behind real rain moves area without being a cut. */
        if ((strict_cut || rain_cut) && cut_idx - last_cut >= gap) {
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
