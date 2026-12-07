/* wu_dsp — see wu_dsp.h. Design reference: waefrebeorn/big-mac (Big Mac DAW), reimplemented in this engine's shape. */
#include "wu_dsp.h"

/* DSP constants (values unchanged). */
#define DSP_TAU         6.28318531f
#define DSP_SR_DEFAULT  48000.0f /* fallback sample rate when sr <= 0 is passed */

/* ---------------------------------------------------------------- oscillator */

void osc_init(Osc *o, float sr, float freq, uint32_t seed)
{
    if (!o) return;
    o->sr = sr > 0.0f ? sr : DSP_SR_DEFAULT;
    o->freq = freq;
    o->phase = 0.0f;
    o->rng = seed ? seed : 0x9e3779b9u;      /* never zero: a zero state in an xorshift stays zero forever */
}

void osc_freq(Osc *o, float freq) { if (o) o->freq = freq; }

float osc_noise(Osc *o)
{
    if (!o) return 0.0f;
    /* xorshift32: one multiply-free step, and a 2^-31 scale puts the result in [-1, 1) without a divide */
    uint32_t x = o->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    o->rng = x;
    return (float)((int32_t)x) * (1.0f / 2147483648.0f);
}

float osc_next(Osc *o, int wave)
{
    if (!o) return 0.0f;
    float v;
    switch (wave) {
    case WU_WAVE_SINE:   v = sinf(DSP_TAU * o->phase); break;
    case WU_WAVE_SAW:    v = 2.0f * o->phase - 1.0f; break;
    case WU_WAVE_SQUARE: v = o->phase < 0.5f ? 1.0f : -1.0f; break;
    case WU_WAVE_TRI:    v = o->phase < 0.5f ? (4.0f * o->phase - 1.0f) : (3.0f - 4.0f * o->phase); break;
    default:             v = osc_noise(o); break;
    }
    o->phase += o->freq / o->sr;
    if (o->phase >= 1.0f) o->phase -= 1.0f;
    else if (o->phase < 0.0f) o->phase += 1.0f;
    return v;
}

/* ---------------------------------------------------------------- envelope */

/* One-pole coefficient that reaches ~99% of its target in `seconds`: exp(-5/(t*sr)) per sample. -5 rather than -1
   because a musical attack that is still 37% away after its stated time is not the envelope anybody asked for. */
static float pole_coef(float seconds, float sr)
{
    if (!(seconds > 0.0f) || !(sr > 0.0f)) return 0.0f;
    return expf(-5.0f / (seconds * sr));
}

void adsr_init(Adsr *e, float sr)
{
    if (!e) return;
    e->sr = sr > 0.0f ? sr : DSP_SR_DEFAULT;
    e->a = 0.005f; e->d = 0.10f; e->s = 0.7f; e->r = 0.20f;
    e->level = 0.0f;
    e->target = 0.0f;
    e->coef = 0.0f;
    e->stage = 0;
}

void adsr_set(Adsr *e, float a, float d, float s, float r)
{
    if (!e) return;
    e->a = a < 0.0f ? 0.0f : a;
    e->d = d < 0.0f ? 0.0f : d;
    e->s = s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s);
    e->r = r < 0.0f ? 0.0f : r;
    if (e->stage == 1) e->coef = pole_coef(e->a, e->sr);
    else if (e->stage == 2) e->coef = pole_coef(e->d, e->sr);
    else if (e->stage == 4) e->coef = pole_coef(e->r, e->sr);
}

void adsr_on(Adsr *e)
{
    if (!e) return;
    e->stage = 1;
    e->target = 1.0f;
    e->coef = pole_coef(e->a, e->sr);
}

void adsr_off(Adsr *e)
{
    if (!e) return;
    if (e->stage == 0) return;
    e->stage = 4;
    e->target = 0.0f;
    e->coef = pole_coef(e->r, e->sr);
}

int adsr_stage(const Adsr *e) { return e ? e->stage : 0; }
int adsr_active(const Adsr *e) { return e && e->stage != 0; }

float adsr_next(Adsr *e)
{
    if (!e) return 0.0f;
    if (e->stage == 0) return 0.0f;
    e->level = e->target + (e->level - e->target) * e->coef;
    switch (e->stage) {
    case 1:                                        /* attack: on arrival, go to decay */
        if (e->level >= 0.999f) {
            e->level = 1.0f;
            e->stage = 2;
            e->target = e->s;
            e->coef = pole_coef(e->d, e->sr);
        }
        break;
    case 2:                                        /* decay: settle into sustain */
        if (fabsf(e->level - e->s) < 1e-3f) {
            e->level = e->s;
            e->stage = 3;
            e->target = e->s;
            e->coef = 0.0f;
        }
        break;
    case 3:
        e->level = e->s;
        break;
    case 4:                                        /* release: free the voice when it is inaudible */
        if (e->level <= 1e-4f) {
            e->level = 0.0f;
            e->stage = 0;
        }
        break;
    default:
        break;
    }
    return e->level;
}

/* ---------------------------------------------------------------- biquad */

