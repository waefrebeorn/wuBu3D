/* wu_loudness.c -- ITU-R BS.1770 integrated loudness, so the engine can MEASURE its own mix.
 *
 * Coefficients and procedure are the recommendation's, not invented: stage 1 is the head model (shelf) at 48 kHz and
 * stage 2 is the RLB high-pass, then 400 ms blocks overlapping by 75 %, gated first at -70 LKFS and again at -10 dB
 * relative to the level that survives the first gate. L = -0.691 + 10 log10(sum of channel mean squares).
 *
 * The point of it: "we mix to -27 LKFS" was a hope until something measured it. A limiter ceiling proves peak
 * compliance only; a mix can be peak-legal and 12 LU too loud.
 */
#include "wu_loudness.h"

/* BS.1770 loudness constants (values unchanged). */
#define LOUD_K_OFF     (-0.691)  /* K-weighting offset in the LUFS identity */
#define LOUD_SILENCE   (-1.0e9)  /* digital-silence return */
#define LOUD_ABS_GATE  (-70.0)   /* absolute gate, LUFS */
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double b0, b1, b2, a1, a2, z1, z2; } BQ;

static void bq_init(BQ *f, double b0, double b1, double b2, double a1, double a2)
{ f->b0 = b0; f->b1 = b1; f->b2 = b2; f->a1 = a1; f->a2 = a2; f->z1 = f->z2 = 0.0; }

static double bq_run(BQ *f, double x)
{
    double y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

struct WU_Loudness {
    double sr;
    BQ l1, l2, r1, r2;
    double seg_ms[WU_LOUD_MAX_SEG];   /* mean square per channel-summed segment */
    int nseg;
    int seg_samples;                  /* samples per 100 ms segment */
    int acc;
    double acc_sum;
    double peak;
};

WU_Loudness *wu_loudness_new(double sr)
{
    WU_Loudness *L = calloc(1, sizeof *L);
    if (!L) return NULL;
    L->sr = sr;
    /* stage 1: head shelf, 48 kHz values from BS.1770 Table 1 */
    bq_init(&L->l1, 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585);
    bq_init(&L->r1, 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585);
    /* stage 2: RLB high-pass */
    bq_init(&L->l2, 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621);
    bq_init(&L->r2, 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621);
    L->seg_samples = (int)(sr * 0.1 + 0.5);
    if (L->seg_samples < 1) L->seg_samples = 1;
    return L;
}

void wu_loudness_free(WU_Loudness *L) { free(L); }

void wu_loudness_feed(WU_Loudness *L, const float *l, const float *r, int n)
{
    if (!L || !l || !r) return;
    for (int i = 0; i < n; ++i) {
        double xl = bq_run(&L->l2, bq_run(&L->l1, (double)l[i]));
        double xr = bq_run(&L->r2, bq_run(&L->r1, (double)r[i]));
        L->acc_sum += xl * xl + xr * xr;
        double pl = fabs((double)l[i]), pr = fabs((double)r[i]);
        if (pl > L->peak) L->peak = pl;
        if (pr > L->peak) L->peak = pr;
        if (++L->acc >= L->seg_samples) {
            if (L->nseg < WU_LOUD_MAX_SEG) {
                L->seg_ms[L->nseg++] = L->acc_sum / (double)L->seg_samples;   /* both channels summed, as BS.1770 does */
            }
            L->acc = 0; L->acc_sum = 0.0;
        }
    }
}

double wu_loudness_peak(const WU_Loudness *L) { return L ? L->peak : 0.0; }

/* a 400 ms block is four consecutive 100 ms segments */
static double block_lufs(const WU_Loudness *L, int seg)
{
    double z = 0.0;
    int k;
    for (k = 0; k < 4; ++k) z += L->seg_ms[seg + k];
    z /= 4.0;
    if (z <= 0.0) return LOUD_SILENCE;                      /* digital silence */
    return LOUD_K_OFF + 10.0 * log10(z);
}

/* LOUDNESS RANGE, EBU Tech 3342. Short-term loudness is a 3 s sliding window sampled at 10 Hz (my 100 ms segments, 30 of
 * them), gated at -70 LUFS and then at -20 LU relative to the absolute-gated level - DELIBERATELY 10 LU DEEPER than the
 * integrated gate, so quiet-but-real foreground still counts toward the range while noise and silence do not. The measure
 * is the spread between the 10th and 95th percentiles: the low end ignores a fade-out, the high end ignores one gunshot. */
static int cmp_d(const void *a, const void *b)
{ double x = *(const double *)a, y = *(const double *)b; return (x < y) ? -1 : (x > y); }

double wu_loudness_range(const WU_Loudness *L)
{
    if (!L || L->nseg < 30) return 0.0;
    static double st[WU_LOUD_MAX_SEG];
    int ns = 0;
    for (int seg = 0; seg + 30 <= L->nseg; ++seg) {
        double z = 0.0;
        for (int k = 0; k < 30; ++k) z += L->seg_ms[seg + k];
        z /= 30.0;
        if (z > 0.0) st[ns++] = LOUD_K_OFF + 10.0 * log10(z);
    }
    if (ns < 1) return 0.0;
    /* absolute gate */
    static double gated[WU_LOUD_MAX_SEG];
    int ng = 0;
    for (int i = 0; i < ns; ++i) if (st[i] >= LOUD_ABS_GATE) gated[ng++] = st[i];
    if (ng < 1) return 0.0;
    /* relative gate, -20 LU, from the absolute-gated mean power */
    double p = 0.0;
    for (int i = 0; i < ng; ++i) p += pow(10.0, gated[i] / 10.0);
    double abs_gated = 10.0 * log10(p / ng);
    double rel = abs_gated - 20.0;
    int nr = 0;
    for (int i = 0; i < ng; ++i) if (gated[i] >= rel) gated[nr++] = gated[i];
    if (nr < 1) return 0.0;
    qsort(gated, (size_t)nr, sizeof gated[0], cmp_d);
    int ilo = (int)((double)(nr - 1) * 10.0 / 100.0 + 0.5);
    int ihi = (int)((double)(nr - 1) * 95.0 / 100.0 + 0.5);
    if (ilo < 0) ilo = 0; if (ihi > nr - 1) ihi = nr - 1;
    return gated[ihi] - gated[ilo];
}

double wu_loudness_integrated(const WU_Loudness *L)
{
    if (!L || L->nseg < 4) return LOUD_SILENCE;
    int nb = L->nseg - 3;
    /* first gate: absolute -70 LKFS */
    double sum = 0.0; int cnt = 0;
    for (int b2 = 0; b2 < nb; ++b2) {
        double lk = block_lufs(L, b2);
        if (lk > LOUD_ABS_GATE) { sum += pow(10.0, (lk - LOUD_K_OFF) / 10.0); ++cnt; }
    }
    if (!cnt) return LOUD_SILENCE;
    double rel = LOUD_K_OFF + 10.0 * log10(sum / cnt) - 10.0;   /* relative gate */
    sum = 0.0; cnt = 0;
    for (int b2 = 0; b2 < nb; ++b2) {
        double lk = block_lufs(L, b2);
        if (lk > LOUD_ABS_GATE && lk > rel) { sum += pow(10.0, (lk - LOUD_K_OFF) / 10.0); ++cnt; }
    }
    if (!cnt) return LOUD_SILENCE;
    return LOUD_K_OFF + 10.0 * log10(sum / cnt);
}
