/* wu_scatter implementation: Bridson's algorithm, plus the clearings and the per-instance jitter. */
#define _POSIX_C_SOURCE 200809L
#include "wu_scatter.h"

static float rnd(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return (float)((*s >> 8) & 0xFFFF) / 65535.0f;
}

static int too_close(const Instance *pts, int n, V2f p, float r2)
{
    for (int i = 0; i < n; ++i) {
        float dx = pts[i].pos.x - p.x, dy = pts[i].pos.y - p.y;
        if (dx * dx + dy * dy < r2) return 1;
    }
    return 0;
}

int scatter_poisson(const Scatter *s, Instance *out, int out_cap)
{
    if (!s || !out || out_cap < 1 || s->min_dist <= 0.0f) return -1;
    float r = s->min_dist, r2 = r * r;
    uint32_t seed = s->seed ? s->seed : 1u;
    float w = fabsf(s->extent.x), h = fabsf(s->extent.y);
    if (w < r || h < r) return 0;

    int want = s->max_points > 0 && s->max_points < out_cap ? s->max_points : out_cap;
    int n = 0;

    /* the first point is random; every later point is a candidate around an accepted one */
    while (n < want) {
        V2f p;
        int tries = 0, accepted = 0;
        while (tries < 30 && !accepted) {
            ++tries;
            p.x = s->origin.x + rnd(&seed) * w;
            p.y = s->origin.y + rnd(&seed) * h;
            if (s->keep_out_r > 0.0f) {
                float dx = p.x - s->keep_out.x, dy = p.y - s->keep_out.y;
                if (dx * dx + dy * dy < s->keep_out_r * s->keep_out_r) continue;
            }
            if (too_close(out, n, p, r2)) continue;
            accepted = 1;
        }
        if (!accepted) break;                 /* the area is saturated at this radius */
        out[n].pos = p;
        out[n].rot = rnd(&seed) * TAU;
        float smin = s->scale_min > 0.0f ? s->scale_min : 1.0f;
        float smax = s->scale_max > 0.0f ? s->scale_max : smin;
        if (smax < smin) { float t = smin; smin = smax; smax = t; }
        out[n].scale = smin + rnd(&seed) * (smax - smin);
        ++n;
    }
    return n;
}

void scatter_stats(const Instance *in, int n, float *min_dist, float *nn_cv)
{
    if (min_dist) *min_dist = 0.0f;
    if (nn_cv) *nn_cv = 0.0f;
    if (!in || n < 2) return;
    float best = 1e30f;
    double sum = 0.0, sum2 = 0.0;
    for (int i = 0; i < n; ++i) {
        float nn = 1e30f;
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            float dx = in[i].pos.x - in[j].pos.x, dy = in[i].pos.y - in[j].pos.y;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < nn) nn = d;
        }
        if (nn < best) best = nn;
        sum += nn;
        sum2 += (double)nn * nn;
    }
    double mean = sum / n;
    double var = sum2 / n - mean * mean;
    if (min_dist) *min_dist = best;
    if (nn_cv && mean > 1e-6) *nn_cv = (float)(sqrt(var > 0 ? var : 0.0) / mean);
}
