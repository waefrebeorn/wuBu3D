/* tet_scale -- scale benchmark for the F17 volumetric body.
 *
 * NeDO-strix reports 1.722 ms for 6K Stable-Neo-Hookean tets x 15 iterations
 * on a Radeon 8060S (WMMA). This measures the same workload class on the CPU
 * so the number is comparable rather than asserted.
 *
 * Body: nx*ny*nz cells, Kuhn 6-tet split, cube dropped 1 m, ground truncation
 * at y=0, `iters` Gauss-Seidel passes per fixed step, dt=1/300 (the NeDO demo
 * rate). Reports steady-state per-step ms, volume ratio and tet-iters/sec.
 *
 *   ./tet_scale [nx] [ny] [nz] [iters] [steps]
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

#include "../src/wu_tet.h"
#define TET_SCALE_SPACING 0.1f
#define TET_SCALE_MU 60.0f
#define TET_SCALE_LAMBDA 240.0f
#define TET_SCALE_DT (1.0f / 300.0f)
#define TET_SCALE_DROP 1.0f

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
    /* Physical constants, named: the NeDO demo runs dt=1/300 with a
     * Stable Neo-Hookean body; mu/lambda are the paper's demo values. */
    const int nx = argc > 1 ? atoi(argv[1]) : 16;
    const int ny = argc > 2 ? atoi(argv[2]) : 16;
    const int nz = argc > 3 ? atoi(argv[3]) : 16;
    const int iters = argc > 4 ? atoi(argv[4]) : 15;
    const int steps = argc > 5 ? atoi(argv[5]) : 30;
    const float spacing = TET_SCALE_SPACING;
    const float mu = TET_SCALE_MU, lambda = TET_SCALE_LAMBDA;
    const float dt = TET_SCALE_DT;
    const float drop = TET_SCALE_DROP;

    TetBody b;
    if (tet_body_init(&b, nx, ny, nz, spacing, mu, lambda) != 0) {
        fprintf(stderr, "tet_scale: init failed\n");
        return 2;
    }
    b.ground_y = 0.0f;
    b.ground_on = 1;

    /* Drop the body 1 m; the ground layer is held by truncation, so the cube
     * falls as one object and settles onto the floor. */
    for (int i = 0; i < b.n; ++i) {
        b.p[i].x.y += drop;
        b.p[i].prev.y += drop;
    }

    float rest = tet_body_volume(&b);
    if (!(rest > 0.0f)) {
        fprintf(stderr, "tet_scale: rest volume %f\n", rest);
        tet_body_free(&b);
        return 2;
    }

    /* Untimed warm-up step. */
    tet_body_step(&b, dt, (V3){ 0.0f, -9.81f, 0.0f }, 1.0f, iters);

    float miny = 1e30f;
    double t0 = now_s();
    for (int s = 0; s < steps; ++s) {
        tet_body_step(&b, dt, (V3){ 0.0f, -9.81f, 0.0f }, 1.0f, iters);
        for (int i = 0; i < b.n; ++i)
            if (b.p[i].x.y < miny) miny = b.p[i].x.y;
    }
    double t1 = now_s();
    double secs = t1 - t0;
    if (!(secs > 0.0)) secs = 1e-9;

    float now = tet_body_volume(&b);
    float ratio = now / rest;

    printf("tet_scale: cells=%d tets=%d points=%d iters=%d steps=%d\n",
           nx * ny * nz, b.nt, b.n, iters, steps);
    printf("tet_scale: rest_vol=%.4f now_vol=%.4f ratio=%.4f\n", rest, now, ratio);
    printf("tet_scale: miny=%.4f\n", miny);
    printf("tet_scale: %.2f ms/step, %.2f ms/15it, %.0f tet-iters/s\n",
           secs * 1000.0 / steps, secs * 1000.0 / steps * (iters / 15.0),
           (double)b.nt * iters * steps / secs);
    tet_body_free(&b);
    return 0;
}
