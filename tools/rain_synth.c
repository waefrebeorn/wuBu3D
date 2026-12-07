/* rain_synth.c -- rain under a scene, synthesised in C11.

   THE FILM RAINED IN SILENCE. Measured on the mastered mix: the wet half carried LESS high-frequency energy
   than the dry half (-38.1 dB above 4 kHz against -37.0), i.e. the streaks were drawn and nothing was heard.
   A rain shot without rain sound reads as scratches on the lens, which is exactly what the first pass of this
   looked like.

   What rain sounds like, reduced to what a phone speaker can carry:
     - broadband hiss, roughly pink, band-limited to ~400 Hz .. 5 kHz (below 400 is wind, above 5 k is a hiss
       that a phone speaker cannot reproduce anyway, so spending headroom on it is waste)
     - a slow amplitude wobble, because rain arrives in gusts, not as a steady noise gate
     - sparse droplet transients on top, so it reads as drops hitting surfaces rather than as tape hiss

   Deterministic: an xorshift seeded from the sample index, so a re-render is the same file byte for byte. No
   floats accumulate across the file, so the seed does not drift with length.

   usage: rain_synth out.wav seconds [rms_dbfs]
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#define SR 48000
#define RAIN_TAU   6.28318531  /* 2*pi (double, gust LFOs + droplet tone) */
#define RAIN_TAUF  6.28318531f /* 2*pi (float, filter phase terms) */
#define RAIN_CHMAX 32767.0f    /* int16 full-scale for the WAV write */
static uint32_t xs(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

/* uniform in [-1, 1) */
static float rnd(uint32_t *s) { return (float)(xs(s) >> 8) / 8388608.0f - 1.0f; }

static void put16(FILE *f, int v)
{
    if (v < -32768) v = -32768;
    if (v > 32767) v = 32767;
    unsigned char b[2] = { (unsigned char)(v & 0xff), (unsigned char)((v >> 8) & 0xff) };
    fwrite(b, 1, 2, f);
}

static void put32(FILE *f, uint32_t v)
{
    unsigned char b[4] = { (unsigned char)(v & 0xff), (unsigned char)((v >> 8) & 0xff),
                           (unsigned char)((v >> 16) & 0xff), (unsigned char)((v >> 24) & 0xff) };
    fwrite(b, 1, 4, f);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: rain_synth out.wav seconds [rms_dbfs]\n");
        return 2;
    }
    const char *path = argv[1];
    double secs = atof(argv[2]);
    double target_db = (argc > 3) ? atof(argv[3]) : -26.0;
    if (secs <= 0 || secs > 3600) { fprintf(stderr, "rain_synth: bad length\n"); return 2; }

    long n = (long)(secs * (double)SR + 0.5);
    float *L = (float *)calloc((size_t)n, sizeof(float));
    float *R = (float *)calloc((size_t)n, sizeof(float));
    if (!L || !R) { fprintf(stderr, "rain_synth: out of memory\n"); return 1; }

    /* band-limited noise: one-pole high pass at 400 Hz, two-pole low pass at 5 kHz */
    const float a_hp = 1.0f / (1.0f + RAIN_TAUF * 400.0f / (float)SR);
    const float a_lp = RAIN_TAUF * 5000.0f / (float)SR;
    const float a_lp2 = a_lp / (1.0f + a_lp);
    float hp_l = 0, hp_r = 0, prev_l = 0, prev_r = 0;
    float lp1_l = 0, lp1_r = 0, lp2_l = 0, lp2_r = 0;

    for (long i = 0; i < n; ++i) {
        /* a fresh seed per sample: a single stream would make the file depend on where it was started */
        uint32_t sl = 0x9e3779b9u ^ (uint32_t)(i * 2654435761u);
        uint32_t sr = 0x85ebca6bu ^ (uint32_t)(i * 40503u);
        float wl = rnd(&sl), wr = rnd(&sr);

        hp_l = a_hp * (hp_l + wl - prev_l); prev_l = wl;
        hp_r = a_hp * (hp_r + wr - prev_r); prev_r = wr;
        lp1_l += a_lp2 * (hp_l - lp1_l); lp2_l += a_lp2 * (lp1_l - lp2_l);
        lp1_r += a_lp2 * (hp_r - lp1_r); lp2_r += a_lp2 * (lp1_r - lp2_r);

        double t = (double)i / (double)SR;
        /* gusts: two slow LFOs that never line up, so the bed does not pulse on a beat */
        float gust = 0.80f + 0.14f * (float)sin(RAIN_TAU * 0.071 * t)
                          + 0.06f * (float)sin(RAIN_TAU * 0.173 * t + 1.7);

        L[i] = lp2_l * gust;
        R[i] = lp2_r * gust;
    }

    /* droplets: short decaying transients, deterministic in position and level */
    long step = (long)(0.087 * (double)SR);
    for (long i = step; i < n; i += step) {
        uint32_t s = 0x1234567u ^ (uint32_t)(i / step * 2246822519u);
        float amp = 0.35f + 0.65f * (rnd(&s) * 0.5f + 0.5f);
        long len = (long)(0.035 * (double)SR);
        for (long k = 0; k < len && i + k < n; ++k) {
            float env = expf(-(float)k / (0.009f * (float)SR));
            float tone = (float)sin(RAIN_TAU * 2300.0 * (double)k / (double)SR);
            float v = amp * env * tone * 0.22f;
            L[i + k] += v;
            R[i + k] += (k & 1) ? v * 0.86f : v;
        }
    }

    /* normalise to the requested RMS */
    double sum = 0;
    for (long i = 0; i < n; ++i) sum += (double)L[i] * L[i] + (double)R[i] * R[i];
    double rms = sqrt(sum / (double)(2 * n));
    if (rms < 1e-9) { fprintf(stderr, "rain_synth: silent\n"); return 1; }
    double want = pow(10.0, target_db / 20.0);
    float gain = (float)(want / rms);

    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "rain_synth: cannot write %s\n", path); return 1; }
    uint32_t data_bytes = (uint32_t)(n * 4);
    fwrite("RIFF", 1, 4, f); put32(f, 36 + data_bytes); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 2); put32(f, SR); put32(f, SR * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, data_bytes);
    for (long i = 0; i < n; ++i) {
        float l = L[i] * gain, r = R[i] * gain;
        if (l > 1.0f) l = 1.0f;
        if (l < -1.0f) l = -1.0f;
        if (r > 1.0f) r = 1.0f;
        if (r < -1.0f) r = -1.0f;
        put16(f, (int)lrintf(l * RAIN_CHMAX));
        put16(f, (int)lrintf(r * RAIN_CHMAX));
    }
    fclose(f);
    free(L); free(R);
    printf("rain_synth: %s  %.2f s  %d Hz stereo  %.1f dBFS rms\n", path, (double)n / (double)SR, SR, target_db);
    return 0;
}
