/* ild_probe -- the level cue as a function of FREQUENCY, which is the only way to test a head shadow.
 * A flat gain gives the same loss to a 200 Hz tone and a 4 kHz tone. A real head does not: below 500 Hz the wave
 * diffracts round the skull and both ears hear nearly the same level; above a few kHz the far ear is in a shadow.
 * Expected from the literature: ~1-2 dB at 200 Hz, ~15 dB at 4 kHz for a source at the side, and the effect growing
 * with frequency above 500 Hz. */
#include <stdio.h>
#include <math.h>
#include "www/wb_atmos.h"

#define IL_SR 48000 /* probe sample rate: create and tone phase must agree */

static void tone(float az, float hz)
{
    enum { N = 8192 };
    static float in[N], l[N], r[N];
    wb_atmos *sp = wb_atmos_create(IL_SR);
    wb_atmos_set_binaural(sp, 1);
    wb_atmos_set_room(sp, 0.0f, 20.0f);
    wb_atmos_set_position(sp, az, 0.0f, 1.0f);
    for (int i = 0; i < N; ++i) in[i] = 0.5f * sinf(6.2831853f * hz * (float)i / (float)IL_SR);
    wb_atmos_process(sp, in, l, r, N);
    double el = 0.0, er = 0.0;
    for (int i = N / 2; i < N; ++i) { el += (double)l[i] * l[i]; er += (double)r[i] * r[i]; }
    el = sqrt(el / (N / 2)); er = sqrt(er / (N / 2));
    double near_ear = (az > 0) ? er : el, far_ear = (az > 0) ? el : er;
    printf("   az %+4.0f  %5.0f Hz -> near %.4f  far %.4f   ILD %+5.1f dB\n",
           (double)az, (double)hz, near_ear, far_ear, 20.0 * log10(far_ear / near_ear));
    wb_atmos_free(sp);
}

int main(void)
{
    float hz[] = { 200.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f };
    printf("head shadow by frequency, source at the side (+90):\n");
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; ++i) tone(90.0f, hz[i]);
    printf("source dead ahead (+0):\n");
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; ++i) tone(0.0f, hz[i]);
    return 0;
}
