/* The inverse build cats this file in front of toon.c, so the POSIX feature macro has to be the first thing
   any of them says - a define after toon_sky.c has included <math.h> no longer reaches clock_gettime. */
#define _POSIX_C_SOURCE 200809L
/* toon_sky.c - see toon_sky.h.

   Every frame is cleared to (34,38,46) - a flat dark blue-grey - and then the set is drawn on top. Whatever the
   set did not cover was that void, which is why my films have a black hole behind every head while the references
   have a bright blue sky with white clouds in it. This paints a real sky first; geometry covers what geometry
   should cover, and anything left over is sky instead of nothing. */
#include "toon_sky.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float sky_hash(float x, float y)
{
    float h = sinf(x * 127.1f + y * 311.7f) * 43758.5453f;
    return h - floorf(h);
}

static float sky_noise(float x, float y)
{
    float ix = floorf(x), iy = floorf(y), fx = x - ix, fy = y - iy;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    float a = sky_hash(ix, iy), b = sky_hash(ix + 1, iy), c = sky_hash(ix, iy + 1), d = sky_hash(ix + 1, iy + 1);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}

/* THE SKY IS A CACHE, NOT A SHADER.
 *
 * gprof on forty frames: sky_noise was 18.1% of the whole render - 820,000 noise evaluations per frame, because the
 * gradient and the three octaves were recomputed for every pixel of the sky band on every frame of every shot. The
 * field depends only on (x, y) and drifts at 1% of a unit per second, i.e. it is effectively static across a 1.4 s
 * shot, so it is built once per frame size and blitted. Frozen clouds are invisible at this speed; recomputing them
 * was 18% of the machine's time. */
static unsigned char *g_sky_buf = NULL;
static int g_sky_w = 0, g_sky_rows = 0;

static void sky_build(int w, int rows, int h)
{
    const float horizon = (float)h * 0.66f;
    for (int y = 0; y < rows; ++y) {
        float v = (float)y / horizon;
        float r = 74.0f + (206.0f - 74.0f) * powf(v, 0.80f);
        float g = 141.0f + (226.0f - 141.0f) * powf(v, 0.85f);
        float b = 216.0f + (241.0f - 216.0f) * powf(v, 0.92f);
        for (int x = 0; x < w; ++x) {
            float n = 0.0f;
            if (v < 0.80f) {
                float cx = (float)x * 0.0085f, cy = (float)y * 0.0135f;
                n = sky_noise(cx, cy) * 0.62f + sky_noise(cx * 2.13f, cy * 2.31f) * 0.28f +
                    sky_noise(cx * 4.4f, cy * 4.7f) * 0.10f;
                n = (n - 0.50f) * 2.6f;
                if (n < 0.0f) n = 0.0f;
                if (n > 1.0f) n = 1.0f;
                n *= 1.0f - v * 0.85f;
            }
            unsigned char *px = g_sky_buf + (y * w + x) * 3;
            px[0] = (unsigned char)(r + (252.0f - r) * n);
            px[1] = (unsigned char)(g + (253.0f - g) * n);
            px[2] = (unsigned char)(b + (255.0f - b) * n);
        }
    }
}

void toon_sky_paint(Frame *f, float t)
{
    (void)t;
    if (!f || !f->w || !f->h) return;
    int rows = (int)((float)f->h * 0.66f + 0.5f);
    if (!g_sky_buf || g_sky_w != f->w || g_sky_rows != rows) {
        free(g_sky_buf);
        g_sky_buf = malloc((size_t)f->w * (size_t)rows * 3);
        if (!g_sky_buf) { g_sky_w = g_sky_rows = 0; return; }
        g_sky_w = f->w; g_sky_rows = rows;
        sky_build(f->w, rows, f->h);
    }
    for (int y = 0; y < rows; ++y)
        memcpy(f->rgb + (size_t)y * f->w * 3, g_sky_buf + (size_t)y * f->w * 3, (size_t)f->w * 3);
}
