/* wu_sfx.c -- THE WORLD MAKES THE SOUND. Not speech: filmsay + piper already speaks the dialogue to wav, and bed_synth
 * already makes the music. What neither of them can do is put a noise where something HAPPENED -- a heel striking paving,
 * cloth moving with a shoulder, a bus settling at a kerb, air leaving a door. Those are events of the 3-D world, and this
 * module turns an event into samples.
 *
 * THE POINT IS THE TRIGGER, NOT THE TIMBRE. A footstep placed by hand on a timeline drifts from the walk the moment the
 * gait changes; a footstep asked for AT CONTACT by the same phase that moves the leg cannot drift, because there is one
 * clock. Every generator here takes (rate, seed) and nothing else, so the caller owns the timing.
 *
 * C11, no allocation, no I/O in the generators.
 */
#include <math.h>
#include <string.h>

typedef struct { unsigned int s; } SfxRng;

static float sfx_noise(SfxRng *r)
{
    r->s = r->s * 1664525u + 1013904223u;
    return ((float)((r->s >> 9) & 0x7fffff) / 4194304.0f) - 1.0f;
}

/* One-pole low-pass, the cheapest way to say "this noise is behind a shoe / a wall / a door". */
typedef struct { float y, a; } SfxLP;
static float sfx_lp(SfxLP *f, float x) { f->y += (x - f->y) * f->a; return f->y; }

/* A FOOTFALL IS THREE THINGS AND NOT A CLICK: the heel's thump (low, short), the sole's slap (mid noise), and the grit
 * under it (a whisper of high noise). `weight` 0..1 scales heel-to-toe: a planted heel is all thump, a toe-off is all slap. */
int wu_sfx_footstep(float *out, int max, int rate, float weight, unsigned int seed)
{
    SfxRng r = { seed ? seed : 0x1234567u };
    SfxLP slap = { 0.0f, 0.55f }, grit = { 0.0f, 0.92f };
    float dur = 0.16f + 0.10f * (1.0f - weight);
    int n = (int)(dur * (float)rate);
    if (n > max) n = max;
    float ph = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        float env = expf(-t * 34.0f);                       /* the thump dies fast */
        float f0 = 96.0f - 26.0f * weight;                   /* heel lower than toe */
        ph += 6.2831853f * f0 / (float)rate;
        float thump = sinf(ph) * env * (0.55f + 0.45f * weight);
        float slap_e = expf(-t * 78.0f) * (1.0f - 0.55f * weight);
        float slapv = sfx_lp(&slap, sfx_noise(&r)) * slap_e * 2.2f;
        float gritv = sfx_lp(&grit, sfx_noise(&r)) * expf(-t * 120.0f) * 0.5f;
        out[i] = thump * 0.8f + slapv * 0.5f + gritv * 0.25f;
    }
    return n;
}

/* CLOTH: no transient at all -- a swell and a fall of band-limited noise, because a shoulder moving is air, not impact. */
int wu_sfx_cloth(float *out, int max, int rate, float amount, unsigned int seed)
{
    SfxRng r = { seed ? seed : 0x2468aceu };
    SfxLP hp = { 0.0f, 0.25f }, lp = { 0.0f, 0.30f };
    int n = (int)(0.22f * (float)rate);
    if (n > max) n = max;
    for (int i = 0; i < n; ++i) {
        float u = (float)i / (float)n;
        float env = sinf(3.14159265f * u);                   /* swell then fall, no attack click */
        float x = sfx_noise(&r);
        float band = sfx_lp(&lp, x) - sfx_lp(&hp, x);        /* crude band-pass: the difference of two poles */
        out[i] = band * env * env * amount * 0.9f;
    }
    return n;
}

/* A BUS IS AN ENGINE AND A BODY: a low buzz that beats against itself, and a floor of rumble from the tyres. */
int wu_sfx_bus_idle(float *out, int max, int rate, float level, unsigned int seed)
{
    SfxRng r = { seed ? seed : 0x13579bdu };
    SfxLP rumble = { 0.0f, 0.06f };
    int n = max;
    float p1 = 0.0f, p2 = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        p1 += 6.2831853f * 47.0f / (float)rate;
        p2 += 6.2831853f * 71.0f / (float)rate;              /* the beat between 47 and 71 Hz is the diesel "lope" */
        float eng = (sinf(p1) * 0.5f + sinf(p2) * 0.3f + sinf(p1 * 2.0f) * 0.12f);
        float tyres = sfx_lp(&rumble, sfx_noise(&r)) * 3.0f;
        out[i] = (eng + tyres) * level;
    }
    return n;
}

/* A DOOR: air first, then the thunk of it sealing. The hiss is longer than the thunk by design -- that is what makes it
 * read as a bus door instead of a drum hit. */
