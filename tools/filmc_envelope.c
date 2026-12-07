/* filmc_envelope -- voice-envelope extraction from wav, moved out of filmc.c by the size gate. */
#include "filmc_priv.h"

/* Envelope blocks per second (must match FC_ENV_HZ in filmc.c). */
#define FE_ENV_HZ 60.0

static uint32_t fe_rd16le(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t fe_rd32le(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

float *envelope_from_wav(const char *path, int env_n, int *got)
{
    FILE *fh = fopen(path, "rb");
    if (!fh) return NULL;
    unsigned char hdr[12];
    if (fread(hdr, 1, 12, fh) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) { fclose(fh); return NULL; }
    int ch = 1, bits = 16, rate = 24000;
    long data_off = -1, data_len = 0;
    for (;;) {
        unsigned char ck[8];
        if (fread(ck, 1, 8, fh) != 8) break;
        uint32_t sz = fe_rd32le(ck + 4);
        if (!memcmp(ck, "fmt ", 4)) {
            unsigned char f[16];
            if (fread(f, 1, 16, fh) != 16) break;
            ch = (int)fe_rd16le(f + 2);
            rate = (int)fe_rd32le(f + 4);
            bits = (int)fe_rd16le(f + 14);
            if (sz > 16) fseek(fh, (long)(sz - 16), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4)) {
            data_off = ftell(fh);
            data_len = (long)sz;
            fseek(fh, (long)sz, SEEK_CUR);
        } else {
            fseek(fh, (long)sz + (long)(sz & 1), SEEK_CUR);
        }
    }
    if (data_off < 0 || bits != 16 || ch < 1) {
        fprintf(stderr, "envdbg: refused %s: data_off %ld bits %d ch %d rate %d len %ld\n",
                path, data_off, bits, ch, rate, data_len);
        fclose(fh); return NULL;
    }
    if (getenv("WU_ENVDBG")) fprintf(stderr, "envdbg: %s ok data_off %ld frames %ld ch %d rate %d\n",
                                       path, data_off, data_len / (2 * ch), ch, rate);
    fseek(fh, data_off, SEEK_SET);
    long frames = data_len / (2 * ch);
    short *pcm = xmalloc((size_t)frames * sizeof(short));
    if ((long)fread(pcm, sizeof(short), (size_t)frames * (size_t)ch, fh) < frames * ch) { /* short file: keep what we got */ }
    fclose(fh);

    float *env = xmalloc(sizeof(float) * (size_t)env_n);
    double per = (double)rate / FE_ENV_HZ;               /* samples a 60 Hz block */
    *got = env_n;
    for (int k = 0; k < env_n; ++k) {
        long a = (long)(k * per), b = (long)((k + 1) * per);
        if (b > frames) b = frames;
        double s = 0;
        long n = 0;
        for (long i = a; i < b; ++i) {
            double v = 0;
            for (int c = 0; c < ch; ++c) v += pcm[i * ch + c];
            v /= ch * 32768.0;
            s += v * v;
            n++;
        }
        double rms = n ? sqrt(s / n) : 0.0;
        double e = rms * 3.4;                        /* the same curve the Python builder measured against */
        env[k] = (float)(e > 0.72 ? 0.72 : e);
    }
    free(pcm);
    return env;
}
