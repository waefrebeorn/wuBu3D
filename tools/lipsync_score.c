/* lipsync_score.c -- does the mouth follow the voice?
 *
 * Two series on the same frame grid: the envelope the renderer used (from the timeline dump) and the RMS of the mix
 * (from tools/audio_rms.c). If the mouth is being driven by the sound these agree; if it is being driven by anything
 * else -- a spelling, a table indexed from the wrong place, a lagged window -- they do not, and the correlation says so
 * with one number instead of an opinion about a video.
 *
 *   corr     Pearson correlation of the two series, same frame
 *   best     the best correlation over +/- MAXLAG frames and the lag that produced it, so a constant offset is
 *            reported as an offset instead of as noise
 *   closed   frames where the voice is loud and the mouth is shut (a mouth that does not open on a syllable)
 *   open     frames where the voice is silent and the mouth is open (the symptom that reads as "de synced")
 *
 * usage: lipsync_score <env.txt> <rms.txt>
 *        env.txt: one number per line, in frame order
 *        rms.txt: "<frame> <rms>" or one number per line
 * exit:   0 pass, 1 fail, 2 unreadable
 */
#include <stdio.h>

/* Minimum usable samples: input sanity and the lag-overlap floor are one rule. */
#define LS_MIN_N 20
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MIN_CORR   0.80f   /* a mouth that follows the voice correlates far above this; anything else is a bug */
#define MAXLAG     8       /* frames searched either way: 8 frames is 266 ms at 30 fps */
#define LOUD       0.03f   /* the RMS level that counts as speaking in this mix */
#define SILENT     0.005f
#define SHUT       0.10f   /* mouth below this is a shut mouth */
#define OPENED     0.25f   /* and above this is an open one */
#define MAXS       20000

static int load(const char *path, double *v)
{
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "lipsync_score: cannot open %s\n", path); return -1; }
    char line[256];
    int n = 0;
    while (fgets(line, sizeof line, f) && n < MAXS) {
        char *p = line;
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p || *p == '\n' || *p == '#') continue;
        /* "<frame> <rms>" or a bare number: take the LAST field, which is the value either way */
        char *last = p;
        for (char *q = p; *q; ++q) if (*q == ' ') last = q + 1;
        v[n++] = atof(last);
    }
    fclose(f);
    return n;
}

static double corr(const double *a, const double *b, int n)
{
    double ma = 0, mb = 0;
    for (int i = 0; i < n; ++i) { ma += a[i]; mb += b[i]; }
    ma /= n; mb /= n;
    double sa = 0, sb = 0, sab = 0;
    for (int i = 0; i < n; ++i) {
        double da = a[i] - ma, db = b[i] - mb;
        sa += da * da; sb += db * db; sab += da * db;
    }
    if (sa <= 0 || sb <= 0) return 0.0;
    return sab / sqrt(sa * sb);
}

int main(int argc, char **argv)
{
    if (argc < 3) { fprintf(stderr, "usage: lipsync_score <env.txt> <rms.txt>\n"); return 2; }
    static double env[MAXS], rms[MAXS];
    int ne = load(argv[1], env), nr = load(argv[2], rms);
    if (ne < LS_MIN_N || nr < LS_MIN_N) { fprintf(stderr, "lipsync_score: %d env, %d rms\n", ne, nr); return 2; }
    int n = ne < nr ? ne : nr;

    double c0 = corr(env, rms, n);
    double best = -2.0; int bl = 0;
    for (int lag = -MAXLAG; lag <= MAXLAG; ++lag) {
        int m = n - (lag > 0 ? lag : -lag);
        if (m < LS_MIN_N) continue;
        double c = lag >= 0 ? corr(env + lag, rms, m) : corr(env, rms + (-lag), m);
        if (c > best) { best = c; bl = lag; }
    }

    int shut = 0, open = 0, loud = 0, silent = 0;
    for (int i = 0; i < n; ++i) {
        if (rms[i] > LOUD) { ++loud; if (env[i] < SHUT) ++shut; }
        else if (rms[i] < SILENT) { ++silent; if (env[i] > OPENED) ++open; }
    }

    printf("lipsync_score: %d frames\n", n);
    printf("  corr     : %.3f at the same frame\n", c0);
    printf("  best     : %.3f at lag %+d frame(s) (%.0f ms)\n", best, bl, bl * 1000.0 / 30.0);
    printf("  shut     : %d of %d loud frames have the mouth closed (%.0f%%)\n", shut, loud, loud ? 100.0 * shut / loud : 0.0);
    printf("  open     : %d of %d silent frames have the mouth open\n", open, silent);

    int bad = 0;
    if (c0 < MIN_CORR) { printf("  FAIL mouth and voice correlate %.3f, under %.2f\n", c0, (double)MIN_CORR); bad = 1; }
    if (bl != 0 && best - c0 > 0.10) { printf("  FAIL the best fit is %+d frames away: the mouth is offset from the voice\n", bl); bad = 1; }
    if (open > 0) { printf("  FAIL %d silent frame(s) with an open mouth\n", open); bad = 1; }
    printf("lipsync_score: %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
