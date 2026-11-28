/* raster_ref.c — render the bench scene and print a hash of the pixels.

The gate for an inner-loop optimisation is "the image did not change". A hash is the cheapest honest form of that: it
is one number to compare before and after, it covers every byte, and unlike a visual check it cannot be fooled by a
change that is subtle everywhere.

    ./raster_ref            forward path hash twice, deferred path hash, and the two agree with each other
*/
#include "../src/wu_render.h"
#include "../src/wu_scene.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int g_pass = 0, g_fail = 0;

static unsigned long long fnv(const unsigned char *p, size_t n)
{
    unsigned long long h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}

static unsigned long long render_hash(int deferred, int *covered)
{
    const int W = 540, H = 960;
    Frame f;
    if (!frame_alloc(&f, W, H, deferred)) return 0;
    f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
    f.lights[1] = v3(-2.4f, 2.6f, 0.8f); f.lint[1] = 10.0f;
    f.fogd = 0.02f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);
    Scene *s = bench_scene();
    Cam cam = cam_make(v3(0.2f, 1.45f, 2.8f), v3(0.0f, 0.9f, -4.0f), 44.0f, W, H);
    render_scene_mt(&f, &cam, s, 1, 1);
    int cov = 0;
    for (int i = 0; i < W * H; ++i) cov += f.zb[i] < 1e30f;
    if (covered) *covered = cov;
    unsigned long long h = fnv(f.rgb, (size_t)W * H * 3);
    frame_release(&f);
    return h;
}

/* Timing under load: the MINIMUM of N renders is the statistic that survives a busy box. A mean is dominated by
   whatever else the machine was doing, which is how the same build measured 23 ms and 111 ms ten minutes apart. */
static double time_min(int deferred, int reps)
{
    const int W = 540, H = 960;
    double best = 1e30;
    for (int r = 0; r < reps; ++r) {
        Frame f;
        if (!frame_alloc(&f, W, H, deferred)) return 0.0;
        f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
        f.lights[1] = v3(-2.4f, 2.6f, 0.8f); f.lint[1] = 10.0f;
        f.fogd = 0.02f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);
        Scene *s = bench_scene();
        Cam cam = cam_make(v3(0.2f, 1.45f, 2.8f), v3(0.0f, 0.9f, -4.0f), 44.0f, W, H);
        double t0 = now_ms();
        render_scene_mt(&f, &cam, s, 1, 1);
        double dt = now_ms() - t0;
        if (dt < best) best = dt;
        frame_release(&f);
    }
    return best;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--time") == 0) {
        int reps = argc > 2 ? atoi(argv[2]) : 5;
        double fwd = time_min(0, reps), dfr = time_min(1, reps);
        printf("raster_ref: forward min %.2f ms, deferred min %.2f ms (%d reps each)\n", fwd, dfr, reps);
        return 0;
    }
    int cov_f = 0, cov_d = 0, cov_f2 = 0;
    unsigned long long hf = render_hash(0, &cov_f);
    unsigned long long hf2 = render_hash(0, &cov_f2);
    unsigned long long hd = render_hash(1, &cov_d);
    printf("raster_ref: forward  %016llx  %d px\n", hf, cov_f);
    printf("raster_ref: forward2 %016llx  %d px  (%s)\n", hf2, cov_f2, hf == hf2 ? "same" : "DIFFERS");
    printf("raster_ref: deferred %016llx  %d px  (%s)\n", hd, cov_d, hd == hf ? "same as forward" : "differs");
    return (hf == hf2 && cov_f > 1000) ? 0 : 1;
}
