/* elevation_probe -- the vertical cue, tested where it lives.
 * The pinna notch must MOVE: deepest loss near 6 kHz for a source 45 degrees down, near 10 kHz for 45 up, and shallower
 * as the source rises. A notch that does not move cannot tell up from down, which is the failure this probe exists to
 * catch. Measured as attenuation of a pure tone against the dry input. */
#include <stdio.h>
#include <math.h>
#include "www/wb_atmos.h"

#define EP_SR 48000 /* probe sample rate: create and tone phase must agree */

static double tone_level(float el, float hz)
{
    enum { N = 8192 };
    static float in[N], l[N], r[N];
    wb_atmos *sp = wb_atmos_create(EP_SR);
    wb_atmos_set_binaural(sp, 1);
    wb_atmos_set_room(sp, 0.0f, 20.0f);
    wb_atmos_set_position(sp, 0.0f, el, 1.0f);
    for (int i = 0; i < N; ++i) in[i] = 0.5f * sinf(6.2831853f * hz * (float)i / (float)EP_SR);
    wb_atmos_process(sp, in, l, r, N);
    double e = 0.0;
    for (int i = N / 2; i < N; ++i) e += (double)l[i] * l[i];
    double rms = sqrt(e / (N / 2));
    wb_atmos_free(sp);
    return 20.0 * log10(rms / 0.353553);
}

int main(void)
{
    float els[] = { -45.0f, -20.0f, 0.0f, 20.0f, 45.0f, 80.0f };
    float hz[]  = { 4000.0f, 6000.0f, 8000.0f, 10000.0f, 12000.0f, 14000.0f };
    printf("attenuation dB, elevation down the side, tone across the top:\n        ");
    for (unsigned j = 0; j < sizeof hz / sizeof hz[0]; ++j) printf("%7.0f", (double)hz[j]);
    printf("\n");
    for (unsigned i = 0; i < sizeof els / sizeof els[0]; ++i) {
        printf("el %+4.0f ", (double)els[i]);
        for (unsigned j = 0; j < sizeof hz / sizeof hz[0]; ++j) printf("%7.1f", tone_level(els[i], hz[j]));
        printf("\n");
    }
    return 0;
}
