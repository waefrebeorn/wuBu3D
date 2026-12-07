/* wu_space — see wu_space.h. Design reference: waefrebeorn/big-mac (wb_delay.c, wb_reverb.c). */
#include "wu_space.h"

/* Space constants (values unchanged). */
#define SPACE_FB_MAX 0.99f  /* feedback/damping ceiling (stability margin below 1.0) */
#define SPACE_MS2S   0.001f /* milliseconds to seconds for delay lengths */
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- delay */

struct WuDelay {
    float sr;
    int   cap, pos, len;
    float *buf;
    float fb, mix, damp;
    float lp;
};

WuDelay *delay_new(float sr, float max_s)
{
    if (!(sr > 0.0f) || !(max_s > 0.0f)) return NULL;
    WuDelay *d = calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->sr = sr;
    d->cap = (int)(max_s * sr) + 1;
    d->buf = calloc((size_t)d->cap, sizeof(float));
    if (!d->buf) { free(d); return NULL; }
    d->len = (int)(0.300f * sr);
    if (d->len < 1) d->len = 1;
    d->fb = 0.4f;
    d->mix = 0.3f;
    d->damp = 0.0f;              /* no lowpass by default: exact echoes are what a test can hold onto */
    return d;
}

void delay_free(WuDelay *d)
{
    if (!d) return;
    free(d->buf);
    free(d);
}

void delay_set(WuDelay *d, float time_s, float feedback, float mix)
{
    if (!d) return;
    int n = (int)(time_s * d->sr + 0.5f);
    if (n < 1) n = 1;
    if (n > d->cap - 1) n = d->cap - 1;
    d->len = n;
    d->fb = feedback < 0.0f ? 0.0f : (feedback > SPACE_FB_MAX ? SPACE_FB_MAX : feedback);
    d->mix = mix < 0.0f ? 0.0f : (mix > 1.0f ? 1.0f : mix);
}

void delay_set_damp(WuDelay *d, float amt)
{
    if (!d) return;
    d->damp = amt < 0.0f ? 0.0f : (amt > SPACE_FB_MAX ? SPACE_FB_MAX : amt);
}

int delay_samples(const WuDelay *d) { return d ? d->len : 0; }

float delay_next(WuDelay *d, float x)
{
    if (!d) return x;
    int read = d->pos - d->len;
    if (read < 0) read += d->cap;
    float wet = d->buf[read];
    /* the lowpass sits in the FEEDBACK path only, so the first echo is the input unchanged and successive ones get
       darker — which is what a room does, and why the dry signal never gets filtered */
    float fed = wet;
    if (d->damp > 0.0f) {
        d->lp = fed * (1.0f - d->damp) + d->lp * d->damp;
        fed = d->lp;
    }
    d->buf[d->pos] = x + d->fb * fed;
    d->pos++;
    if (d->pos >= d->cap) d->pos = 0;
    return x * (1.0f - d->mix) + wet * d->mix;
}

/* ---------------------------------------------------------------- reverb */

#define VB_MAX 8

struct WuVerb {
    float sr;
    int   n;
    int   len[VB_MAX];
    int   pos[VB_MAX];
    float *buf[VB_MAX];
    float lp[VB_MAX];
    float g;            /* per-pass feedback gain, uniform across lines */
    float damp;
    float mix;
    float decay_s;      /* what was requested */
    int   ap_len[2], ap_pos[2];
    float *ap[2];
};

static void ap_free(WuVerb *v) { for (int i = 0; i < 2; ++i) { free(v->ap[i]); v->ap[i] = NULL; } }

WuVerb *verb_new(float sr, int lines)
{
    if (!(sr > 0.0f)) return NULL;
    if (lines != 4 && lines != 8) lines = 4;
    WuVerb *v = calloc(1, sizeof(*v));
    if (!v) return NULL;
    v->sr = sr;
    v->n = lines;
    /* mutually prime millisecond lengths: two lines sharing a factor ring at the same pitch and the tail turns
       metallic. The 4-line set is big-mac's; the 8-line set adds lengths between them for a denser tail. */
    static const float ms4[4] = { 29.7f, 37.1f, 41.1f, 43.7f };
    static const float ms8[8] = { 23.3f, 29.7f, 33.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f };
    for (int i = 0; i < lines; ++i) {
        float ms = lines == 4 ? ms4[i] : ms8[i];
        v->len[i] = (int)(ms * SPACE_MS2S * sr);
        if (v->len[i] < 1) v->len[i] = 1;
        v->buf[i] = calloc((size_t)v->len[i], sizeof(float));
        if (!v->buf[i]) { for (int j = 0; j < i; ++j) free(v->buf[j]); free(v); return NULL; }
    }
    static const float ap_ms[2] = { 5.0f, 1.7f };
    for (int i = 0; i < 2; ++i) {
        v->ap_len[i] = (int)(ap_ms[i] * SPACE_MS2S * sr);
        if (v->ap_len[i] < 1) v->ap_len[i] = 1;
        v->ap[i] = calloc((size_t)v->ap_len[i], sizeof(float));
        if (!v->ap[i]) { ap_free(v); for (int j = 0; j < lines; ++j) free(v->buf[j]); free(v); return NULL; }
    }
    v->damp = 0.3f;
    v->mix = 0.25f;
    verb_set(v, 1.5f, 0.3f, 0.25f);
    return v;
}

