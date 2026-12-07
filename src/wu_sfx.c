/* wu_sfx.c -- the implementation. See wu_sfx.h for the scope and the design rules. */
#include <math.h>
#include <string.h>
#include "wu_sfx.h"

#define SFX_PI 3.14159265f
#define SFX_COMB_CAP 2048 /* schroeder comb delay-line capacity (samples at design rate) */
#define SFX_AP_CAP   1024 /* allpass delay-line capacity */
float sfx_db_to_gain(float db) { return powf(10.0f, db / 20.0f); }

void sfx_seed_init(SfxSeed *s, unsigned int seed) { s->state = seed ? seed : 0x9e3779b9u; }

float sfx_uniform(SfxSeed *s)
{
    s->state = s->state * 1664525u + 1013904223u;
    return (float)((s->state >> 8) & 0xffffff) / 16777216.0f;
}

float sfx_bipolar(SfxSeed *s) { return sfx_uniform(s) * 2.0f - 1.0f; }

/* A one-pole, used as the cheap stand-in for a filter: this noise is behind a shoe, behind a wall, behind a door. */
typedef struct { float y, a; } OnePole;
static float onepole(OnePole *f, float x) { f->y += (x - f->y) * f->a; return f->y; }

/* A footstep is THREE LAYERS AND A ROOM.
 *   transient -- the sole's slap, 9 ms, carries the timing. Nothing else in the sound may be this fast.
 *   body      -- the heel's thump near 98 Hz, 30/s decay, carries the weight.
 *   texture   -- grit under the sole, 140/s, carries the surface (paving, not ice).
 * `weight` moves energy from slap to thump: a toe-off is all slap, a planted heel is all thump. */
int sfx_footstep(float *out, int max, int rate, float weight, SfxSeed *var)
{
    float semis = sfx_bipolar(var) * SFX_VAR_SEMITONES;
    float gain_db = sfx_bipolar(var) * SFX_VAR_GAIN_DB * 0.5f + SFX_LVL_FOOTSTEP;
    float pitch = powf(2.0f, semis / 12.0f);
    float g = sfx_db_to_gain(gain_db);

    OnePole slap = { 0.0f, 0.50f }, grit = { 0.0f, 0.90f }, hp = { 0.0f, 0.20f };
    float dur = 0.42f;                                  /* body + early tail; the room adds the rest */
    int n = (int)(dur * (float)rate);
    if (n > max) n = max;
    float ph = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        float nz = sfx_bipolar(var);

        float trans = (nz - onepole(&hp, nz)) * expf(-t / (SFX_STEP_TRANSIENT_MS * 0.001f)) * (0.35f + 0.65f * (1.0f - weight));
        float body_ph = ph;
        ph += 2.0f * SFX_PI * SFX_STEP_BODY_HZ * pitch / (float)rate;
        float body = sinf(body_ph) * expf(-t * SFX_STEP_BODY_DECAY) * (0.45f + 0.55f * weight);
        float slapv = onepole(&slap, nz) * expf(-t * SFX_STEP_SLAP_DECAY) * 1.8f;
        float gritv = (nz - onepole(&grit, nz) * 0.5f) * expf(-t * SFX_STEP_GRIT_DECAY) * 0.35f;

        out[i] = (trans * 0.55f + body * 0.85f + slapv * 0.45f + gritv * 0.30f) * g;
    }
    return n;
}

/* Cloth is air, not impact: no transient at all, a swell and a fall, band-limited. */
int sfx_cloth(float *out, int max, int rate, float amount, SfxSeed *var)
{
    float g = sfx_db_to_gain(SFX_LVL_CLOTH + sfx_bipolar(var) * 1.5f);
    OnePole lo = { 0.0f, 0.22f }, hi = { 0.0f, 0.35f };
    int n = (int)(0.28f * (float)rate);
    if (n > max) n = max;
    for (int i = 0; i < n; ++i) {
        float u = (float)i / (float)n;
        float env = sinf(SFX_PI * u);
        float nz = sfx_bipolar(var);
        float band = onepole(&hi, nz) - onepole(&lo, nz);
        out[i] = band * env * env * amount * g * 3.0f;
    }
    return n;
}

