/* vbap_probe -- the speaker half, verified by numbers.
 * A panner is correct when: the source lands on the right speaker at 0 degrees to it, between two speakers in between,
 * and the sum of squares stays at 1 everywhere (constant power, so nothing jumps in loudness as it moves). */
#include <stdio.h>
#include <math.h>
#include "www/wb_atmos.h"

static void sweep(const char *name, const float *spk, int n, const float *azs, int na)
{
    printf("%s (%d speakers):", name, n);
    for (int i = 0; i < n; ++i) printf(" %+.0f", (double)spk[i]);
    printf("\n");
    for (int k = 0; k < na; ++k) {
        float g[16];
        int ok = wb_vbap_gains(azs[k], spk, n, g);
        float power = 0.0f, loudest = 0.0f;
        int at = -1;
        for (int i = 0; i < n; ++i) { power += g[i] * g[i]; if (g[i] > loudest) { loudest = g[i]; at = i; } }
        printf("   az %+4.0f ->", (double)azs[k]);
        for (int i = 0; i < n; ++i) if (g[i] > 0.001f) printf("  spk%+.0f=%.3f", (double)spk[i], (double)g[i]);
        printf("   power %.3f  %s\n", (double)power, ok ? "" : "(bad table)");
    }
}

int main(void)
{
    const float stereo[2] = { -90.0f, 90.0f };
    const float quad[4]   = { -135.0f, -45.0f, 45.0f, 135.0f };
    const float five[5]   = { -150.0f, -30.0f, 0.0f, 30.0f, 150.0f };
    const float azs[6]    = { 0.0f, 45.0f, 90.0f, 135.0f, 180.0f, -60.0f };
    sweep("stereo", stereo, 2, azs, 6);
    sweep("quad", quad, 4, azs, 6);
    sweep("5.1", five, 5, azs, 6);
    return 0;
}