void verb_free(WuVerb *v)
{
    if (!v) return;
    for (int i = 0; i < v->n; ++i) free(v->buf[i]);
    ap_free(v);
    free(v);
}

void verb_set(WuVerb *v, float decay_s, float damping, float mix)
{
    if (!v) return;
    if (decay_s < 0.05f) decay_s = 0.05f;
    if (decay_s > 30.0f) decay_s = 30.0f;
    v->decay_s = decay_s;
    v->damp = damping < 0.0f ? 0.0f : (damping > 0.95f ? 0.95f : damping);
    v->mix = mix < 0.0f ? 0.0f : (mix > 1.0f ? 1.0f : mix);
    /* per-pass gain for the requested RT60, using the mean line length: after t seconds a pass count of t*sr/L_mean
       has happened, and the level is g^passes, so -60 dB at t = decay_s gives g = 10^(-3*L_mean/(sr*decay_s)) */
    double lmean = 0.0;
    for (int i = 0; i < v->n; ++i) lmean += v->len[i];
    lmean /= (double)v->n;
    v->g = (float)pow(10.0, -3.0 * lmean / ((double)v->sr * (double)decay_s));
}

float verb_rt60(const WuVerb *v)
{
    if (!v || !(v->g > 0.0f) || v->g >= 1.0f) return 0.0f;
    double lmean = 0.0;
    for (int i = 0; i < v->n; ++i) lmean += v->len[i];
    lmean /= (double)v->n;
    /* invert the formula above: -60 dB / (20*log10(g)) passes per second, times L_mean/sr seconds per pass */
    return (float)(-3.0 * lmean / ((double)v->sr * log10((double)v->g)));
}

static float allpass(float *buf, int len, int *pos, float x)
{
    const float gp = 0.5f;
    float d = buf[*pos];
    float y = -gp * x + d;
    buf[*pos] = x + gp * y;
    if (++(*pos) >= len) *pos = 0;
    return y;
}

void verb_frame(WuVerb *v, float *l, float *r)
{
    if (!v || !l || !r) return;
    const int n = v->n;
    float x = 0.5f * (*l + *r);
    /* two allpass diffusers before the network: without them the first reflection is a flat slap */
    x = allpass(v->ap[0], v->ap_len[0], &v->ap_pos[0], x);
    x = allpass(v->ap[1], v->ap_len[1], &v->ap_pos[1], x);

    float t[VB_MAX];
    for (int i = 0; i < n; ++i) t[i] = v->buf[i][v->pos[i]];

    /* Householder feedback: y[i] = x[i] - (2/n) * sum(x). Orthogonal, so the network loses energy only through the
       gain, and every line hears every other line — which is the difference between a tail and four echoes. */
    float sum = 0.0f;
    for (int i = 0; i < n; ++i) sum += t[i];
    float k = 2.0f / (float)n;

    float outl = 0.0f, outr = 0.0f;
    for (int i = 0; i < n; ++i) {
        float fb = t[i] - k * sum;
        /* per-line damping inside the loop: high frequencies die before low ones, as in a real room */
        v->lp[i] = fb * (1.0f - v->damp) + v->lp[i] * v->damp;
        float in = x + v->g * v->lp[i];
        v->buf[i][v->pos[i]] = in;
        if (++v->pos[i] >= v->len[i]) v->pos[i] = 0;
        if ((i & 1) == 0) outl += t[i];
        else               outr += t[i];
    }
    float norm = n > 1 ? 1.0f / (float)(n / 2) : 1.0f;
    outl *= norm;
    outr *= norm;
    *l = *l * (1.0f - v->mix) + outl * v->mix;
    *r = *r * (1.0f - v->mix) + outr * v->mix;
}
