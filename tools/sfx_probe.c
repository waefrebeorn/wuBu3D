/* sfx_probe -- a listening test that can be LOOKED at. Writes one world mix.
 * usage: sfx_probe out.wav */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/wu_sfx.h"

#define R SFX_SAMPLE_RATE
#define SECS 6
#define SFXP_BMASK 255 /* little-endian byte mask for the WAV header/sample packing */

/* add one rendered take into the mix at sample `at`, clipped to the mix length */
static void add_take(float *mix, int total, const float *src, int n, int at)
{
    for (int i = 0; i < n && at + i < total; ++i) mix[at + i] += src[i];
}

static void put_wav(const char *path, const float *buf, int n)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { printf("sfx_probe: cannot open %s\n", path); return; }
    int bytes = n * 2, v = 36 + bytes;
    unsigned char h[44] = { 'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0 };
    h[4]=v& SFXP_BMASK; h[5]=(v>>8)& SFXP_BMASK; h[6]=(v>>16)& SFXP_BMASK; h[7]=(v>>24)& SFXP_BMASK;
    h[24]=R& SFXP_BMASK; h[25]=(R>>8)& SFXP_BMASK; h[26]=(R>>16)& SFXP_BMASK; h[27]=(R>>24)& SFXP_BMASK;
    h[28]=R& SFXP_BMASK; h[29]=(R>>8)& SFXP_BMASK; h[30]=(R>>16)& SFXP_BMASK; h[31]=(R>>24)& SFXP_BMASK;
    h[32]=2; h[34]=16; h[36]='d'; h[37]='a'; h[38]='t'; h[39]='a';
    h[40]=bytes& SFXP_BMASK; h[41]=(bytes>>8)& SFXP_BMASK; h[42]=(bytes>>16)& SFXP_BMASK; h[43]=(bytes>>24)& SFXP_BMASK;
    fwrite(h,1,44,fp);
    for (int i = 0; i < n; ++i) {
        float s = buf[i]; if (s > 1.0f) s = 1.0f; if (s < -1.0f) s = -1.0f;
        short p = (short)(s * 32767.0f);
        unsigned char b[2] = { (unsigned char)(p& SFXP_BMASK), (unsigned char)((p>>8)& SFXP_BMASK) };
        fwrite(b,1,2,fp);
    }
    fclose(fp);
    printf("sfx_probe: %s  %d samples  %.2f s\n", path, n, (double)n / (double)R);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/tmp/wu/sfx.wav";
    int total = R * SECS;
    static float mix[R * SECS + R];
    static float tmp[R * 2];
    memset(mix, 0, sizeof(float) * (size_t)total);

    sfx_ambience(mix, total, R, 1.0f);

    /* four footfalls on the walk's cadence, each a separate take: different pitch, different weight, jittered in time */
    SfxSeed var; sfx_seed_init(&var, 4242u);
    for (int k = 0; k < 4; ++k) {
        float weight = (k & 1) ? 0.22f : 0.85f;
        int n = sfx_footstep(tmp, R, R, weight, &var);
        int at = (int)((0.25f + 0.5f * (float)k + sfx_bipolar(&var) * SFX_VAR_TIMING_MS * 0.001f) * (float)R);
        if (at < 0) at = 0;
        add_take(mix, total, tmp, n, at);
    }
    { SfxSeed c; sfx_seed_init(&c, 77u); int n = sfx_cloth(tmp, R, R, 0.6f, &c), at = (int)(2.7f * (float)R);
      add_take(mix, total, tmp, n, at); }
    { static float bus[R * 3]; int nb = sfx_bus_idle(bus, (int)(2.8f * (float)R), R, 0.8f), at = (int)(3.2f * (float)R);
      add_take(mix, total, bus, nb, at); }
    { int n = sfx_door(tmp, R, R), at = (int)(3.9f * (float)R);
      add_take(mix, total, tmp, n, at); }

    sfx_space(mix, total, R, 0.16f);

    /* headroom: one normalisation at the end, so every level constant above means what it says */
    float peak = 1e-6f;
    for (int i = 0; i < total; ++i) { float a = fabsf(mix[i]); if (a > peak) peak = a; }
    float g = 0.89f / peak;
    for (int i = 0; i < total; ++i) mix[i] *= g;

    put_wav(path, mix, total);
    return 0;
}