void biquad_init(Biquad *f, float sr)
{
    if (!f) return;
    f->sr = sr > 0.0f ? sr : DSP_SR_DEFAULT;
    f->b0 = 1.0f; f->b1 = 0.0f; f->b2 = 0.0f; f->a1 = 0.0f; f->a2 = 0.0f;
    f->x1 = f->x2 = f->y1 = f->y2 = 0.0f;
    f->type = WU_FILT_LP;
    f->freq = 1000.0f;
    f->q = 0.7071f;
}

/* RBJ cookbook, normalised so a0 == 1. The formulas are the public ones; what matters here is that the coefficients
   are recomputed only on set, and that the state is NOT cleared — retuning a filter mid-note must not click. */
void biquad_set(Biquad *f, int type, float freq, float q)
{
    if (!f) return;
    float sr = f->sr;
    if (freq < 10.0f) freq = 10.0f;
    if (freq > sr * 0.48f) freq = sr * 0.48f;       /* stay below Nyquist; above it the bilinear warp breaks down */
    if (q < 0.05f) q = 0.05f;
    float w0 = DSP_TAU * freq / sr;
    float cw = cosf(w0), sw = sinf(w0);
    float alpha = sw / (2.0f * q);
    float a0, b0, b1, b2, a1, a2;
    float a1v = -2.0f * cw;   /* shared denominator tap (and notch b1) */
    switch (type) {
    case WU_FILT_HP:
        b0 = (1.0f + cw) * 0.5f; b1 = -(1.0f + cw); b2 = (1.0f + cw) * 0.5f;
        a0 = 1.0f + alpha; a1 = a1v; a2 = 1.0f - alpha;
        break;
    case WU_FILT_BP:
        b0 = alpha; b1 = 0.0f; b2 = -alpha;
        a0 = 1.0f + alpha; a1 = a1v; a2 = 1.0f - alpha;
        break;
    case WU_FILT_NOTCH:
        b0 = 1.0f; b1 = a1v; b2 = 1.0f;
        a0 = 1.0f + alpha; a1 = a1v; a2 = 1.0f - alpha;
        break;
    default:                                        /* lowpass */
        b0 = (1.0f - cw) * 0.5f; b1 = 1.0f - cw; b2 = (1.0f - cw) * 0.5f;
        a0 = 1.0f + alpha; a1 = a1v; a2 = 1.0f - alpha;
        break;
    }
    float inv = 1.0f / a0;
    f->b0 = b0 * inv; f->b1 = b1 * inv; f->b2 = b2 * inv;
    f->a1 = a1 * inv; f->a2 = a2 * inv;
    f->type = type;
    f->freq = freq;
    f->q = q;
}

float biquad_next(Biquad *f, float x)
{
    if (!f) return 0.0f;
    float y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2;
    f->x2 = f->x1; f->x1 = x;
    f->y2 = f->y1; f->y1 = y;
    return y;
}

float biquad_mag_at(const Biquad *f, float hz)
{
    if (!f) return 0.0f;
    /* evaluate H(z) on the unit circle at the bin nearest hz: |b0 + b1 z^-1 + b2 z^-2| / |1 + a1 z^-1 + a2 z^-2| */
    float w = DSP_TAU * hz / f->sr;
    float c1 = cosf(w), s1 = -sinf(w);          /* z^-1 */
    float c2 = cosf(2.0f * w), s2 = -sinf(2.0f * w);
    float nr = f->b0 + f->b1 * c1 + f->b2 * c2;
    float ni = f->b1 * s1 + f->b2 * s2;
    float dr = 1.0f + f->a1 * c1 + f->a2 * c2;
    float di = f->a1 * s1 + f->a2 * s2;
    float num = sqrtf(nr * nr + ni * ni);
    float den = sqrtf(dr * dr + di * di);
    return den > 1e-12f ? num / den : 0.0f;
}

/* ---------------------------------------------------------------- limiter */

void limiter_init(Limiter *l, float sr, float thr)
{
    if (!l) return;
    l->sr = sr > 0.0f ? sr : DSP_SR_DEFAULT;
    l->thr = thr > 0.0f ? (thr > 1.0f ? 1.0f : thr) : 0.9f;
    l->env = 0.0f;
    l->atk_coef = pole_coef(0.0005f, l->sr);      /* half a millisecond: fast enough to catch a transient */
    l->rel_coef = pole_coef(0.150f, l->sr);       /* 150 ms: slow enough not to pump on a bass note */
}

float limiter_gain(const Limiter *l)
{
    if (!l) return 1.0f;
    float peak = l->env > 0.0f ? l->env : 1e-6f;
    return peak > l->thr ? l->thr / peak : 1.0f;
}

float limiter_next(Limiter *l, float x)
{
    if (!l) return 0.0f;
    float peak = fabsf(x);
    /* INSTANT attack, smooth release. The first version used a 0.5 ms attack coefficient and overshot: the follower
       was still below the threshold while the waveform's first peak went through untouched, and a 2.0 sine came out
       at 1.11 against a 0.90 threshold — a limiter that does not limit. Without lookahead the only way to be exact
       is to let the envelope jump to the current peak immediately and smooth only the recovery. That makes the knee
       hard (it is a peak limiter, not a bus compressor) and the release inaudible. A lookahead limiter is a
       different, buffered unit; this one is honest about being the simple one. */
    if (peak > l->env) l->env = peak;
    else l->env = peak + (l->env - peak) * l->rel_coef;
    float g = limiter_gain(l);
    return x * g;
}
