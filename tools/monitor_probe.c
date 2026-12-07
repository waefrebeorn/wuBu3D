/* monitor_probe — the screen-within-the-set's own evidence: state buffers and pond stills.

   --check (the gate): each painted state must actually contain its subject (clay is mostly gray, the
   edit state's playhead is red, the export bar is green, the upload bar is blue) and all four states
   must differ. A painter that silently stops painting (wrong state index, cleared buffer) fails here
   instead of shipping a blank screen in a pond.

   default: renders the CRT standing in pond water (sunk stand, rocks, reeds, lily pads) in each of
   the four states, for the eye. */
#include "film_monitor.h"

#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"    /* shade_pass: hosts shade then finish; finish alone (no film record) blacks the frame */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Red-dominance margin for the playhead classifier (both channel comparisons). */
#define MP_RED_MARGIN 80

/* toon.c owns these two globals in every film host; the probe links the stage without toon.c's main. */
int g_labels;
int g_planar_shadow = 1;

static int count_where(const uint8_t *buf, int (*pred)(uint8_t, uint8_t, uint8_t))
{
    int n = 0;
    for (int i = 0; i < MON_W * MON_H; ++i) {
        const uint8_t *p = buf + (size_t)i * 3;
        if (pred(p[0], p[1], p[2])) ++n;
    }
    return n;
}

static int is_gray(uint8_t r, uint8_t g, uint8_t b)
{
    /* the clay viewport is blue-gray (104,108,116): near-neutral, spread 12 — saturated UI colours
       (playhead red, export green, upload blue) are far outside this band */
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return mx - mn <= 16;
}

static int is_red(uint8_t r, uint8_t g, uint8_t b) { return (int)r > (int)g + MP_RED_MARGIN && (int)r > (int)b + MP_RED_MARGIN; }
static int is_green(uint8_t r, uint8_t g, uint8_t b) { return (int)g > (int)r + 40 && (int)g > (int)b + 30; }
static int is_blue(uint8_t r, uint8_t g, uint8_t b) { return (int)b > (int)r + 40 && (int)b > (int)g + 20; }

static int run_check(void)
{
    Monitor *m = monitor_new();
    if (!m) { printf("monitor_gate: FAIL (no monitor)\n"); return 1; }
    int fails = 0;
    int total = MON_W * MON_H;
    int gray = count_where(m->px[MON_CLAY], is_gray);
    int ok1 = gray > total * 35 / 100;
    printf("clay gray fraction %.2f %s\n", (double)gray / (double)total, ok1 ? "ok" : "FAIL");
    if (!ok1) ++fails;
    int red = count_where(m->px[MON_EDIT], is_red);
    int ok2 = red >= 80 && red <= 600;
    printf("edit playhead red px %d %s\n", red, ok2 ? "ok" : "FAIL");
    if (!ok2) ++fails;
    int green = count_where(m->px[MON_EXPORT], is_green);
    int ok3 = green > 1200;
    printf("export green bar px %d %s\n", green, ok3 ? "ok" : "FAIL");
    if (!ok3) ++fails;
    int blue = count_where(m->px[MON_UPLOAD], is_blue);
    int ok4 = blue > 1200;
    printf("upload blue bar px %d %s\n", blue, ok4 ? "ok" : "FAIL");
    if (!ok4) ++fails;
    for (int i = 0; i < MON_NSTATES; ++i)
        for (int j = i + 1; j < MON_NSTATES; ++j) {
            int same = memcmp(m->px[i], m->px[j], (size_t)MON_W * MON_H * 3) == 0;
            if (same) { printf("states %d/%d identical FAIL\n", i, j); ++fails; }
        }
    printf("states pairwise distinct ok\n");
    monitor_free(m);
    printf("monitor_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "monitor_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * 3, fp);
    fclose(fp);
}

static int run_render(void)
{
    const int W = 640, H = 480;
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, W, H, 1)) { printf("monitor_probe: no frame\n"); return 1; }
    f.lights[0] = v3(0.45f, 0.75f, 0.55f);
    f.lint[0] = 1.25f;
    f.lcol[0] = v3(1, 1, 1);
    f.amb_sky = v3(0.35f, 0.38f, 0.42f);
    f.amb_ground = v3(0.30f, 0.27f, 0.24f);

    Monitor *mon = monitor_new();
    if (!mon) { printf("monitor_probe: no monitor\n"); return 1; }
    Mesh water, rock, reed, pad;
    mesh_init(&water);
    mk_rbox(&water, v3(0, -0.06f, 0), v3(2.6f, 0.06f, 1.6f), 0.01f, 3, 40, 98, 108);
    mesh_init(&rock);
    mk_rbox(&rock, v3(0, 0.05f, 0), v3(0.30f, 0.16f, 0.24f), 0.05f, 5, 118, 120, 124);
    mesh_init(&reed);
    mk_rbox(&reed, v3(0, 0.30f, 0), v3(0.016f, 0.32f, 0.016f), 0.004f, 3, 74, 120, 62);
    mesh_init(&pad);
    mk_rbox(&pad, v3(0, 0.004f, 0), v3(0.15f, 0.008f, 0.15f), 0.02f, 4, 66, 130, 74);

    Cam cam = cam_make(v3(0.95f, 0.90f, 2.35f), v3(0, 0.52f, 0), 40.0f, W, H);
    static const char *names[MON_NSTATES] = { "mon_clay", "mon_edit", "mon_export", "mon_upload" };
    for (int s = 0; s < MON_NSTATES; ++s) {
        frame_clear(&f, 0.62f, 0.70f, 0.72f);
        M4 id = m4_identity();
        draw_mesh_deferred(&f, &cam, &water, id, 0);
        M4 r1 = m4_trs(v3(-0.95f, 0.02f, -0.25f), 0.4f, 1.0f);
        M4 r2 = m4_trs(v3(1.05f, 0.0f, 0.35f), -0.7f, 1.0f);
        draw_mesh_deferred(&f, &cam, &rock, r1, 0);
        draw_mesh_deferred(&f, &cam, &rock, r2, 0);
        for (int i = 0; i < 5; ++i) {
            float x = -1.15f + (float)i * 0.55f;
            M4 rm = m4_mul(m4_trs(v3(x, 0.0f, -0.55f - (float)(i % 2) * 0.15f), 0.0f, 1.0f),
                           m4_rotz(0.10f * (float)(i - 2)));
            draw_mesh_deferred(&f, &cam, &reed, rm, 0);
        }
        M4 p1 = m4_trs(v3(-0.62f, 0.0f, 0.42f), 0.5f, 1.0f);
        M4 p2 = m4_trs(v3(0.72f, 0.0f, 0.50f), -0.9f, 1.0f);
        draw_mesh_deferred(&f, &cam, &pad, p1, 0);
        draw_mesh_deferred(&f, &cam, &pad, p2, 0);
        monitor_draw(&f, &cam, mon, v3(0, -0.10f, 0), -8.0f, 14.0f, s, 1.0f);
        shade_pass(&f, &cam);
        char path[64];
        snprintf(path, sizeof path, "%s.ppm", names[s]);
        probe_write_ppm(&f, path);
        printf("wrote %s (state %d)\n", path, s);
    }
    monitor_free(mon);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run_check();
    return run_render();
}
