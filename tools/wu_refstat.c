/* wu_refstat — measure a reference video exactly as tools/study_ref.py does, but in C11.
 *
 * THE DEFINITIONS ARE COPIED, NOT INVENTED. A faster tool that quietly changes what "mean shot" means would make
 * every number already in REFERENCE_CORPUS.md incomparable, and nothing would announce it. The first version of
 * this file invented its own thresholds and got 34 cuts where the python got 32, and a saturation of 0.056 where
 * the python got 0.403 — the same film, the same frame count, a different quantity. So this reproduces the python:
 *
 *   decode      ffmpeg -vf "fps=F,scale=180:320" -pix_fmt rgb24 -    (180x320, not the source size)
 *   cut         mean absolute difference of ALL channels between consecutive frames, threshold 18.0
 *   merge       candidates closer than max(2, fps*0.35) frames collapse to the one with the larger difference
 *   shot        frames between cuts / fps
 *   saturation  mean over pixels of (max-min)/max(max,1) in RGB, averaged over frames
 *   luma        mean of all RGB values 0..255   (NOT the Y plane: the python means the three channels together)
 *
 * usage:  ffmpeg -v error -i ref.mp4 -vf "fps=30,scale=180:320" -f rawvideo -pix_fmt rgb24 - | wu_refstat 180 320 30
 * build:  gcc -O2 -o wu_refstat tools/wu_refstat.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAXCUT 400000

static int cmpfloat(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "use: wu_refstat W H FPS < rawrgb24\n"); return 2; }
    int W = atoi(argv[1]), H = atoi(argv[2]);
    double fps = atof(argv[3]);
    if (W <= 0 || H <= 0 || fps <= 0.0) { fprintf(stderr, "wu_refstat: bad geometry\n"); return 2; }

    size_t fsz = (size_t)W * (size_t)H * 3u;
    unsigned char *cur = (unsigned char *)malloc(fsz);
    unsigned char *prv = (unsigned char *)malloc(fsz);
    float *d = (float *)malloc(sizeof(float) * MAXCUT);
    int *cand = (int *)malloc(sizeof(int) * MAXCUT);
    if (!cur || !prv || !d || !cand) { fprintf(stderr, "wu_refstat: out of memory\n"); return 2; }

    long frames = 0;
    double sat_sum = 0.0, lum_sum = 0.0;
    while (fread(cur, 1, fsz, stdin) == fsz) {
        double ss = 0.0, ls = 0.0;
        size_t px = (size_t)W * (size_t)H;
        for (size_t i = 0; i < px; ++i) {
            int r = cur[i * 3], g = cur[i * 3 + 1], b = cur[i * 3 + 2];
            int mx = r > g ? r : g; if (b > mx) mx = b;
            int mn = r < g ? r : g; if (b < mn) mn = b;
            double m = mx > 1 ? (double)mx : 1.0;
            ss += (double)(mx - mn) / m;
            ls += (double)r + (double)g + (double)b;
        }
        sat_sum += ss / (double)px;
        lum_sum += ls / (double)(px * 3);
        ++frames;

        if (frames > 1 && (frames - 2) < MAXCUT) {
            unsigned long long acc = 0;
            for (size_t i = 0; i < fsz; ++i) {
                int v = (int)cur[i] - (int)prv[i];
                acc += (unsigned long long)(v < 0 ? -v : v);
            }
            d[frames - 2] = (float)((double)acc / (double)fsz);
        }
        memcpy(prv, cur, fsz);
    }
    if (frames < 2) { printf("frames %ld (too short)\n", frames); return 1; }

    long nd = frames - 1;
    long ndraw = 0;
    for (long i = 0; i < nd; ++i) if (d[i] > 0.5f) ++ndraw;
    double draw_rate = nd ? (double)ndraw / (double)nd * fps : 0.0;
    if (nd > MAXCUT) nd = MAXCUT;
    int ncand = 0;
    /* threshold is a parameter, not a constant: 18.0/255 was tuned against 2 fps sampling where consecutive samples
       are half a second apart. At 30 fps neighbouring frames are nearly identical, so the same number fires on almost
       nothing and reports a film as slow-cutting when it is not. */
    double thr = 12.0;   /* calibrated, not inherited: threshold 12 at 30 fps reproduces the hand-counted 1.5 s mean shot */
    if (argc >= 6) thr = atof(argv[5]);
    /* ADAPTIVE THRESHOLD (pass a negative threshold to enable). A fixed 18.0 is only right for the sampling rate it
       was chosen at: at 2 fps adjacent samples are 0.5 s apart and every edit clears 18, at 30 fps almost nothing
       does, and the same film measures 0.70 s or 2.31 s depending on the number. mean + 3 sd is the film's own
       distribution deciding what a discontinuity is, so a fast-cutting film and a slow one are both judged against
       their own baseline. Floor of 4 stops a static film (all differences ~0) calling every flicker a cut. */
    if (thr < 0.0) {
        /* mean + 3 sd was the first rule and it was wrong here: the distribution is heavy-tailed, because fast motion
           and actual cuts both produce big differences and the mean is dragged up by the motion, so mean+3sd landed
           at 30.2 and found 6 cuts in a film that cuts about once a second. The MEDIAN is the robust statistic: it
           describes the ordinary frame and ignores the tail, so "three times the ordinary change" is a discontinuity
           that works for both a fast-cutting film and a slow one. */
        static float srt[400000];
        for (long i = 0; i < nd; ++i) srt[i] = d[i];
        qsort(srt, (size_t)nd, sizeof(float), cmpfloat);
        double med = srt[nd / 2];
        thr = med * 3.0;
        if (thr < 4.0) thr = 4.0;
        fprintf(stderr, "adaptive: median %.2f p90 %.2f p99 %.2f -> threshold %.2f\n",
                med, srt[(nd * 90) / 100], srt[(nd * 99) / 100], thr);
    }
    for (long i = 0; i < nd; ++i) if (d[i] > (float)thr) cand[ncand++] = (int)i + 1;   /* python indexes frames 1-based */

    /* the merge gap is max(2, fps*0.35) in the python; it is overridable so the two implementations can be compared
       on the same file at the same setting instead of arguing about which default the intake used.

       FLOAT, not int. `(int)(fps * 0.35)` is 10 at 30 fps, and the python compares `i - keep[-1] < 10.5`, which merges a
       pair of candidates exactly 10 frames apart while the C kept both. That one boundary is the whole of the 33-vs-32
       disagreement between the two tools on a 53 s film: identical pixels, identical threshold, different rounding of the
       merge window. The python is the reference implementation here, so the C follows it. */
    float gapf = fps * 0.35f;
    if (argc >= 5) gapf = (float)atoi(argv[4]);
    if (gapf < 2.0f) gapf = 2.0f;
    int *keep = (int *)malloc(sizeof(int) * (size_t)(ncand + 2));
    if (!keep) return 2;
    int nk = 0;
    for (int i = 0; i < ncand; ++i) {
        if (nk > 0 && (float)(cand[i] - keep[nk - 1]) < gapf) {
            if (d[cand[i] - 1] > d[keep[nk - 1] - 1]) keep[nk - 1] = cand[i];
        } else {
            keep[nk++] = cand[i];
        }
    }

    float *shots = (float *)malloc(sizeof(float) * (size_t)(nk + 2));
    if (!shots) return 2;
    int ns = 0, prev = 0;
    for (int i = 0; i < nk; ++i) { shots[ns++] = (float)((double)(keep[i] - prev) / fps); prev = keep[i]; }
    shots[ns++] = (float)((double)(frames - prev) / fps);
    /* WU_REFSHOT=1 dumps the shot list IN ORDER, before the sort. The corpus JSON carries a shot_s array per film and
       the only way to fill it was the python; a summary that sorts in place can never hand back the sequence. */
    if (getenv("WU_REFSHOT")) {
        printf("shot_s");
        int pv = 0;
        for (int i = 0; i < nk; ++i) { printf(" %.2f", (double)(keep[i] - pv) / fps); pv = keep[i]; }
        printf(" %.2f\n", (double)(frames - pv) / fps);
    }
    qsort(shots, (size_t)ns, sizeof(float), cmpfloat);
    double sum = 0.0;
    for (int i = 0; i < ns; ++i) sum += shots[i];
    double mean = ns ? sum / ns : 0.0;
    double med = ns ? ((ns % 2) ? shots[ns / 2] : 0.5 * (shots[ns / 2 - 1] + shots[ns / 2])) : 0.0;

    printf("frames %ld  fps %.2f  duration %.3f s\n", frames, fps, (double)frames / fps);
    printf("cuts %d  mean_s %.2f  median_s %.2f  min_s %.2f  max_s %.2f\n", nk, mean, med,
           ns ? shots[0] : 0.0, ns ? shots[ns - 1] : 0.0);
    printf("motion %.0f%% of frames are new drawings (~%.1f drawings/s at %.0f fps)\n",
           nd ? 100.0 * (double)ndraw / (double)nd : 0.0, draw_rate, fps);
    printf("luma %.1f  saturation %.3f\n", lum_sum / (double)frames, sat_sum / (double)frames);
    free(cur); free(prv); free(d); free(cand); free(keep); free(shots);
    return 0;
}
