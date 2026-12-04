/* filmstat -- measure a film against the reference band in docs/THE_SAUCE.md, in C.
 *
 * The band, measured across nine reference films from six authors:
 *     saturation 0.34 .. 0.54      mean luma 75 .. 136      luma p95 161 .. 200
 * THE_SAUCE.md recorded my own films at saturation 0.25-0.30 and noted "the grade push to 1.42 was made after that
 * measurement and has not been re-measured yet". This is the instrument that re-measures it, so the claim stops being a
 * note and becomes a number.
 *
 * usage: ffmpeg -v error -i film.mp4 -f rawvideo -pix_fmt rgb24 - \
 *          | filmstat <w> <h> [fps]
 * prints one line per second of film and a summary band verdict at the end.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: filmstat <w> <h> [fps]\n"); return 2; }
    const int w = atoi(argv[1]), h = atoi(argv[2]);
    const double fps = (argc > 3) ? atof(argv[3]) : 30.0;
    /* A FILENAME IN A STDIN TOOL IS AN INFINITE LOOP, NOT A MISTAKE YOU GET TOLD ABOUT. filmstat reads raw frames from
       stdin, so `filmstat /tmp/x.rgb 720 1280` sets w = atoi("/tmp/x.rgb") = 0 and n = 0; then `fread(px,1,0)` returns
       0, which equals n, so the read loop never terminates -- it printed 678,000 seconds of "-nan luma" into the log and
       filled 22 MB before it was killed. Validating the geometry is the only way a wrong invocation fails loudly. */
    if (w <= 0 || h <= 0 || fps <= 0.0) {
        fprintf(stderr, "filmstat: bad geometry %dx%d at %.1f fps -- usage: filmstat <w> <h> [fps] reading rgb24 on stdin\n",
                w, h, fps);
        return 2;
    }
    const size_t n = (size_t)w * (size_t)h * 3;
    if (n == 0) return 2;
    unsigned char *px = malloc(n);
    if (!px) return 1;

    long frames = 0;
    double sum_luma = 0.0, sum_sat = 0.0;
    long hist[256];
    for (int i = 0; i < 256; ++i) hist[i] = 0;
    double sum_sat_sq = 0.0;
    /* WARM FRACTION: how much of the frame is lit by a warm source -- an ember, a lamp, a bulb. The reference shorts
       never light a night scene with one colour only; there is a small, hot, warm area that the eye finds in the first
       frame. Counted as r clearly above b and bright enough to be a source rather than tinted snow. */
    double sum_warm = 0.0, peak_warm = 0.0;

    /* one-second window report, so a film that is in band on average but out of band in one act is visible */
    int win_frames = (int)(fps + 0.5);
    double win_luma = 0.0, win_sat = 0.0;
    int win_n = 0;

    while (fread(px, 1, n, stdin) == n) {
        double fl = 0.0, fs = 0.0; long warm = 0;
        for (size_t i = 0; i < n; i += 3) {
            const int r = px[i], g = px[i + 1], b = px[i + 2];
            const double y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            fl += y;
            hist[(int)(y + 0.5) & 255] += 1;
            int mx = r > g ? r : g; if (b > mx) mx = b;
            int mn = r < g ? r : g; if (b < mn) mn = b;
            fs += (mx > 0) ? (double)(mx - mn) / (double)mx : 0.0;
            if (r > 90 && (double)r > 1.35 * (double)b) warm += 1;
        }
        fl /= (double)(w * h);
        fs /= (double)(w * h);
        { const double fw = (double)warm / (double)(w * h); sum_warm += fw; if (fw > peak_warm) peak_warm = fw; }
        sum_luma += fl;
        sum_sat += fs;
        sum_sat_sq += fs * fs;
        win_luma += fl; win_sat += fs; ++win_n;
        ++frames;

        if (win_n >= win_frames) {
            printf("t %5.1fs  luma %5.1f  sat %.3f\n", (double)frames / fps, win_luma / win_n, win_sat / win_n);
            win_luma = win_sat = 0.0; win_n = 0;
        }
    }
    if (!frames) { fprintf(stderr, "filmstat: no frames\n"); return 1; }

    const double ml = sum_luma / (double)frames;
    const double ms = sum_sat / (double)frames;
    const double var = sum_sat_sq / (double)frames - ms * ms;
    /* luma percentiles over every pixel of every frame */
    long total = 0;
    for (int i = 0; i < 256; ++i) total += hist[i];
    long acc = 0;
    int p05 = 0, p95 = 255;
    for (int i = 0; i < 256; ++i) { acc += hist[i]; if (!p05 && acc >= total / 20) p05 = i; if (acc >= total * 19 / 20) { p95 = i; break; } }

    printf("\nfilmstat: %ld frames, %.1f s\n", frames, (double)frames / fps);
    printf("  mean luma %.1f  (band 75-136) %s\n", ml, (ml >= 75.0 && ml <= 136.0) ? "IN" : "OUT");
    printf("  luma p5 %d  p95 %d  (p95 band 161-200) %s\n", p05, p95, (p95 >= 161 && p95 <= 200) ? "IN" : "OUT");
    printf("  mean warm %.4f  peak %.4f  (fraction lit by a warm source: an ember, a lamp, a bulb)\n",
           sum_warm / (double)frames, peak_warm);
    printf("  mean sat %.3f  sd %.3f  (band 0.34-0.54) %s\n", ms, sqrt(var > 0 ? var : 0), (ms >= 0.34 && ms <= 0.54) ? "IN" : "OUT");
    return 0;
}
