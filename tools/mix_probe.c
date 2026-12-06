/* mix_probe -- routing verified by printed peaks, not by ear and not by picture. */
#include <stdio.h>
#include <math.h>
#include "wu_mix.h"
#define R 4800
int main(void)
{
    WuMix *m = wu_mix_new(R);
    static float tone[R], noise[R], l[R], r[R];
    for (int i = 0; i < R; ++i) { tone[i] = 0.5f * sinf(2.0f * 3.14159265f * 220.0f * (float)i / 48000.0f); noise[i] = 0.1f; }
    wu_mix_put(m, WU_TRACK_VOICE, tone, R, 0);
    wu_mix_put(m, WU_TRACK_WORLD, noise, R, 0);

    printf("both tracks, centre:        peak %.4f (expect ~0.60 x 0.707)\n", (double)wu_mix_render(m, l, r, 1.0f));

    wu_mix_set_mute(m, WU_TRACK_WORLD, 1);
    printf("world muted:                peak %.4f (expect voice only)\n", (double)wu_mix_render(m, l, r, 1.0f));

    wu_mix_set_mute(m, WU_TRACK_WORLD, 0);
    wu_mix_set_solo(m, WU_TRACK_WORLD, 1);
    printf("world soloed (mute loses):  peak %.4f (expect noise only)\n", (double)wu_mix_render(m, l, r, 1.0f));
    wu_mix_set_solo(m, WU_TRACK_WORLD, 0);

    wu_mix_set_pan(m, WU_TRACK_VOICE, -1.0f);
    wu_mix_render(m, l, r, 1.0f);
    float pl = l[100] < 0 ? -l[100] : l[100], pr = r[100] < 0 ? -r[100] : r[100];
    printf("voice hard left:            L %.4f  R %.4f (expect L >> R)\n", (double)pl, (double)pr);
    wu_mix_set_pan(m, WU_TRACK_VOICE, 0.0f);

    /* put() outside the timeline must be clipped, not written past the end */
    int wrote = wu_mix_put(m, WU_TRACK_VOICE, tone, R, R - 100);
    printf("put at the tail:            wrote %d of %d samples\n", wrote, R);
    printf("track peaks: voice %.4f world %.4f\n", (double)wu_mix_track_peak(m, WU_TRACK_VOICE), (double)wu_mix_track_peak(m, WU_TRACK_WORLD));
    wu_mix_free(m);
    return 0;
}
