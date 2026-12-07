/* cutscan -- count cuts in a raw frame stream, in C, without ffmpeg's scene filter.
 *
 * WHY THIS EXISTS: `ffmpeg -vf select=gt(scene,0.30),showinfo` reported ZERO cuts on a hundred-second video that a montage
 * showed to be cutting several times a second, and the reason was that showinfo logs at INFO level while the command was
 * running at `-v error`. A measurement whose instrument is silenced reports a confident zero. This tool takes the frames
 * on stdin as raw video and does its own arithmetic, so there is no log level between the picture and the number.
 *
 * WHY IT NOW TAKES A PIXEL FORMAT: it used to assume gray8 and nothing else. Piped rgb24 it read a third of a frame as a
 * frame, and on an 83.533-second film it printed `cut 201.500` -- a time that does not exist in the file -- while the
 * per-frame differences still looked plausible. A measurement tool that cannot tell 24-bit colour from 8-bit grey does
 * not fail, it lies, so the format is an argument and an unknown one is rejected.
 *
 * WHY IT NEEDS A MINIMUM GAP: the raw spike test returned 66 cuts on reference 12, which has about 38, because one flash
 * or handheld jolt fires on three to eight consecutive frames -- 13.367/13.433/.../13.667 is one edit, not eight. Real
 * edits are at least a few tenths of a second apart, so a candidate inside min_gap frames of an accepted cut is dropped.
 *
 * WHY IT NEEDS LOOKAHEAD: a big difference between two frames is either an edit or fast motion, and the relative test
 * (d > 2.5 x the median of the last 15) does not separate them -- on reference 11, a runner with a handheld camera, it
 * called 14 cuts where ffmpeg's scene score at 0.20 calls 7. An edit is a ONE-FRAME event: the frame after it does not
 * differ much from the frame it cut to. Motion keeps moving. So a cut must also survive the next frame
 * (d(prev,cur) > 2.5 x d(cur,next)). The cost is one frame of latency and one extra buffer.
 *
 * usage: cutscan <w> <h> <fps> [thr] [top_frac] [gray|rgb24] [min_gap_frames=15]
 * prints one line per detected cut:  cut <time> <mean_abs_diff>
 */
#include <stdio.h>

/* Cut-detector constants (values unchanged): the median ring window (buffers and
   wrap) and the "much bigger than recent/median" ratio. The min-gap default is a
   different 15 (frames) and deliberately not merged. */
#define CS_RING  15
#define CS_RATIO 2.5
#include <stdlib.h>
#include <string.h>

