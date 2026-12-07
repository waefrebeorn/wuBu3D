/* wu_proc implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_proc.h"

/* Byte full scale for the hash-field normaliser and normal pack (value unchanged). */
#define PROC_B255 255.0f

static uint32_t hsh(int x, int y, uint32_t seed)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
    return h;
}

/* the wrap: a coordinate outside [0,period) folds back onto the same lattice corner, so the field is
   seamless by construction rather than by fading the edges */
static int wrapi(int v, int period)
{
    if (period <= 0) return v;
    v %= period;
    return v < 0 ? v + period : v;
}

static float lattice(int x, int y, int period, uint32_t seed)
{
    return (float)(hsh(wrapi(x, period), wrapi(y, period), seed) & 0xFFFF) / 65535.0f;
}

static float smooth(float t) { return t * t * (3.0f - 2.0f * t); }

static float value_noise(float fx, float fy, int period, uint32_t seed)
{
    int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
    float tx = smooth(fx - (float)x0), ty = smooth(fy - (float)y0);
    float a = lattice(x0, y0, period, seed), b = lattice(x0 + 1, y0, period, seed);
    float c = lattice(x0, y0 + 1, period, seed), d = lattice(x0 + 1, y0 + 1, period, seed);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

int proc_fbm(float *out, int w, int h, int period, int octaves, float gain, uint32_t seed)
{
    if (!out || w < 1 || h < 1 || period < 1) return -1;
    if (octaves < 1) octaves = 1;
    if (octaves > 8) octaves = 8;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float u = (float)x / (float)w, v = (float)y / (float)h;
            float sum = 0.0f, amp = 1.0f, norm = 0.0f;
            int p = period;
            for (int o = 0; o < octaves; ++o) {
                sum += value_noise(u * (float)p, v * (float)p, p, seed + (uint32_t)o * 101u) * amp;
                norm += amp;
                amp *= (gain > 0.0f && gain < 1.0f) ? gain : 0.5f;
                p *= 2;
            }
            out[y * w + x] = norm > 0.0f ? clampf(sum / norm, 0.0f, 1.0f) : 0.0f;
        }
    return 0;
}

int proc_voronoi(float *out, int w, int h, int cells, uint32_t seed)
{
    if (!out || w < 1 || h < 1 || cells < 1) return -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float u = (float)x / (float)w * (float)cells;
            float v = (float)y / (float)h * (float)cells;
            int cx = (int)floorf(u), cy = (int)floorf(v);
            float best = 1e30f;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    int gx = cx + dx, gy = cy + dy;
                    /* jitter per cell, wrapped so the field tiles */
                    uint32_t hv = hsh(wrapi(gx, cells), wrapi(gy, cells), seed);
                    float jx = (float)((hv >> 8) & 0xFF) / PROC_B255;
                    float jy = (float)((hv >> 16) & 0xFF) / PROC_B255;
                    float px = (float)gx + jx, py = (float)gy + jy;
                    float d = (px - u) * (px - u) + (py - v) * (py - v);
                    if (d < best) best = d;
                }
            out[y * w + x] = clampf(sqrtf(best), 0.0f, 1.0f);
        }
    return 0;
}

int proc_height_to_normal(const float *hmap, uint8_t *out, int w, int h, float strength)
{
    if (!hmap || !out || w < 1 || h < 1) return -1;
    float s = strength > 0.0f ? strength : 1.0f;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int xm = x > 0 ? x - 1 : 0, xp = x + 1 < w ? x + 1 : w - 1;
            int ym = y > 0 ? y - 1 : 0, yp = y + 1 < h ? y + 1 : h - 1;
            float dx = (hmap[y * w + xp] - hmap[y * w + xm]) * s;
            float dy = (hmap[yp * w + x] - hmap[ym * w + x]) * s;
            V3 n = vnorm(v3(-dx, -dy, 1.0f / (float)(w > h ? w : h)));
            int i = (y * w + x) * 3;
            float nc[3] = {n.x, n.y, n.z};
            for (int c = 0; c < 3; ++c)
                out[i + c] = (uint8_t)(clampf(nc[c] * 0.5f + 0.5f, 0.0f, 1.0f) * PROC_B255 + 0.5f);
        }
    return 0;
}
