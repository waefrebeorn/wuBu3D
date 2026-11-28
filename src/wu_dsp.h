/* wu_dsp — the small set of signal primitives a film needs to make its own sound.

`wu_audio` can place a WAV on a timeline and mix it; it cannot make one. Everything in the reference films that is
not a voice or a music bed is synthesised: the whoosh of a door, the tick of a counter, the thud of an impact. Those
are three primitives — a noise or tone source, a filter to shape it, and a volume envelope — plus a limiter so a
synthesised hit does not clip the mix.

**Design taken from `waefrebeorn/big-mac`** (the Big Mac DAW: sample-accurate C11 audio, its `wb_osc` / `wb_env` /
`wb_biquad` units and its docs). This is a reimplementation in this engine's shape, not a copy: value structs instead
of engine-owned state, no SSE intrinsics, no plugin ABI, and every number below is asserted here rather than assumed.
What is deliberately NOT taken: the transport, the session model, the lock-free command queue and the plugin ABI —
those are a DAW's concerns, and this engine needs a soundtrack, not a sequencer.

Every unit is a value the caller owns:
  * `Osc`  — phase accumulator, five waveforms, white noise from a PCG-style hash (seeded, so a re-render is identical)
  * `Adsr` — attack/decay/sustain/release with a stage machine; attack and decay are one-pole toward their target, so
    there is no click at a stage change, and the release can be interrupted by a new note-on
  * `Biquad` — RBJ lowpass/highpass/bandpass/notch, coefficients recomputed on `biquad_set`
  * `Limiter` — peak-following gain reduction with separate attack and release

Nothing allocates, nothing knows what a Frame is, and the only include is math.h plus stdint.h for the RNG.
*/
#ifndef WU_WU_DSP_H
#define WU_WU_DSP_H

#include <math.h>
#include <stdint.h>

/* waveform ids, stable because they are stored in project data */
#define WU_WAVE_SINE 0
#define WU_WAVE_SAW 1
#define WU_WAVE_SQUARE 2
#define WU_WAVE_TRI 3
#define WU_WAVE_NOISE 4

#define WU_FILT_LP 0
#define WU_FILT_HP 1
#define WU_FILT_BP 2
#define WU_FILT_NOTCH 3

typedef struct {
    float sr;
    float freq;
    float phase;     /* 0..1 */
    uint32_t rng;    /* seeded, so noise is reproducible */
} Osc;

void  osc_init(Osc *o, float sr, float freq, uint32_t seed);
void  osc_freq(Osc *o, float freq);
float osc_next(Osc *o, int wave);
/* One sample of white noise in [-1, 1] from the same generator, for callers that want noise without an Osc. */
float osc_noise(Osc *o);

typedef struct {
    float sr;
    float a, d, s, r;    /* seconds, seconds, level 0..1, seconds */
    float level;
    float target;        /* what the one-pole is heading for in the current stage */
    float coef;          /* one-pole coefficient for the current stage */
    int stage;           /* 0 idle, 1 attack, 2 decay, 3 sustain, 4 release */
} Adsr;

void  adsr_init(Adsr *e, float sr);
void  adsr_set(Adsr *e, float a, float d, float s, float r);
void  adsr_on(Adsr *e);          /* restart at the current level: no click if it is already sounding */
void  adsr_off(Adsr *e);
float adsr_next(Adsr *e);        /* the envelope value for this sample, 0..1 */
int   adsr_stage(const Adsr *e);
int   adsr_active(const Adsr *e);/* 0 once a release has finished, so a voice can be freed */

typedef struct {
    float sr;
    float b0, b1, b2, a1, a2;
    float x1, x2, y1, y2;
    int type;
    float freq, q;
} Biquad;

void  biquad_init(Biquad *f, float sr);
void  biquad_set(Biquad *f, int type, float freq, float q);
float biquad_next(Biquad *f, float x);
/* Magnitude response at `hz`, computed from the coefficients — so a filter can be asserted, not just listened to. */
float biquad_mag_at(const Biquad *f, float hz);

/* Instant attack, smooth release, NO lookahead: the output cannot exceed `thr` on any sample, at the cost of a hard
   knee on transients. A lookahead limiter needs a delay buffer and is a different unit. */
typedef struct {
    float sr;
    float thr;           /* the level the output is held under (0..1) */
    float env;           /* follower */
    float atk_coef, rel_coef;
} Limiter;

void  limiter_init(Limiter *l, float sr, float thr);
float limiter_next(Limiter *l, float x);
/* Current gain reduction, 1.0 = none. Useful in a test and in a mix report. */
float limiter_gain(const Limiter *l);

#endif /* WU_WU_DSP_H */
