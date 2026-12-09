#include "film_grade.h"
#include <math.h>

#define FG_CH 3 /* RGB stride: channel sums and the gain pass */
#define FG_BYTE_MAX 255.0f /* byte scale in the look pass */

void film_grade_match(uint8_t *rgb, int w, int h, const unsigned char tgt[3])
{
    if (!rgb || w <= 0 || h <= 0 || !tgt) return;
    double sum[3] = { 0, 0, 0 };
    int npx = w * h;
    for (int p = 0; p < npx; ++p) {
        sum[0] += rgb[p * FG_CH];
        sum[1] += rgb[p * FG_CH + 1];
        sum[2] += rgb[p * FG_CH + 2];
    }
    for (int ch = 0; ch < FG_CH; ++ch) {
        double ours = sum[ch] / npx;
        double want = (double)tgt[ch];
        double gain = ours > 1.0 ? want / ours : 1.0;
        if (gain > 3.0) gain = 3.0;
        if (gain < 0.2) gain = 0.2;
        for (int p = 0; p < npx; ++p) {
            double v = (double)rgb[p * FG_CH + ch] * gain;
            rgb[p * FG_CH + ch] = (uint8_t)(v > 255.0 ? 255.0 : (v < 0.0 ? 0.0 : v));
        }
    }
}

void film_grade_look(uint8_t *rgb, int w, int h, float expo_stops, float contrast, float sat)
{
    if (!rgb || w <= 0 || h <= 0) return;
    const float g = (float)pow(2.0, (double)expo_stops);
    /* Expo+contrast are pure functions of the byte value: precompute all 256 (identical float
       expressions/values) instead of re-deriving them for every sample of every pixel. */
    float lut[256];
    for (int b = 0; b < (int)(sizeof(lut) / sizeof(lut[0])); ++b) {
        float v = (float)b / FG_BYTE_MAX * g;
        lut[b] = (v - 0.5f) * (1.0f + contrast) + 0.5f;      /* contrast about mid grey */
    }
    int npx = w * h;
    for (int p = 0; p < npx; ++p) {
        float c[3];
        for (int ch = 0; ch < FG_CH; ++ch)
            c[ch] = lut[rgb[p * FG_CH + ch]];
        float y = 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
        for (int ch = 0; ch < FG_CH; ++ch) {
            float v = y + (c[ch] - y) * (1.0f + sat);       /* saturation about luma, not about each channel */
            v = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
            rgb[p * FG_CH + ch] = (uint8_t)(v * FG_BYTE_MAX + 0.5f);
        }
    }
}
