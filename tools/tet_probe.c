/* tet_probe -- F17 volumetric tet body visual proof.
 * Builds a 4x3x4 Stable Neo-Hookean lattice block, drops it 1 m onto the
 * ground plane, settles 600 steps at dt=1/300, renders the boundary mesh.
 * A resting cube that stays a cube (slight settle squash, volume held)
 * is the pass condition; stderr prints quads + volume ratio.
 * Output: binary PPM to argv[1]. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/wu_frame.h"
#include "../src/wu_mesh.h"
#include "../src/wu_scene.h"
#include "../src/wu_camera.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"
#include "../src/wu_tet.h"

int main(int argc, char **argv)
{
    const char *out_path = argc > 1 ? argv[1] : "/tmp/wu/tet_probe.ppm";
    const int w = 320, h = 320;
    TetBody b;
    memset(&b, 0, sizeof(b));
    if (tet_body_init(&b, 4, 3, 4, 0.45f, 60.0f, 240.0f) != 0) { fprintf(stderr, "init fail\n"); return 1; }
    const float v0 = tet_body_volume(&b);
    for (int i = 0; i < b.n; ++i) { b.p[i].x.y += 1.2f; b.p[i].prev = b.p[i].x; }
    b.ground_on = 1;
    b.ground_y = 0.0f;
    for (int s = 0; s < 600; ++s)
        tet_body_step(&b, 1.0f / 300.0f, v3(0, -9.8f, 0), 0.99f, 6);
    const float vr = tet_body_volume(&b) / v0;
    float mn = 1e30f, mx = -1e30f;
    for (int i = 0; i < b.n; ++i) {
        if (b.p[i].x.y < mn) mn = b.p[i].x.y;
        if (b.p[i].x.y > mx) mx = b.p[i].x.y;
    }
    fprintf(stderr, "tet_probe: vol ratio %.3f height %.3f (rest 1.35) miny %.4f\n",
            (double)vr, (double)(mx - mn), (double)mn);

    Frame f;
    if (!frame_alloc(&f, w, h, 1)) { fprintf(stderr, "alloc fail\n"); return 1; }
    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("r", v3(0, 0, 0));
    Node *floor = node_new("floor", v3(0, 0, 0));
    floor->has_mesh = 1;
    mesh_push(&floor->mesh, quad_make(v3(-8, 0, -10), v3(8, 0, -10), v3(8, 0, 6), v3(-8, 0, 6),
                                      v3(0, 1, 0), 150, 140, 120));
    node_add(s.root, floor);
    Node *body = node_new("tet", v3(0, 0, 0));
    body->has_mesh = 1;
    const int quads = tet_to_mesh(&b, &body->mesh, 200, 120, 60);
    fprintf(stderr, "tet_probe: %d boundary quads\n", quads);
    node_add(s.root, body);
    scene_update(&s);
    f.lights[0] = v3(3, 5, 2); f.lint[0] = 30.0f;
    f.amb_sky = v3(0.25f, 0.25f, 0.28f);
    f.amb_ground = v3(0.2f, 0.18f, 0.15f);
    Cam cam = cam_make(v3(2.6f, 2.0f, 3.4f), v3(0, 0.55f, 0), 55.0f, w, h);
    render_scene_mt(&f, &cam, &s, 1, 0);
    shade_pass(&f, &cam);

    FILE *fp = fopen(out_path, "wb");
    if (!fp) { fprintf(stderr, "cannot open %s\n", out_path); return 1; }
    fprintf(fp, "P6\n%d %d\n255\n", w, h);
    fwrite(f.rgb, 1, (size_t)w * h * 3, fp);
    fclose(fp);
    tet_body_free(&b);
    return 0;
}
