/* sfx_sheet.c — the engine designs its own sound effects.

The reference shorts have no music library: every non-voice sound is a synthesised whoosh, tick or thud. This program
builds three of them from wu_dsp (oscillator, ADSR, biquad, limiter) and places them in a room with wu_space (delay,
reverb), then writes a WAV. It exists to prove the chain end to end — the units are tested in the suite, but a test
cannot tell you whether a whoosh sounds like a whoosh.

    make sfx && ./sfx_sheet        ->  /tmp/sfx.wav, 48000 Hz mono, ~2.4 s
*/
#include "../src/wu_dsp.h"
#include "../src/wu_space.h"
#include "../src/wu_audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 48000
#define LEN (SR * 5 / 2)          /* 2.5 s */

static float bed[LEN];

/* A whoosh is filtered noise whose filter moves: the noise gives the air, the sweep gives the motion, and the
   envelope gives it a beginning. Without the sweep it is a hiss; without the envelope it is a tape hiss. */
static void add_whoosh(float at_s, float dur_s, float f0, float f1, float gain)
{
    Osc n; Adsr e; Biquad bp;
    osc_init(&n, SR, 0.0f, 0xC0FFEEu);
    adsr_init(&e, SR);
    adsr_set(&e, dur_s * 0.35f, dur_s * 0.25f, 0.45f, dur_s * 0.40f);
    biquad_init(&bp, SR);
    int start = (int)(at_s * SR), total = (int)(dur_s * SR * 1.6f);
    adsr_on(&e);
    for (int i = 0; i < total; ++i) {
        int idx = start + i;
        if (idx >= LEN) break;
        /* the sweep: a bandpass travelling from f0 to f1 over the body of the sound, recomputed every 256 samples
           because biquad_set is cheap but not free */
        float t = (float)i / (float)total;
        if ((i & 255) == 0) {
            float f = f0 * powf(f1 / f0, t * t);
            biquad_set(&bp, WU_FILT_BP, f, 1.6f);
        }
        float env = adsr_next(&e);
        bed[idx] += biquad_next(&bp, osc_noise(&n)) * env * gain;
    }
}

/* A tick is a short bright click: a square through a highpass, 6 ms, almost no body. */
static void add_tick(float at_s, float freq, float gain)
{
    Osc o; Adsr e; Biquad hp;
    osc_init(&o, SR, freq, 7u);
    adsr_init(&e, SR);
    adsr_set(&e, 0.001f, 0.004f, 0.0f, 0.006f);
    adsr_on(&e);
    biquad_init(&hp, SR);
    biquad_set(&hp, WU_FILT_HP, 1200.0f, 0.9f);
    int start = (int)(at_s * SR);
    for (int i = 0; i < SR / 50; ++i) {
        int idx = start + i;
        if (idx >= LEN) break;
        bed[idx] += biquad_next(&hp, osc_next(&o, WU_WAVE_SQUARE)) * adsr_next(&e) * gain;
    }
}

/* A thud is a low sine that drops in pitch as it decays — the drop is what makes it read as weight rather than a
   beep. Written as a phase accumulator whose increment follows a falling frequency. */
static void add_thud(float at_s, float gain)
{
    Adsr e;
    float phase = 0.0f;
    adsr_init(&e, SR);
    adsr_set(&e, 0.004f, 0.18f, 0.0f, 0.10f);
    adsr_on(&e);
    int start = (int)(at_s * SR);
    for (int i = 0; i < SR / 4; ++i) {
        int idx = start + i;
        if (idx >= LEN) break;
        float t = (float)i / (float)(SR / 4);
        float f = 90.0f - 40.0f * t;
        phase += f / (float)SR;
        if (phase >= 1.0f) phase -= 1.0f;
        bed[idx] += sinf(6.28318531f * phase) * adsr_next(&e) * gain;
    }
}

int main(void)
{
    memset(bed, 0, sizeof bed);
    add_thud(0.25f, 0.9f);
    add_whoosh(0.50f, 0.90f, 300.0f, 4000.0f, 0.55f);
    add_tick(1.72f, 2200.0f, 0.45f);
    add_whoosh(1.80f, 0.35f, 2400.0f, 500.0f, 0.35f);

    /* the room: a 105 ms slap at 30% and a 1.1 s hall at 22%, then a limiter so the sum never clips */
    WuDelay *dl = delay_new((float)SR, 1.0f);
    delay_set(dl, 0.105f, 0.28f, 0.30f);
    delay_set_damp(dl, 0.45f);
    WuVerb *vb = verb_new((float)SR, 8);
    verb_set(vb, 1.10f, 0.35f, 0.22f);
    Limiter lim;
    limiter_init(&lim, (float)SR, 0.92f);

    float peak_in = 0.0f, peak_out = 0.0f;
    for (int i = 0; i < LEN; ++i) {
        if (fabsf(bed[i]) > peak_in) peak_in = fabsf(bed[i]);
        float l = delay_next(dl, bed[i]);
        float r = l;
        verb_frame(vb, &l, &r);
        float mono = 1.8f * 0.5f * (l + r);   /* makeup: the 30%% delay and 22%% hall both cost level, and a bed 12 dB
                                                 down is one nobody hears under dialogue */
        mono = limiter_next(&lim, mono);
        bed[i] = mono;
        if (fabsf(mono) > peak_out) peak_out = fabsf(mono);
    }
    delay_free(dl); verb_free(vb);

    int16_t *pcm = (int16_t *)calloc((size_t)LEN, sizeof(int16_t));
    for (int i = 0; i < LEN; ++i) pcm[i] = audio_to_i16(bed[i]);
    if (!wav_save("/tmp/sfx.wav", pcm, LEN, 1, SR)) { fprintf(stderr, "write failed\n"); free(pcm); return 1; }
    free(pcm);

    printf("sfx: %d frames at %d Hz (%.2f s)\n", LEN, SR, (double)LEN / SR);
    printf("sfx: peak in %.3f, peak out %.3f after delay + hall + limiter\n", (double)peak_in, (double)peak_out);
    printf("sfx: wrote /tmp/sfx.wav\n");
    return 0;
}
