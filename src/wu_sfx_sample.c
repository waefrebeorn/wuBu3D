/* wu_sfx_sample.c -- RECORDED TAKES, PLAYED BY THE ENGINE.
 *
 * WHY THIS EXISTS, plainly: classical procedural audio is documented as lower quality than real samples (ProVE / HiFi-
 * WaveGAN literature; the same papers note that a footstep needs many takes before repetition stops being audible). The
 * engine's job is therefore not to sound like a boot by itself -- it is to decide WHICH take, WHEN, HOW HARD, at what
 * pitch and in what room. That is the part a game engine does better than a sound designer with a timeline.
 *
 * DESIGN RULE: every event has a POOL of takes. A take is chosen per firing, never the same one twice in a row, and is
 * pitch-shifted (+/-2 semitones) and gain-shifted (-3..0 dB) -- the published random-container practice. If a pool is
 * empty the caller falls back to the synthesis in wu_sfx.c, so a film without samples still has sound and a film with
 * samples stops sounding synthetic.
 *
 * C11. No dependencies beyond stdio.
 */
/* strtok_r IS NOT DECLARED BY <string.h> IN STRICT C11. Without a POSIX feature level the compiler meets the name inside
   a statement, decides it is an implicitly declared function returning int, and reports "initialization of char * from
   int makes pointer from integer" - which is exactly how filmsay.c sat failing the build behind a pointer that looked
   fine. Same fix, same reason. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SAMPLE_MAX_TAKES 16
#define SAMPLE_MAX_SECS  4

typedef struct {
    char path[256];
    float *data;      /* mono, design rate */
    int n;
    int rate;
} SfxTake;

typedef struct {
    SfxTake take[SAMPLE_MAX_TAKES];
    int count;
    int last;         /* so a take never repeats back-to-back */
} SfxPool;

/* A 16-bit PCM wav reader, deliberately small: the assets this plays are mono one-shots. Stereo is averaged, 8-bit and
   float wavs are refused rather than mis-read, and a bad file leaves the pool empty so the caller falls back. */
static int wav_read(const char *path, float **out, int *out_n, int *out_rate)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    unsigned char h[12];
    if (fread(h, 1, 12, fp) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(fp); return 0; }
    int channels = 0, bits = 0, rate = 0, ok = 0;
    long data_at = 0, data_len = 0;
    unsigned char c[8];
    while (fread(c, 1, 8, fp) == 8) {
        int len = c[4] | (c[5] << 8) | (c[6] << 16) | (c[7] << 24);
        if (!memcmp(c, "fmt ", 4)) {
            unsigned char f[16];
            if (fread(f, 1, 16, fp) != 16) break;
            channels = f[2] | (f[3] << 8);
            rate = f[4] | (f[5] << 8) | (f[6] << 16) | (f[7] << 24);
            bits = f[14] | (f[15] << 8);
            if (len > 16) fseek(fp, len - 16, SEEK_CUR);
        } else if (!memcmp(c, "data", 4)) {
            data_at = ftell(fp); data_len = len; ok = 1; break;
        } else {
            fseek(fp, len + (len & 1), SEEK_CUR);
        }
    }
    if (!ok || bits != 16 || channels < 1 || rate <= 0) { fclose(fp); return 0; }
    long frames = data_len / (2 * channels);
    if (frames > (long)(SAMPLE_MAX_SECS * rate)) frames = (long)(SAMPLE_MAX_SECS * rate);
    float *buf = (float *)malloc(sizeof(float) * (size_t)frames);
    if (!buf) { fclose(fp); return 0; }
    fseek(fp, data_at, SEEK_SET);
    unsigned char *raw = (unsigned char *)malloc((size_t)data_len);
    if (!raw) { free(buf); fclose(fp); return 0; }
    size_t got = fread(raw, 1, (size_t)data_len, fp);
    fclose(fp);
    long have = (long)(got / (size_t)(2 * channels));
    if (have < frames) frames = have;
    for (long i = 0; i < frames; ++i) {
        int acc = 0;
        for (int ch = 0; ch < channels; ++ch) {
            const unsigned char *p = raw + ((i * channels + ch) * 2);
            acc += (short)(p[0] | (p[1] << 8));
        }
        buf[i] = (float)acc / (32768.0f * (float)channels);
    }
    free(raw);
    *out = buf; *out_n = (int)frames; *out_rate = rate;
    return 1;
}

void sfx_pool_init(SfxPool *p) { memset(p, 0, sizeof *p); p->last = -1; }

/* Load every wav named in `paths` (up to SAMPLE_MAX_TAKES). Returns how many loaded; a bad path is skipped and counted
   only by the caller's own list, because a missing take is a normal state, not an error. */
int sfx_pool_load(SfxPool *p, const char *const *paths, int n)
{
    for (int i = 0; i < n && p->count < SAMPLE_MAX_TAKES; ++i) {
        float *d = NULL; int nn = 0, r = 0;
        if (!wav_read(paths[i], &d, &nn, &r) || nn <= 0) continue;
        SfxTake *t = &p->take[p->count];
        snprintf(t->path, sizeof t->path, "%s", paths[i]);
        t->data = d; t->n = nn; t->rate = r;
        ++p->count;
    }
    return p->count;
}

/* Load a pool by NAME out of a manifest, so which takes exist is a property of the asset folder and not of the build.
   Format, one pool per line:  <pool-name> <path> <path> ...   Anything after '#' is a comment. */
int sfx_pool_load_manifest(SfxPool *p, const char *manifest, const char *pool)
{
    FILE *fp = fopen(manifest, "r");
    if (!fp) return 0;
    char line[2048];
    int loaded = 0;
    while (fgets(line, sizeof line, fp)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char *save = NULL;
        char *name = strtok_r(line, " \t\r\n", &save);
        if (!name || strcmp(name, pool)) continue;
        const char *paths[SAMPLE_MAX_TAKES];
        int n = 0;
        char *tok;
        while ((tok = strtok_r(NULL, " \t\r\n", &save)) && n < SAMPLE_MAX_TAKES) paths[n++] = tok;
        loaded = sfx_pool_load(p, paths, n);
        break;
    }
    fclose(fp);
    return loaded;
}

void sfx_pool_free(SfxPool *p)
{
    for (int i = 0; i < p->count; ++i) free(p->take[i].data);
    memset(p, 0, sizeof *p); p->last = -1;
}

/* Play one take into `out` at `rate`, pitch-shifted by `semis` and scaled by `gain_db`. Linear interpolation is enough:
   the shift is a couple of semitones, never a formant change, and the take is a transient that lasts milliseconds. */
int sfx_take_play(SfxPool *p, float *out, int max, int rate, float semis, float gain_db, unsigned int which)
{
    if (p->count <= 0) return 0;
    int idx = (int)(which % (unsigned int)p->count);
    if (idx == p->last && p->count > 1) idx = (idx + 1) % p->count;   /* never the same take twice running */
    p->last = idx;
    const SfxTake *t = &p->take[idx];
    float ratio = powf(2.0f, semis / 12.0f) * ((float)t->rate / (float)rate);
    float g = powf(10.0f, gain_db / 20.0f);
    int n = (int)((float)t->n / ratio);
    if (n > max) n = max;
    for (int i = 0; i < n; ++i) {
        float pos = (float)i * ratio;
        int i0 = (int)pos;
        int i1 = i0 + 1 < t->n ? i0 + 1 : t->n - 1;
        float f = pos - (float)i0;
        out[i] = (t->data[i0] * (1.0f - f) + t->data[i1] * f) * g;
    }
    return n;
}
