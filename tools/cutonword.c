/* cutonword — do the cuts land on the words? In C11, reading the edit list and the word track directly.
 *
 * This replaces tools/cut_on_word.py. The Python version needed ffmpeg for scene detection, then a JSON parse of the
 * manifest; the shots are already compiled into the header, so the C version reads the header's shot durations and the
 * word track's onsets and subtracts them. Nothing is detected, which is the point: on our own film the largest
 * frame-to-frame change is the caption appearing, so scene detection counted one-word captions as cuts and reported a
 * median 0.47 s away from any word.
 *
 * A cut that falls inside a word counts as on that word; the distance is to the word's interval, not to its onset.
 *
 * THE GATE IS THE REFERENCE'S TOLERANCE, NOT FRAME ACCURACY. Measured on @0xFrosteeze's film (122 cuts, 174 s): median
 * distance from a cut to the nearest word onset 0.120 s, 98 % within 0.2 s, and only 20 % within two frames. A rule of
 * "within two frames" would fail the reference itself, so the gate is: median < 0.15 s and 95 % within 0.2 s.
 *
 * usage: cutonword <header.h> <words.txt> [--verbose]
 * Exit 0 pass, 1 fail, 2 unreadable input.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Gate tolerance: the within-0.2s count and the verbose flag read one value. */
#define COW_TOL02 0.2

#define MAXW 20000
#define COW_WORD_W 64  /* word buffer width: struct field and both readers */
#define COW_PCT    100 /* percent factor in the gate and the printout */

typedef struct { double t, t1; char w[COW_WORD_W]; } Onset;

static int cmp_d(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: cutonword <header.h> <words.txt> [--verbose]\n");
        return 2;
    }
    int verbose = (argc > 3 && !strcmp(argv[3], "--verbose"));

    /* the edit list: every shot's duration, summed to a boundary */
    FILE *h = fopen(argv[1], "r");
    if (!h) { fprintf(stderr, "cutonword: cannot read %s\n", argv[1]); return 2; }
    char line[2048];
    double *cuts = NULL;
    int ncut = 0;
    double t = 0;
    int in_table = 0;
    while (fgets(line, sizeof line, h)) {
        if (strstr(line, "TOON_SHOT[")) { in_table = 1; continue; }
        if (in_table && !strncmp(line, "};", 2)) { in_table = 0; continue; }
        if (!in_table) continue;
        /* the second field of each row is the shot duration: "{ 0, 0.595f, {...}, ... }" */
        char *comma = strchr(line, ',');
        if (!comma) continue;
        double d = atof(comma + 1);
        if (d <= 0) continue;
        cuts = realloc(cuts, sizeof(double) * (size_t)(ncut + 1));
        t += d;
        cuts[ncut++] = t;
    }
    /* keep the handle: the word track may be read from this same header below */
    rewind(h);
    if (ncut < 2) { fprintf(stderr, "cutonword: no shot table in %s\n", argv[1]); return 2; }
    int nb = ncut - 1;            /* the last shot's end is not a cut */

    /* THE WORDS ARE THE FILM'S OWN. Passing the ASR file as the reference graded every cut against whisper's segment
       clock, which disagrees with the audio by up to 1.8 s inside a line -- so the gate could read "median 0.000 s" while
       the cuts were landing in a silence. With "-" the onsets are read from the same header the renderer uses, so the
       measurement and the picture share one clock by construction. */
    Onset *on = malloc(sizeof(Onset) * MAXW);
    int non = 0;
    if (!strcmp(argv[2], "-")) {
        rewind(h);
        int inword = 0;
        while (fgets(line, sizeof line, h) && non < MAXW) {
            if (strstr(line, "TOON_WORD[")) { inword = 1; continue; }
            if (inword && !strncmp(line, "};", 2)) break;
            if (!inword) continue;
            double t0, t1;
            char word[COW_WORD_W];
            if (sscanf(line, " { \"%63[^\"]\", %lff, %lf", word, &t0, &t1) == 3) {
                on[non].t = t0;
                on[non].t1 = t1;
                snprintf(on[non].w, sizeof on[non].w, "%s", word);
                non++;
            }
        }
    } else {
        FILE *w = fopen(argv[2], "r");
        if (!w) { fprintf(stderr, "cutonword: cannot read %s\n", argv[2]); return 2; }
        while (fgets(line, sizeof line, w) && non < MAXW) {
            double t0, t1;
            char word[COW_WORD_W];
            if (sscanf(line, "%lf %lf %63s", &t0, &t1, word) == 3) {
                on[non].t = t0;
                on[non].t1 = t1;
                snprintf(on[non].w, sizeof on[non].w, "%s", word);
                non++;
            }
        }
        fclose(w);
    }
    if (non == 0) { fprintf(stderr, "cutonword: no words in %s\n", argv[2]); return 2; }

    double *d = malloc(sizeof(double) * (size_t)nb);
    int within2 = 0, within02 = 0, onword = 0;
    for (int i = 0; i < nb; ++i) {
        /* A CUT INSIDE A WORD IS ON THAT WORD. Measuring only the distance to the nearest ONSET marked every cut at the
           second half of a line as a miss -- it lands 0.25 s after the final word's onset, which is the end of that word,
           not an error. The distance is to the word's interval: zero inside it, otherwise to whichever edge is nearer. */
        double best = 1e9, bw = 0;
        int bi = 0;
        for (int k = 0; k < non; ++k) {
            double dd;
            if (cuts[i] >= on[k].t && cuts[i] <= on[k].t1) dd = 0.0;
            else if (cuts[i] < on[k].t) dd = on[k].t - cuts[i];
            else dd = cuts[i] - on[k].t1;
            if (dd < best) { best = dd; bw = on[k].t; bi = k; }
        }
        d[i] = best;
        if (best <= 2.0 / 30.0 + 1e-6) within2++;
        if (best <= COW_TOL02 + 1e-6) within02++;
        if (best <= 1e-3) onword++;
        if (verbose && best > COW_TOL02)
            printf("  cut %6.3f s  nearest word %8.3f s (%s)  off by %.3f s\n", cuts[i], bw, on[bi].w, best);
    }
    qsort(d, (size_t)nb, sizeof(double), cmp_d);
    double median = nb % 2 ? d[nb / 2] : 0.5 * (d[nb / 2 - 1] + d[nb / 2]);
    double p95 = d[(int)(0.95 * (nb - 1))];   /* ascending: p95 is the worst 5 % */
    int pass = (median < 0.15) && ((double)COW_PCT * within02 / nb >= 95.0);

    printf("cutonword: %d cuts against %d word onsets\n", nb, non);
    printf("  median %.3f s   p95 %.3f s   within 2 frames %d %%   within 0.2 s %d %%   exactly on a word %d %%\n",
           median, p95, COW_PCT * within2 / nb, COW_PCT * within02 / nb, COW_PCT * onword / nb);
    printf("  gate: median < 0.15 s and 95 %% within 0.2 s  -> %s\n", pass ? "PASS" : "FAIL");
    free(d); free(cuts); free(on);
    return pass ? 0 : 1;
}
