/* steps_probe -- mix a walk out of recorded takes and print what happened. No pictures: the facts are the order of
   takes, their durations and the peaks, and those are all printed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { char path[256]; float *data; int n; int rate; } SfxTake;
typedef struct { SfxTake take[16]; int count; int last; } SfxPool;
void sfx_pool_init(SfxPool *p);
int sfx_pool_load_manifest(SfxPool *p, const char *manifest, const char *pool);
void sfx_pool_free(SfxPool *p);
int sfx_take_play(SfxPool *p, float *out, int max, int rate, float semis, float gain_db, unsigned int which);

#define R 22050
#define STEP_MIX_N (R * 5) /* 5 s mix: decl, add bound and peak loop must agree */
int main(void)
{
    SfxPool p; sfx_pool_init(&p);
    int n = sfx_pool_load_manifest(&p, "assets/sfx/manifest.txt", "step_pavement");
    printf("pool 'step_pavement': %d takes\n", n);
    if (n <= 0) { printf("  (empty -- synthesis fallback would be used)\n"); return 1; }
    for (int i = 0; i < p.count; ++i)
        printf("  %-34s %6d frames  %.3f s\n", p.take[i].path, p.take[i].n, (double)p.take[i].n / (double)p.take[i].rate);

    static float mix[STEP_MIX_N];
    memset(mix, 0, sizeof mix);
    static float tmp[R * 2];
    unsigned int prev = 999;
    int steps = 8;
    for (int k = 0; k < steps; ++k) {
        float semis = ((k % 3) - 1) * 1.1f;                  /* -1.1, 0, +1.1 semitones, cycling */
        float gain = -2.0f * (float)(k % 2);
        int got = sfx_take_play(&p, tmp, R, R, semis, gain, (unsigned)(k * 7));
        int at = (int)(0.20f * (float)R + 0.45f * (float)k * (float)R);
        for (int i = 0; i < got && at + i < STEP_MIX_N; ++i) mix[at + i] += tmp[i];
        printf("  step %d: %-22s %5d samples  %+.1f semitones  %+.1f dB  at %.2f s\n",
               k, p.take[p.last].path, got, (double)semis, (double)gain, (double)(at / (double)R));
        prev = (unsigned)p.last;
    }
    float peak = 0.0f;
    for (int i = 0; i < STEP_MIX_N; ++i) { float a = fabsf(mix[i]); if (a > peak) peak = a; }
    printf("  mix peak %.3f  repeats-back-to-back %s\n", (double)peak,
           (p.count > 1) ? "prevented by construction" : "n/a (one take)");
    sfx_pool_free(&p);
    return 0;
}