static double luma_of(const unsigned char *px, int rgb)
{
    if (!rgb) return (double)px[0];
    /* integer luma, the same weights the writer uses, so a cut measured here matches a cut measured in the y4m */
    return (double)((77 * px[0] + 150 * px[1] + 29 * px[2]) >> 8);
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: cutscan <w> <h> <fps> [thr] [top_frac] [gray|rgb24] [min_gap_frames]\n"); return 2; }
    const int w = atoi(argv[1]), h = atoi(argv[2]);
    const double fps = atof(argv[3]);
    const double thr = (argc > 4) ? atof(argv[4]) : 8.0;
    /* Rows to measure, as a fraction of the height. Captions live in the bottom band, and a word-by-word lyric caption
       swaps a plate every few frames: measured over the whole frame that reads as a cut, which is why the first pass put
       120 edits in 100 s with clusters ten deep inside a fifth of a second. A cut changes the TOP of the frame too. */
    const double topf = (argc > 5) ? atof(argv[5]) : 1.0;
    const char *fmt = (argc > 6) ? argv[6] : "gray";
    int rgb = 0;
    if (!strcmp(fmt, "rgb24")) rgb = 1;
    else if (strcmp(fmt, "gray")) { fprintf(stderr, "cutscan: unknown format '%s' (gray|rgb24)\n", fmt); return 2; }
    const int min_gap = (argc > 7) ? atoi(argv[7]) : 15;
    const int rows = (int)((double)h * (topf <= 0.0 ? 1.0 : (topf > 1.0 ? 1.0 : topf)));
    const int bpp = rgb ? 3 : 1;
    const size_t m = (size_t)w * (size_t)rows;
    const size_t n = (size_t)w * (size_t)h * (size_t)bpp;
    const size_t step = (size_t)w * (size_t)bpp;
    if (w <= 0 || h <= 0 || fps <= 0.0) { fprintf(stderr, "cutscan: bad geometry\n"); return 2; }

#define MEAN_DIFF(X, Y, OUT)                                                        \
    do {                                                                            \
        long long acc_ = 0;                                                         \
        for (int y_ = 0; y_ < rows; ++y_) {                                         \
            const unsigned char *pa_ = (X) + (size_t)y_ * step;                      \
            const unsigned char *pb_ = (Y) + (size_t)y_ * step;                      \
            for (int x_ = 0; x_ < w; ++x_) {                                        \
                const double la_ = luma_of(pa_ + (size_t)x_ * (size_t)bpp, rgb);     \
                const double lb_ = luma_of(pb_ + (size_t)x_ * (size_t)bpp, rgb);     \
                acc_ += (long long)(lb_ > la_ ? lb_ - la_ : la_ - lb_);              \
            }                                                                       \
        }                                                                           \
        (OUT) = (double)acc_ / (double)m;                                            \
    } while (0)

    unsigned char *a = malloc(n), *b = malloc(n), *c = malloc(n);
    if (!a || !b || !c) { fprintf(stderr, "cutscan: out of memory\n"); return 1; }
    if (fread(a, 1, n, stdin) != n || fread(b, 1, n, stdin) != n) {
        fprintf(stderr, "cutscan: need at least two frames\n");
        return 1;
    }

    long frames = 2;              /* a is frame 0, b is frame 1 */
    int cuts = 0;
    long last_cut_idx = -1000000;
    double sum = 0.0, ring[CS_RING];
    int rn = 0, ri = 0;

    /* A CUT IS A SPIKE, NOT A BIG DIFFERENCE, AND IT IS A SPIKE THAT ENDS. The relative test alone called two thirds of a
       handheld street clip's motion edits; requiring the following frame to be quiet is what makes it an edit. */
    while (fread(c, 1, n, stdin) == n) {
        ++frames;
        double d_now = 0.0, d_after = 0.0;
        MEAN_DIFF(a, b, d_now);        /* boundary between frame frames-3 and frames-2 */
        MEAN_DIFF(b, c, d_after);      /* does the new frame hold still? */
        double med = 0.0;
        if (rn > 4) {
            double tmp[CS_RING];
            memcpy(tmp, ring, sizeof tmp);
            for (int i = 0; i < rn; ++i)
                for (int j = i + 1; j < rn; ++j)
                    if (tmp[j] < tmp[i]) { double t = tmp[i]; tmp[i] = tmp[j]; tmp[j] = t; }
            med = tmp[rn / 2];
        }
        const long cut_idx = frames - 2;   /* b's frame number */
        const double quiet = d_after > 0.5 ? d_after : 0.5;
        if (d_now > thr && d_now > CS_RATIO * med && d_now > CS_RATIO * quiet && cut_idx - last_cut_idx >= min_gap) {
            printf("cut %.3f %.2f\n", (double)cut_idx / fps, d_now);
            ++cuts; last_cut_idx = cut_idx;
        }
        sum += d_now;
        if (rn < CS_RING) ring[rn++] = d_now; else { ring[ri] = d_now; ri = (ri + 1) % CS_RING; }
        unsigned char *t = a; a = b; b = c; c = t;
    }
    const long total = frames - 1;
    fprintf(stderr, "cutscan %ld frames, thr %.1f, %s, gap %d, %d cuts (mean shot %.2f s of %.2f s), mean diff %.2f\n",
            total, thr, fmt, min_gap, cuts, cuts ? ((double)total / fps) / (double)cuts : 0.0, (double)total / fps,
            sum / (double)(total > 0 ? total : 1));
    free(a); free(b); free(c);
    return 0;
}
