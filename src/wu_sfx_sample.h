/* wu_sfx_sample.h -- recorded takes, played by the engine. See wu_sfx_sample.c for why this exists at all. */
#ifndef WU_SFX_SAMPLE_H
#define WU_SFX_SAMPLE_H

#define SAMPLE_MAX_TAKES 16
#define SAMPLE_MAX_SECS  4

typedef struct {
    char  path[256];
    float *data;      /* mono, at the source rate */
    int   n;
    int   rate;
} SfxTake;

typedef struct {
    SfxTake take[SAMPLE_MAX_TAKES];
    int     count;
    int     last;     /* never repeat the same take back-to-back */
} SfxPool;

void sfx_pool_init(SfxPool *p);
int  sfx_pool_load(SfxPool *p, const char *const *paths, int n);
int  sfx_pool_load_manifest(SfxPool *p, const char *manifest, const char *pool);
void sfx_pool_free(SfxPool *p);
int  sfx_take_play(SfxPool *p, float *out, int max, int rate, float semis, float gain_db, unsigned int which);

#endif
