#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { char path[256]; float *data; int n; int rate; } SfxTake;
typedef struct { SfxTake take[16]; int count; int last; } SfxPool;
void sfx_pool_init(SfxPool *p);
int sfx_pool_load(SfxPool *p, const char *const *paths, int n);
void sfx_pool_free(SfxPool *p);
int sfx_take_play(SfxPool *p, float *out, int max, int rate, float semis, float gain_db, unsigned int which);
int main(void)
{
    const char *paths[3] = { "/tmp/wu/take1.wav", "/tmp/wu/take2.wav", "/tmp/wu/missing.wav" };
    SfxPool p; sfx_pool_init(&p);
    int n = sfx_pool_load(&p, paths, 3);
    printf("loaded %d takes\n", n);
    for (int i = 0; i < p.count; ++i) printf("  %s  %d frames @ %d Hz\n", p.take[i].path, p.take[i].n, p.take[i].rate);
    static float out[44100];
    for (unsigned k = 0; k < 4; ++k) {
        int got = sfx_take_play(&p, out, 44100, 22050, (k & 1) ? 1.5f : -1.0f, -2.0f, k);
        float peak = 0.0f;
        for (int i = 0; i < got; ++i) { float a = fabsf(out[i]); if (a > peak) peak = a; }
        printf("  fire %u -> take %s  %d samples  peak %.3f\n", k, p.take[p.last].path, got, (double)peak);
    }
    sfx_pool_free(&p);
    return 0;
}
