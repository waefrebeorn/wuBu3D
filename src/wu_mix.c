/* wu_mix.c -- the track mixer. See wu_mix.h. */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "wu_mix.h"

#define WU_MIX_PI 3.14159265f
#define WM_PAN_LIM 1.0f /* hard pan limit: compare bound and clamp value */

typedef struct {
    float *buf;
    float  gain, pan;
    int    muted, soloed;
    float  peak;
} Track;

struct WuMix {
    Track t[WU_MIX_TRACKS];
    int   n;
    int   any_solo;
};

WuMix *wu_mix_new(int n)
{
    if (n <= 0) return NULL;
    WuMix *m = (WuMix *)calloc(1, sizeof *m);
    if (!m) return NULL;
    m->n = n;
    for (int i = 0; i < WU_MIX_TRACKS; ++i) {
        m->t[i].buf = (float *)calloc((size_t)n, sizeof(float));
        if (!m->t[i].buf) { wu_mix_free(m); return NULL; }
        m->t[i].gain = 1.0f;
        m->t[i].pan = 0.0f;
    }
    return m;
}

void wu_mix_free(WuMix *m)
{
    if (!m) return;
    for (int i = 0; i < WU_MIX_TRACKS; ++i) free(m->t[i].buf);
    free(m);
}

int wu_mix_frames(const WuMix *m) { return m ? m->n : 0; }

static int track_ok(WuMix *m, int t) { return m && t >= 0 && t < WU_MIX_TRACKS; }

void wu_mix_set_gain(WuMix *m, int t, float g) { if (track_ok(m, t)) m->t[t].gain = g < 0.0f ? 0.0f : g; }

void wu_mix_set_pan(WuMix *m, int t, float p)
{
    if (!track_ok(m, t)) return;
    m->t[t].pan = p < -WM_PAN_LIM ? -WM_PAN_LIM : (p > WM_PAN_LIM ? WM_PAN_LIM : p);
}

void wu_mix_set_mute(WuMix *m, int t, int muted) { if (track_ok(m, t)) m->t[t].muted = muted ? 1 : 0; }

void wu_mix_set_solo(WuMix *m, int t, int soloed)
{
    if (!track_ok(m, t)) return;
    m->t[t].soloed = soloed ? 1 : 0;
    m->any_solo = 0;
    for (int i = 0; i < WU_MIX_TRACKS; ++i) if (m->t[i].soloed) m->any_solo = 1;
}

float wu_mix_track_peak(const WuMix *m, int t)
{
    return (m && t >= 0 && t < WU_MIX_TRACKS) ? m->t[t].peak : 0.0f;
}

int wu_mix_put(WuMix *m, int t, const float *src, int n, int at)
{
    if (!track_ok(m, t) || !src || n <= 0) return 0;
    if (at < 0) { src -= at; n += at; at = 0; }
    if (at >= m->n) return 0;
    int avail = m->n - at;
    if (n > avail) n = avail;
    float *dst = m->t[t].buf + at;
    for (int i = 0; i < n; ++i) {
        dst[i] += src[i];
        float a = fabsf(dst[i]);
        if (a > m->t[t].peak) m->t[t].peak = a;
    }
    return n;
}

/* Equal-power pan: panning is not a fade between two copies, it is a rotation of the same energy, so a centre track is
   0.707 in each channel rather than 1.0 and a hard-left track does not get 3 dB louder than a centred one. */
static void pan_gains(float pan, float *gl, float *gr)
{
    float th = (pan + 1.0f) * 0.25f * WU_MIX_PI * 2.0f * 0.5f;   /* 0..pi/2 */
    *gl = cosf(th);
    *gr = sinf(th);
}

float wu_mix_render(WuMix *m, float *left, float *right, float master_gain)
{
    if (!m || !left || !right) return 0.0f;
    memset(left, 0, sizeof(float) * (size_t)m->n);
    memset(right, 0, sizeof(float) * (size_t)m->n);
    for (int t = 0; t < WU_MIX_TRACKS; ++t) {
        const Track *tr = &m->t[t];
        int audible = m->any_solo ? tr->soloed : !tr->muted;
        if (!audible || tr->gain <= 0.0f) continue;
        float gl, gr;
        pan_gains(tr->pan, &gl, &gr);
        for (int i = 0; i < m->n; ++i) {
            left[i]  += tr->buf[i] * tr->gain * gl;
            right[i] += tr->buf[i] * tr->gain * gr;
        }
    }
    float peak = 0.0f;
    for (int i = 0; i < m->n; ++i) {
        left[i]  *= master_gain;
        right[i] *= master_gain;
        float a = fabsf(left[i]); if (a > peak) peak = a;
        a = fabsf(right[i]); if (a > peak) peak = a;
    }
    return peak;
}
