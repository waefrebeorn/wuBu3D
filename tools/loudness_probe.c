/* loudness_probe -- the meter against the EBU reference, then against a rendered film.
 *
 * The calibration that matters (EBU Tech 3341): a 1 kHz sine at -20 dBFS in BOTH channels measures -20.0 LUFS. The
 * K-weighting's gain at 1 kHz is +0.691 dB, which cancels the -0.691 constant exactly - the first version of this probe
 * compared against -0.691 + 20log10(a) and read every case 0.70 LU "wrong" when it was the expectation that was wrong.
 * A constant offset across all levels is the signature of a gain, not of a broken gate.
 */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "wu_loudness.h"

#define LP_SR 48000 /* probe sample rate: buffer, phase and meter must agree */
#define LP_BLOCK 4096 /* feed block: buffers and flush bound */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double measure_sine(double amp)
{
    enum { N = LP_SR * 3 };
    static float l[N], r[N];
    for (int i = 0; i < N; ++i) { float v = (float)(amp * sin(2.0 * M_PI * 1000.0 * i / LP_SR)); l[i] = r[i] = v; }
    WU_Loudness *m = wu_loudness_new((double)LP_SR);
    wu_loudness_feed(m, l, r, N);
    double L = wu_loudness_integrated(m);
    wu_loudness_free(m);
    return L;
}

static int measure_wav(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { printf("cannot open %s\n", path); return 0; }
    unsigned char h[44];
    if (fread(h, 1, 44, f) != 44) { fclose(f); return 0; }
    int ch = h[22] | (h[23] << 8), bits = h[34] | (h[35] << 8), rate = h[24] | (h[25] << 8) | (h[26] << 16) | (h[27] << 24);
    WU_Loudness *m = wu_loudness_new(rate > 0 ? rate : (double)LP_SR);
    static float bl[LP_BLOCK], br[LP_BLOCK];
    int16_t s[2];
    int n = 0;
    while (fread(s, 2, ch >= 2 ? 2 : 1, f) == (size_t)(ch >= 2 ? 2 : 1)) {
        bl[n] = s[0] / 32768.0f; br[n] = (ch >= 2) ? s[1] / 32768.0f : bl[n];
        if (++n == LP_BLOCK) { wu_loudness_feed(m, bl, br, n); n = 0; }
    }
    if (n) wu_loudness_feed(m, bl, br, n);
    double L = wu_loudness_integrated(m), pk = wu_loudness_peak(m);
    printf("%s: %d Hz, %d ch, %d bit -> %.1f LUFS, peak %.3f linear (%.2f dBFS)\n", path, rate, ch, bits, L, pk,
           pk > 0 ? 20.0 * log10(pk) : -999.0);
    wu_loudness_free(m); fclose(f);
    return 1;
}

int main(int argc, char **argv)
{
    printf("%-18s %10s %10s %8s\n", "signal", "measured", "EBU ref", "error");
    double amps[] = { 0.1, 0.0316228, 0.501187 };
    for (int i = 0; i < 3; ++i) {
        double got = measure_sine(amps[i]);
        double want = 20.0 * log10(amps[i]);   /* the EBU calibration: dBFS sine in both channels == LUFS */
        printf("%-18s %10.2f %10.2f %8.2f\n", i == 0 ? "-20 dBFS 1 kHz" : (i == 1 ? "-30 dBFS 1 kHz" : "-6 dBFS 1 kHz"),
               got, want, got - want);
    }
    if (argc > 1) measure_wav(argv[1]);
    return 0;
}
