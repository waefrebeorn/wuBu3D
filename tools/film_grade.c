#include "film_grade.h"

void film_grade_match(uint8_t *rgb, int w, int h, const unsigned char tgt[3])
{
    if (!rgb || w <= 0 || h <= 0 || !tgt) return;
    double sum[3] = { 0, 0, 0 };
    int npx = w * h;
    for (int p = 0; p < npx; ++p) {
        sum[0] += rgb[p * 3];
        sum[1] += rgb[p * 3 + 1];
        sum[2] += rgb[p * 3 + 2];
    }
    for (int ch = 0; ch < 3; ++ch) {
        double ours = sum[ch] / npx;
        double want = (double)tgt[ch];
        double gain = ours > 1.0 ? want / ours : 1.0;
        if (gain > 3.0) gain = 3.0;
        if (gain < 0.2) gain = 0.2;
        for (int p = 0; p < npx; ++p) {
            double v = (double)rgb[p * 3 + ch] * gain;
            rgb[p * 3 + ch] = (uint8_t)(v > 255.0 ? 255.0 : (v < 0.0 ? 0.0 : v));
        }
    }
}
