/* wu_refstat — measure a video's cut rate and grade from a y4m pipe, in C11.
 *
 * This replaces the python that did the same job: decoding thousands of frames through numpy on a box with one
 * usable core. It reads YUV4MPEG2 straight from stdin, so the whole pipeline is
 *
 *     ffmpeg -v error -i ref.mp4 -f yuv4mpegpipe - | ./wu_refstat
 *
 * and the numbers it prints are the ones REFERENCE_CORPUS.md quotes: cuts, mean shot, luma, saturation.
 *
 * CUT DETECTION. A hard cut is a discontinuity in the frame, not a big motion: measure mean absolute difference of
 * Y over a 4-pixel grid, and call it a cut when that difference clears a threshold. The threshold is adaptive —
 * max(fixed floor, mean + 3 sd of the differences seen so far) — because a film with a fast pan has a high baseline
 * that a fixed number would read as a cut every few frames, and a static dialogue scene has almost none.
 *
 * build: gcc -O2 -o wu_refstat tools/wu_refstat.c -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static int cmpfloat(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

int main(void)
{
    char line[512];
    int W = 0, H = 0;
    double fps = 25.0;
    int full_chroma = 0;   /* C444 vs C420: the film10 writer emits 4:4:4, ffmpeg defaults to 4:2:0 */
    if (!fgets(line, sizeof line, stdin)) return 2;              /* the YUV4MPEG2 header */
    for (char *p = line; *p; ++p) {
        if (p[0] == 'W' && W == 0) W = atoi(p + 1);
        if (p[0] == 'H' && H == 0) H = atoi(p + 1);
        if (p[0] == 'F' && fps <= 25.0 && p[1] >= '0' && p[1] <= '9') {
            int num = 0, den = 1;
            if (sscanf(p + 1, "%d:%d", &num, &den) == 2 && den > 0) fps = (double)num / (double)den;
        }
    }
    if (strstr(line, "C444") || strstr(line, "C422")) full_chroma = 1;
    if (W <= 0 || H <= 0) { fprintf(stderr, "wu_refstat: no W/H in header\n"); return 2; }

    long ysz = (long)W * (long)H;
    long csz = full_chroma ? ysz : ysz / 4;
    unsigned char *y = (unsigned char *)malloc((size_t)ysz);
    unsigned char *uv = (unsigned char *)malloc((size_t)csz * 2);
    unsigned char *prev = (unsigned char *)malloc((size_t)ysz);
    if (!y || !uv || !prev) { fprintf(stderr, "wu_refstat: out of memory\n"); return 2; }

    float *diffs = (float *)malloc(sizeof(float) * 400000);
    float *shots = (float *)malloc(sizeof(float) * 400000);
    if (!diffs || !shots) return 2;

    long frames = 0, cuts = 0, ndiff = 0, nshot = 0;
    double sum_luma = 0.0, sum_sat = 0.0;
    double last_cut_frame = 0.0;
    double dsum = 0.0, dsq = 0.0;
    int have_prev = 0;

    while (fgets(line, sizeof line, stdin)) {                    /* "FRAME\n" (possibly with tags) */
        if (strncmp(line, "FRAME", 5) != 0) break;
        if (fread(y, 1, (size_t)ysz, stdin) != (size_t)ysz) break;
        if (fread(uv, 1, (size_t)csz * 2, stdin) != (size_t)csz * 2) break;
        ++frames;

        /* luma and saturation over the whole frame: one pass, integer sums, no float per pixel */
        unsigned long long lsum = 0;
        for (long i = 0; i < ysz; i += 4) lsum += y[i];
        double luma = (double)lsum / (double)((ysz + 3) / 4);
        unsigned long long ssum = 0;
        for (long i = 0; i < csz * 2; i += 4) ssum += (unsigned long long)(uv[i] > 128 ? uv[i] - 128 : 128 - uv[i]);
        double sat = (double)ssum / (double)((csz * 2 + 3) / 4) / 128.0;
        sum_luma += luma;
        sum_sat += sat;

        if (have_prev) {
            unsigned long long acc = 0;
            long n = 0;
            for (long i = 0; i < ysz; i += 4) { int d = (int)y[i] - (int)prev[i]; acc += (unsigned long long)(d < 0 ? -d : d); ++n; }
            double d = (double)acc / (double)n;
            if (ndiff < 400000) diffs[ndiff++] = (float)d;
            dsum += d; dsq += d * d;
            double mean = dsum / (double)ndiff;
            double var = dsq / (double)ndiff - mean * mean;
            double sd = var > 0 ? sqrt(var) : 0.0;
            double thr = 12.0;
            if (ndiff > 8 && mean + 3.0 * sd > thr) thr = mean + 3.0 * sd;
            if (d > thr) {
                if (nshot < 400000) shots[nshot++] = (float)(((double)frames - last_cut_frame) / fps);
                last_cut_frame = (double)frames;
                ++cuts;
            }
        }
        memcpy(prev, y, (size_t)ysz);
        have_prev = 1;
    }
    if (nshot < 400000) shots[nshot++] = (float)(((double)frames - last_cut_frame) / fps);

    qsort(shots, (size_t)nshot, sizeof(float), cmpfloat);
    double ssum2 = 0.0;
    for (long i = 0; i < nshot; ++i) ssum2 += shots[i];
    double mean_shot = nshot ? ssum2 / (double)nshot : 0.0;

    printf("frames %ld  fps %.2f  duration %.3f s\n", frames, fps, frames / fps);
    printf("cuts %ld  mean_s %.2f  median_s %.2f  min_s %.2f  max_s %.2f\n", cuts, mean_shot,
           nshot ? shots[nshot / 2] : 0.0, nshot ? shots[0] : 0.0, nshot ? shots[nshot - 1] : 0.0);
    printf("luma %.1f  saturation %.3f\n", frames ? sum_luma / (double)frames : 0.0,
           frames ? sum_sat / (double)frames : 0.0);
    free(y); free(uv); free(prev); free(diffs); free(shots);
    return 0;
}
