/* cutscan -- count cuts in a raw gray frame stream, in C, without ffmpeg's scene filter.
 *
 * WHY THIS EXISTS: `ffmpeg -vf select=gt(scene,0.30),showinfo` reported ZERO cuts on a hundred-second video that a montage
 * showed to be cutting several times a second, and the reason was that showinfo logs at INFO level while the command was
 * running at `-v error`. A measurement whose instrument is silenced reports a confident zero. This tool takes the frames
 * on stdin as raw video and does its own arithmetic, so there is no log level between the picture and the number.
 *
 * usage: cutscan <w> <h> <fps> [thr]   (gray8 frames on stdin)
 * prints one line per detected cut:  cut <time> <mean_abs_diff>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: cutscan <w> <h> <fps> [thr]\n"); return 2; }
    const int w = atoi(argv[1]), h = atoi(argv[2]);
    const double fps = atof(argv[3]);
    const double thr = (argc > 4) ? atof(argv[4]) : 8.0;
    /* Rows to measure, as a fraction of the height. Captions live in the bottom band, and a word-by-word lyric caption
       swaps a plate every few frames: measured over the whole frame that reads as a cut, which is why the first pass put
       120 edits in 100 s with clusters ten deep inside a fifth of a second. A cut changes the TOP of the frame too. */
    const double topf = (argc > 5) ? atof(argv[5]) : 1.0;
    const int rows = (int)((double)h * (topf <= 0.0 ? 1.0 : (topf > 1.0 ? 1.0 : topf)));
    const size_t m = (size_t)w * (size_t)rows;
    const size_t n = (size_t)w * (size_t)h;
    if (w <= 0 || h <= 0 || fps <= 0.0) { fprintf(stderr, "cutscan: bad geometry\n"); return 2; }

    unsigned char *a = malloc(n), *b = malloc(n);
    if (!a || !b) { fprintf(stderr, "cutscan: out of memory\n"); return 1; }

    long idx = 0;
    size_t got = fread(a, 1, n, stdin);
    if (got != n) { fprintf(stderr, "cutscan: short first frame\n"); return 1; }
    int cuts = 0;
    double sum = 0.0, last = 0.0;
    /* A CUT IS A SPIKE, NOT A BIG DIFFERENCE. A hundred seconds of a camera moving over a lit street returns a mean
       absolute difference of 7 levels on its own, so a flat threshold called 493 cuts in 2988 frames -- two thirds of
       them mid-motion. The test is now relative: the frame must also be several times the median of the last 15 diffs,
       which is what separates an edit from movement. */
    double ring[15];
    int rn = 0, ri = 0;
    while (fread(b, 1, n, stdin) == n) {
        ++idx;
        long long acc = 0;
        for (size_t i = 0; i < m; ++i) acc += (b[i] > a[i]) ? (b[i] - a[i]) : (a[i] - b[i]);
        const double d = (double)acc / (double)m;
        sum += d;
        double med = 0.0;
        if (rn > 4) {
            double tmp[15];
            memcpy(tmp, ring, sizeof tmp);
            for (int i = 0; i < rn; ++i)
                for (int j = i + 1; j < rn; ++j)
                    if (tmp[j] < tmp[i]) { double t = tmp[i]; tmp[i] = tmp[j]; tmp[j] = t; }
            med = tmp[rn / 2];
        }
        if (d > thr && d > 2.5 * med) { printf("cut %.3f %.2f\n", (double)idx / fps, d); ++cuts; last = d; }
        if (rn < 15) ring[rn++] = d; else { ring[ri] = d; ri = (ri + 1) % 15; }
        memcpy(a, b, n);
    }
    fprintf(stderr, "cutscan %ld frames, thr %.1f, %d cuts, mean diff %.2f, last cut %.2f\n",
            idx + 1, thr, cuts, sum / (double)(idx ? idx : 1), last);
    return 0;
}