/* A bus is a machine and a body: two low oscillators whose 47/71 Hz beat is the diesel lope, over tyre rumble. */
int sfx_bus_idle(float *out, int max, int rate, float level)
{
    OnePole rumble = { 0.0f, 0.05f };
    /* THE BUS WAS TOO BRIGHT. A diesel heard from a kerb is a low machine: the spectrogram of the first mix showed it
       filling the whole band, which is what a noise source does when nothing limits its top end. This output pole is the
       missing limit -- below ~700 Hz the lope survives, above it the hiss is gone. */
    /* ONE POLE WAS NOT ENOUGH. A single pole is -6 dB/octave, so noise still reached the top of the band and the mix's
       second half stayed bright in the spectrogram. A vehicle's body is a low-pass you hear TWICE - through the panels and
       through the air to your ear - so this is two poles, -12 dB/octave, same corner. */
    OnePole shell = { 0.0f, 0.12f }, shell2 = { 0.0f, 0.12f };
    SfxSeed r; sfx_seed_init(&r, 0x13579bdu);
    float g = sfx_db_to_gain(SFX_LVL_BUS) * level;
    float p1 = 0.0f, p2 = 0.0f;
    for (int i = 0; i < max; ++i) {
        p1 += 2.0f * SFX_PI * 47.0f / (float)rate;
        p2 += 2.0f * SFX_PI * 71.0f / (float)rate;
        float eng = sinf(p1) * 0.5f + sinf(p2) * 0.3f + sinf(p1 * 2.0f) * 0.10f;
        float tyres = onepole(&rumble, sfx_bipolar(&r)) * 2.2f;
        out[i] = onepole(&shell2, onepole(&shell, eng + tyres)) * g;
    }
    return max;
}

/* A door is air, then a seal. The hiss runs 340 ms before the thunk by design: a door that thunks on the frame reads
 * as a drum hit, and this one has to read as a bus. */
int sfx_door(float *out, int max, int rate)
{
    OnePole air = { 0.0f, 0.42f };
    SfxSeed r; sfx_seed_init(&r, 0x0badc0deu);
    float g = sfx_db_to_gain(SFX_LVL_DOOR);
    int n = (int)(0.62f * (float)rate);
    if (n > max) n = max;
    float ph = 0.0f;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)rate;
        /* THE AIR WAS THE LAST BROADBAND BLOCK IN THE MIX. Its shape is right - a door leaking air really is bright -
           and its level was not: at 1.5 it outweighed the thunk that tells you the door CLOSED. 0.6 keeps the breath
           audible under the seal instead of over it. */
        float hiss = onepole(&air, sfx_bipolar(&r)) * expf(-t * 3.4f) * 0.6f;
        float thunk = 0.0f;
        if (t > 0.34f) {
            float u = t - 0.34f;
            ph += 2.0f * SFX_PI * 58.0f / (float)rate;
            thunk = sinf(ph) * expf(-u * 24.0f) * 0.9f;
        }
        out[i] = (hiss + thunk) * g;
    }
    return n;
}

/* The street: leaking brown noise with a slow wander. It is the floor of the scene and must never be noticed. */
int sfx_ambience(float *out, int max, int rate, float level)
{
    SfxSeed r; sfx_seed_init(&r, 0x51ee7u);
    float acc = 0.0f, g = sfx_db_to_gain(SFX_LVL_AMBIENCE) * level;
    for (int i = 0; i < max; ++i) {
        acc += sfx_bipolar(&r) * 0.02f;
        acc *= 0.9995f;
        float t = (float)i / (float)rate;
        float wander = 0.72f + 0.28f * sinf(t * 0.31f) * sinf(t * 0.13f + 1.0f);
        out[i] = acc * 6.0f * wander * g;
    }
    return max;
}

/* A Schroeder room: four parallel combs into two series allpasses. Shared by the whole mix, because a space that each
 * sound carries privately is not a place -- and a step with no space at all floats in front of the picture. */
void sfx_space(float *buf, int n, int rate, float wet)
{
    static const int comb_d[4] = { 1116, 1188, 1277, 1356 };
    static const int ap_d[2]   = { 556, 441 };
    static float comb[4][SFX_COMB_CAP];
    static float ap[2][SFX_AP_CAP];
    const float fb = 0.84f, apg = 0.5f;
    float scale = (float)rate / (float)SFX_SAMPLE_RATE;   /* delays are in samples at the design rate */
    for (int i = 0; i < 4; ++i) memset(comb[i], 0, sizeof comb[i]);
    for (int i = 0; i < 2; ++i) memset(ap[i], 0, sizeof ap[i]);

    int idx[4] = { 0, 0, 0, 0 }, apo[2] = { 0, 0 };
    for (int i = 0; i < n; ++i) {
        float x = buf[i];
        float sum = 0.0f;
        for (int c = 0; c < 4; ++c) {
            int d = (int)((float)comb_d[c] * scale); if (d > SFX_COMB_CAP - 1) d = SFX_COMB_CAP - 1;
            float v = comb[c][idx[c]];
            comb[c][idx[c]] = x + v * fb;
            idx[c] = (idx[c] + 1) % d;
            sum += v;
        }
        sum *= 0.25f;
        for (int a = 0; a < 2; ++a) {
            int d = (int)((float)ap_d[a] * scale); if (d > SFX_AP_CAP - 1) d = SFX_AP_CAP - 1;
            float v = ap[a][apo[a]];
            float y = -sum * apg + v;
            ap[a][apo[a]] = sum + v * apg;
            apo[a] = (apo[a] + 1) % d;
            sum = y;
        }
        buf[i] = x * (1.0f - wet) + sum * wet;
    }
}
