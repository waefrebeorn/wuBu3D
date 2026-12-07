/* wu_shutter — see wu_shutter.h. */
#include "wu_shutter.h"
#include <math.h>

#define WS_FULL_DEG 360.0f /* full circle: both angle-to-fraction conversions */

int shutter_samples(float angle_deg, int max)
{
    if (max < 1) return 1;
    if (!(angle_deg > 0.0f)) return 1;                 /* a closed shutter is one sample, not zero */
    float frac = angle_deg / WS_FULL_DEG;                   /* 180° = half the frame interval */
    if (frac > 1.0f) frac = 1.0f;                     /* >360° is not a shutter, it is a rolling average */
    int n = (int)(frac * (float)max + 0.5f);
    if (n < 1) n = 1;
    if (n > max) n = max;
    return n;
}

float shutter_time(float t, float fps, float angle_deg, int s, int n)
{
    if (n < 1) n = 1;
    if (s < 0) s = 0;
    if (s >= n) s = n - 1;
    if (!(fps > 0.0f)) return t;
    float frame_s = 1.0f / fps;
    float frac = angle_deg / WS_FULL_DEG;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    float interval = frame_s * frac;
    /* centred: sample s sits at t - interval/2 + (s + 0.5) * interval/n */
    return t - 0.5f * interval + ((float)s + 0.5f) * interval / (float)n;
}

void shutter_clear(double *acc, int npx3)
{
    if (!acc) return;
    for (int i = 0; i < npx3; ++i) acc[i] = 0.0;
}

void shutter_add(double *acc, const uint8_t *rgb, int npx3)
{
    if (!acc || !rgb) return;
    for (int i = 0; i < npx3; ++i) acc[i] += (double)rgb[i];
}

void shutter_resolve(const double *acc, int samples, uint8_t *out, int npx3)
{
    if (!acc || !out) return;
    if (samples < 1) samples = 1;
    const double inv = 1.0 / (double)samples;
    for (int i = 0; i < npx3; ++i) {
        double v = acc[i] * inv + 0.5;                 /* round, don't truncate: n copies of v must return v */
        if (v < 0.0) v = 0.0;
        if (v > 255.0) v = 255.0;
        out[i] = (uint8_t)v;
    }
}
