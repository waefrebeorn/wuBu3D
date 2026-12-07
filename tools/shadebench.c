/* shadebench — is the per-pixel cost the shader, or the G-buffer reads around it?

`tilebench --decompose` measured a 540x960 frame at 400 nodes as 12.21 ms of rasterising and 77.75 ms of shading —
150 ns per pixel, about 600 cycles, for two lights, one shadow lookup and two fog lookups. That is roughly ten times
what the arithmetic suggests, so the question is whether the time is in `shade_pixel` itself or in the four G-buffer
streams `shade_pass` walks to feed it.

This calls `shade_pixel` directly, with no G-buffer and no rasteriser, on the same number of pixels. If it accounts for
most of the 77.75 ms, the cost is arithmetic and item 11's cache hypothesis is wrong. Inputs vary per pixel so the
compiler cannot hoist the call out of the loop.
*/
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>

/* Bench frame dims (values unchanged): default pixel count and camera agree. */
#define SHBENCH_W 540
#define SHBENCH_H 960
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../src/wu_shade.h"
#include "../src/wu_render.h"
#include "../src/wu_math.h"

int g_pass = 0, g_fail = 0;

/* PROCESS CPU time, not wall. This container is throttled to a fifth of a core (a busy loop measures cpu/wall 0.20),
   so a wall-clock reading here samples the throttle window: this tool reported 174 ns/px, then 149 ns/px with every
   light off, then 24 ns/px for the same build — the "149 ns floor" that item 11 was written around was the neighbours.
   CPU time bills only the cycles the process was given. tools/shadeab.c carries the full argument. */
static double ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

int main(int argc, char **argv)
{
    int n = SHBENCH_W * SHBENCH_H, reps = 5, fog = 1, lights = 2;
    float radius = 0.0f;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--n=", 4)) n = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--reps=", 7)) reps = atoi(argv[i] + 7);
        if (!strncmp(argv[i], "--radius=", 9)) radius = (float)atof(argv[i] + 9);
        if (!strncmp(argv[i], "--fog=", 6)) fog = atoi(argv[i] + 6);
        if (!strncmp(argv[i], "--lights=", 9)) lights = atoi(argv[i] + 9);
    }

    Frame f;
    if (!frame_alloc(&f, 16, 16, 1)) return 1;
    f.fogd = fog ? 0.02f : 0.0f;
    f.fogh = 0.08f;
    f.fogc = v3(0.42f, 0.48f, 0.58f);
    f.shadow_radius = radius;
    /* two lights, exactly the film's rig */
    f.lights[0] = v3(-4.0f, 9.0f, -1.0f); f.lint[0] = 45.0f; f.lcol[0] = v3(1.0f, 0.96f, 0.90f);
    f.lights[1] = v3(6.0f, 4.0f, -4.0f);  f.lint[1] = lights >= 2 ? 15.0f : 0.0f; f.lcol[1] = v3(0.62f, 0.70f, 1.0f);
    if (lights < 1) f.lint[0] = 0.0f;
    Cam cam = cam_make(v3(0.2f, 2.4f, 4.0f), v3(0.0f, 0.9f, -4.0f), 44.0f, SHBENCH_W, SHBENCH_H);
    uint8_t col[3] = { 190, 150, 110 };

    double best = 1e9;
    double sink = 0.0;                     /* stops the loop being optimised away */
    for (int r = 0; r < reps; ++r) {
        double a = ms();
        float acc = 0.0f;
        for (int i = 0; i < n; ++i) {
            /* vary position and normal so nothing is loop-invariant */
            float t = (float)i / (float)n;
            V3 wp = v3(0.2f * t, 0.4f + 0.6f * t, -1.0f - 6.0f * t);
            V3 nr = v3(0.3f, 1.0f, 0.2f * t);
            nr = vmul(nr, 1.0f / sqrtf(vdot(nr, nr) + 1e-9f));
            float o[3];
            shade_pixel(&f, &cam, wp, nr, col, 4.0f + 8.0f * t, o);
            acc += o[0] + o[1] + o[2];
        }
        double b = ms();
        sink += (double)acc;
        if (b - a < best) best = b - a;
    }

    printf("shadebench: %d px, radius %.2f, fog %d, lights %d, min of %d\n", n, (double)radius, fog, lights, reps);
    printf("shadebench: shade_pixel alone %8.2f CPU ms  (%.1f ns/px)\n", best, best * 1e6 / (double)n);
    printf("shadebench: sink %.3f\n", sink);
    frame_release(&f);
    return 0;
}
