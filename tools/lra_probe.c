/* lra_probe -- EBU Tech 3342 minimum-requirement test signals, verbatim from Table 1.
 * 1: -20 then -30 dBFS, 20 s each -> LRA 10 +-1
 * 2: -20 then -15              -> LRA  5 +-1
 * 3: -40 then -20              -> LRA 20 +-1
 * 4: -50 -35 -20 -35 -50       -> LRA 15 +-1
 * Five seconds of trailing silence follows each, as the standard requires: the analyser has 1.5 s of latency. */
#include <stdio.h>
#include <math.h>
#include "wu_loudness.h"

static double run_case(const double *db, int nseg, int secs_each)
{
    WU_Loudness *m = wu_loudness_new(48000.0);
    static float l[4800], r[4800];
    long n = 0;                                    /* the global sample counter keeps the tone phase continuous */
    for (int s2 = 0; s2 < nseg; ++s2) {
        double a = pow(10.0, db[s2] / 20.0);
        long total = (long)secs_each * 48000;
        for (long done = 0; done < total; done += 4800) {
            for (int i = 0; i < 4800; ++i, ++n)
                l[i] = r[i] = (float)(a * sin(2.0 * M_PI * 1000.0 * (double)n / 48000.0));
            wu_loudness_feed(m, l, r, 4800);
        }
    }
    for (int i = 0; i < 4800; ++i) l[i] = r[i] = 0.0f;
    for (int b = 0; b < 50; ++b) wu_loudness_feed(m, l, r, 4800);   /* 5 s trailing silence, as the standard requires */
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