int wu_sfx_door(float *out, int max, int rate, unsigned int seed)
{
    SfxRng r = { seed ? seed : 0x0badc0deu };
    SfxLP air = { 0.0f, 0.45f };
    int n = (int)(0.55f * (float)rate);
    if (n > max) n = max;
    float ph = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        float hiss = sfx_lp(&air, sfx_noise(&r)) * expf(-t * 3.2f) * 1.6f;
        float thunk = 0.0f;
        if (t > 0.34f) {
            float u = t - 0.34f;
            ph += 6.2831853f * 62.0f / (float)rate;
            thunk = sinf(ph) * expf(-u * 26.0f) * 0.7f;
        }
        out[i] = hiss + thunk;
    }
    return n;
}

/* STREET: brown noise (integrated white) with a slow wander, so the bed is never a flat hiss. */
int wu_sfx_ambience(float *out, int max, int rate, float level, unsigned int seed)
{
    SfxRng r = { seed ? seed : 0x51ee7u };
    float acc = 0.0f;
    for (int i = 0; i < max; ++i) {
        acc += sfx_noise(&r) * 0.02f;
        acc *= 0.9995f;                                      /* leak so it cannot wander off */
        float t = (float)i / (float)rate;
        float wander = 0.7f + 0.3f * sinf(t * 0.31f) * sinf(t * 0.13f + 1.0f);
        out[i] = acc * 6.0f * wander * level;
    }
    return max;
}

/* ---------------------------------------------------------------------------------------------------------------
   PROBE: one 6-second mix of the world, so the sound can be LOOKED at -- events must be visible as separate vertical
   marks with their own spectra, not one smear.
   --------------------------------------------------------------------------------------------------------------- */
#ifdef SFX_PROBE
#include <stdio.h>
#include <stdlib.h>

#define R 22050
int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "/tmp/wu/sfx.wav";
    static float mix[R * 6 + R];
    int total = R * 6;
    memset(mix, 0, sizeof(float) * (size_t)total);

    wu_sfx_ambience(mix, total, R, 0.12f, 7u);

    static float tmp[R * 2];
    /* four footfalls on 0.5 s -- the same cadence the walk cycle asks for */
    for (int k = 0; k < 4; ++k) {
        int n = wu_sfx_footstep(tmp, R, R, (k & 1) ? 0.25f : 0.8f, 100u + (unsigned)k);
        int at = (int)((0.25f + 0.5f * (float)k) * (float)R);
        for (int i = 0; i < n && at + i < total; ++i) mix[at + i] += tmp[i] * 0.55f;
    }
    /* a shoulder moving at 2.7 s */
    { int n = wu_sfx_cloth(tmp, R, R, 0.5f, 5u), at = (int)(2.7f * (float)R);
      for (int i = 0; i < n && at + i < total; ++i) mix[at + i] += tmp[i]; }
    /* the bus arriving and sealing its door, from 3.2 s */
    { static float bus[R * 3]; int nb = wu_sfx_bus_idle(bus, (int)(2.6f * (float)R), R, 0.10f, 3u);
      int at = (int)(3.2f * (float)R);
      for (int i = 0; i < nb && at + i < total; ++i) mix[at + i] += bus[i]; }
    { int n = wu_sfx_door(tmp, R, R, 11u), at = (int)(3.9f * (float)R);
      for (int i = 0; i < n && at + i < total; ++i) mix[at + i] += tmp[i] * 0.45f; }

    float peak = 1e-6f;
    for (int i = 0; i < total; ++i) { float a = fabsf(mix[i]); if (a > peak) peak = a; }
    float g = 0.8f / peak;

    FILE *fp = fopen(path, "wb");
    if (!fp) { printf("sfx: cannot open %s\n", path); return 1; }
    int bytes = total * 2, hdr = 44;
    unsigned char h[44] = { 'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0 };
    int v = hdr - 8 + bytes; h[4]=v&255; h[5]=(v>>8)&255; h[6]=(v>>16)&255; h[7]=(v>>24)&255;
    h[24]=R&255; h[25]=(R>>8)&255; h[26]=(R>>16)&255; h[27]=(R>>24)&255;
    h[28]=R&255; h[29]=(R>>8)&255; h[30]=(R>>16)&255; h[31]=(R>>24)&255; h[32]=2; h[34]=16;
    h[36]='d'; h[37]='a'; h[38]='t'; h[39]='a';
    h[40]=bytes&255; h[41]=(bytes>>8)&255; h[42]=(bytes>>16)&255; h[43]=(bytes>>24)&255;
    fwrite(h,1,44,fp);
    for (int i = 0; i < total; ++i) {
        float s = mix[i]*g; if (s>1.f) s=1.f; if (s<-1.f) s=-1.f;
        short p = (short)(s*32767.f);
        unsigned char b[2] = { (unsigned char)(p&255), (unsigned char)((p>>8)&255) };
        fwrite(b,1,2,fp);
    }
    fclose(fp);
    printf("sfx: %s %d samples (%.2f s)\n", path, total, (double)total/(double)R);
    return 0;
}
#endif
