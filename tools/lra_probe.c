/* lra_probe -- EBU Tech 3342 minimum-requirement test signals, verbatim from Table 1.
 * 1: -20 then -30 dBFS, 20 s each -> LRA 10 +-1
 * 2: -20 then -15              -> LRA  5 +-1
 * 3: -40 then -20              -> LRA 20 +-1
 * 4: -50 -35 -20 -35 -50       -> LRA 15 +-1
 * Five seconds of trailing silence follows each, as the standard requires: the analyser has 1.5 s of latency. */
#include <stdio.h>
#include <math.h>
#include "wu_loudness.h"

#define LRA_SR 48000 /* probe sample rate: tone, phase and meter must agree */
#define LRA_BLOCK 4800 /* 0.1 s feed block at LRA_SR */

static double run_case(const double *db, int nseg, int secs_each)
{
    WU_Loudness *m = wu_loudness_new((double)LRA_SR);
    static float l[LRA_BLOCK], r[LRA_BLOCK];
    long n = 0;                                    /* the global sample counter keeps the tone phase continuous */
    for (int s2 = 0; s2 < nseg; ++s2) {
        double a = pow(10.0, db[s2] / 20.0);
        long total = (long)secs_each * LRA_SR;
        for (long done = 0; done < total; done += LRA_BLOCK) {
            for (int i = 0; i < LRA_BLOCK; ++i, ++n)
                l[i] = r[i] = (float)(a * sin(2.0 * M_PI * 1000.0 * (double)n / (double)LRA_SR));
            wu_loudness_feed(m, l, r, LRA_BLOCK);
        }
    }
    for (int i = 0; i < LRA_BLOCK; ++i) l[i] = r[i] = 0.0f;
    for (int b = 0; b < 5 * LRA_SR / LRA_BLOCK; ++b) wu_loudness_feed(m, l, r, LRA_BLOCK);   /* 5 s trailing silence, as the standard requires */
    double v = wu_loudness_range(m);
    wu_loudness_free(m);
    return v;
}

int main(void)
{
    double c1[] = { -20, -30 }, c2[] = { -20, -15 }, c3[] = { -40, -20 };
    double c4[] = { -50, -35, -20, -35, -50 };
    struct { const char *n; const double *d; int k; int secs; double want; } tests[] = {
        { "3342 #1", c1, 2, 20, 10 }, { "3342 #2", c2, 2, 20, 5 },
        { "3342 #3", c3, 2, 20, 20 }, { "3342 #4", c4, 5, 20, 15 },
    };
    printf("%-10s %8s %8s %7s\n", "case", "measured", "expected", "delta");
    for (int i = 0; i < 4; ++i) {
        double got = run_case(tests[i].d, tests[i].k, tests[i].secs);
        printf("%-10s %8.1f %8.0f %7.1f\n", tests[i].n, got, tests[i].want, got - tests[i].want);
    }
    return 0;
}
