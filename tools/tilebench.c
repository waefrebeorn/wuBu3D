/* tilebench — the scene item 6 has to be judged on.

The queue asks for "a scene with 400+ primitives shows a lower total ms" and "identical image". The bench scene has 41
nodes, which is not that scene; at 41 primitives the per-band traversal is noise. This builds N nodes on a grid,
renders deferred at 540x960, and prints the hash, the covered pixel count and the min-of-N time for one and four
threads.

Why min-of-N and not a mean: the same build has measured 111 ms and 30 ms minutes apart on this box, because four cores
are shared with everything else running. A mean measures the neighbours; the minimum is the closest thing to the code.
Interleave old and new binaries in the same loop when comparing — never run one build to completion and then the other.
*/
#define _POSIX_C_SOURCE 199309L   /* clock_gettime in C11 without a GNU mode */

/* Bench camera + fog, stated once (values unchanged): both loops must measure the
   same view through the same atmosphere or the thread comparison is meaningless. */
#define TB_EYE  v3(0.2f, 2.4f, 4.0f)
#define TB_LOOK v3(0.0f, 0.9f, -4.0f)
#define TB_FOV  44.0f
#define TB_FOGD 0.02f
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../src/wu_scene.h"
#include "../src/wu_render.h"
#include "pxhash.h"

static void tb_fog(Frame *f, float fogd) { f->fogd = fogd; f->fogh = 0.08f; f->fogc = v3(0.42f, 0.48f, 0.58f); }

int g_pass = 0, g_fail = 0;          /* run_bench's counters; the tool does not link the test binary */

static double tb_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static Scene *grid_scene(int n)
{
    Scene *s = (Scene *)calloc(1, sizeof(Scene));
    s->root = node_new("root", v3(0, 0, 0));

    Node *floor_node = node_new("floor", v3(0, 0, 0));
    floor_node->has_mesh = 1;
    mk_box(&floor_node->mesh, v3(0, -0.05f, -6.0f), v3(9.0f, 0.05f, 14.0f), 96, 94, 100);
    node_add(s->root, floor_node);

    /* a cube grid: dense enough that the rasteriser is the cost and simple enough that the geometry never changes */
    int side = 1;
    while (side * side * side < n) side++;
    int made = 0;
    for (int x = 0; x < side && made < n; ++x)
        for (int y = 0; y < side && made < n; ++y)
            for (int z = 0; z < side && made < n; ++z) {
                char nm[32];
                snprintf(nm, sizeof(nm), "g%d", made);
                Node *node = node_new(nm, v3(-3.0f + 6.0f * (float)x / (float)(side - 1 ? side - 1 : 1),
                                             0.4f + 1.0f * (float)y,
                                             -1.0f - 6.0f * (float)z / (float)(side - 1 ? side - 1 : 1)));
                node->has_mesh = 1;
                mk_box(&node->mesh, v3(0, 0, 0), v3(0.18f, 0.18f, 0.18f), 190, 150, 110);
                node_add(s->root, node);
                made++;
            }
    scene_update(s);
    return s;
}

int main(int argc, char **argv)
{
    int n = 400, reps = 5;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--n=", 4)) n = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--reps=", 7)) reps = atoi(argv[i] + 7);
    }
    int W = 540, H = 960, sh = 1, fog = 1, dec = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--w=", 4)) W = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--h=", 4)) H = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--shadow=", 9)) sh = atoi(argv[i] + 9);
        if (!strncmp(argv[i], "--fog=", 6)) fog = atoi(argv[i] + 6);
        if (!strcmp(argv[i], "--decompose")) dec = 1;
    }
    Scene *s = grid_scene(n);

    uint64_t h1 = 0, h4 = 0;
    int cov1 = 0, cov4 = 0;
    double t1 = 1e9, t4 = 1e9;

    Frame f;
    for (int r = 0; r < reps; ++r) {
        Cam cam = cam_make(TB_EYE, TB_LOOK, TB_FOV, W, H);
        /* interleaved, one and four threads alternating inside the same loop */
        if (!frame_alloc(&f, W, H, 1)) { printf("alloc failed\n"); return 1; }
        tb_fog(&f, fog ? TB_FOGD : 0.0f);
        double a = tb_now_ms();
        render_scene_mt(&f, &cam, s, 1, sh);
        double b = tb_now_ms();
        h1 = pxhash(f.rgb, (size_t)W * H * 3);
        cov1 = pxcovered(f.rgb, W, H, 0);
        frame_release(&f);

        if (!frame_alloc(&f, W, H, 1)) { printf("alloc failed\n"); return 1; }
        tb_fog(&f, fog ? TB_FOGD : 0.0f);
        double c = tb_now_ms();
        render_scene_mt(&f, &cam, s, 4, sh);
        double d = tb_now_ms();
        h4 = pxhash(f.rgb, (size_t)W * H * 3);
        cov4 = pxcovered(f.rgb, W, H, 0);
        frame_release(&f);

        if (b - a < t1) t1 = b - a;
        if (d - c < t4) t4 = d - c;
    }

    /* ---- decomposition: the same scene under three configurations, INTERLEAVED inside one process ----
       Sequential runs measure the box: the same build reported 94 ms and 32 ms minutes apart. Every configuration is
       therefore rendered once per rep, in the same loop, and only the minimum per configuration is reported. */
    if (dec) {
        enum { NCFG = 3 };
        double best[NCFG] = { 1e9, 1e9, 1e9 };
        for (int r = 0; r < reps; ++r) {
            for (int c = 0; c < NCFG; ++c) {
                Cam cam = cam_make(TB_EYE, TB_LOOK, TB_FOV, W, H);
                if (!frame_alloc(&f, W, H, 1)) return 1;
                tb_fog(&f, (c == 1) ? 0.0f : TB_FOGD);
                double a = tb_now_ms();
                render_scene_mt(&f, &cam, s, 1, c == 2 ? 0 : 1);   /* c==2: rasterise only, no shading */
                double b = tb_now_ms();
                if (b - a < best[c]) best[c] = b - a;
                if (r == 0 && c == 0) { h1 = pxhash(f.rgb, (size_t)W * H * 3); cov1 = pxcovered(f.rgb, W, H, 0); }
                frame_release(&f);
            }
        }
        printf("tilebench: %d nodes, %dx%d, 1 thread, min of %d, interleaved\n", n, W, H, reps);
        printf("tilebench:   raster + shade + fog %8.2f ms\n", best[0]);
        printf("tilebench:   raster + shade, no fog %7.2f ms  (fog costs %.2f)\n", best[1], best[0] - best[1]);
        printf("tilebench:   raster only           %7.2f ms  (shading costs %.2f)\n", best[2], best[0] - best[2]);
        return 0;
    }

    printf("tilebench: %d nodes, %dx%d, shadow=%d fog=%d, min of %d\n", n, W, H, sh, fog, reps);
    printf("tilebench: 1 thread %8.2f ms  hash %016llx  %d px\n", t1, (unsigned long long)h1, cov1);
    printf("tilebench: 4 threads %7.2f ms  hash %016llx  %d px\n", t4, (unsigned long long)h4, cov4);
    printf("tilebench: %s\n", (h1 == h4 && cov1 == cov4) ? "thread count does not change the image" : "THREADS DISAGREE");
    return (h1 == h4 && cov1 == cov4) ? 0 : 2;
}
