/* puff_probe — mouthpiece smoke evidence: cast head close-up with the puff stream on/off.
   --check: warm near-white pixels in the box in front of the mouth must jump with puffs on
   (the stream the stage draws in toon_props, same formula). Default writes puff.ppm. */
#include "film_cast.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_labels;
int g_planar_shadow = 1;

/* Mouth-box half extents (values unchanged). */
#define PUFF_BOX_HX 110
#define PUFF_BOX_HY 90

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "puff_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * 3, fp);
    fclose(fp);
}

static int warm_count(const Frame *f, int x0, int y0, int x1, int y1)
{
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const uint8_t *p = f->rgb + ((size_t)y * (size_t)f->w + (size_t)x) * 3;
            int d1 = abs((int)p[0] - (int)p[1]), d2 = abs((int)p[1] - (int)p[2]);
            if (p[0] > 165 && p[1] > 160 && p[2] > 150 && d1 < 25 && d2 < 30) ++n;
        }
    return n;
}

static int run(int check_only)
{
    const int W = 640, H = 480;
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, W, H, 1)) { printf("puff_probe: no frame\n"); return 1; }
    f.lights[0] = v3(0.45f, 0.75f, 0.55f);
    f.lint[0] = 1.3f;
    f.lcol[0] = v3(1, 1, 1);
    f.amb_sky = v3(0.35f, 0.38f, 0.42f);
    f.amb_ground = v3(0.30f, 0.27f, 0.24f);
    f.fogd = 0.004f; f.fogh = 0.05f; f.fogc = v3(0.55f, 0.66f, 0.80f);

    CastLook look;
    cast_look_default(&look);
    FilmCast *cast = cast_new_look(v3(0, 0, 0), 1.0f, &look);
    if (!cast) { printf("puff_probe: no cast\n"); return 1; }
    cast_pose_clear(cast);
    cast_apply_pose(cast);

    Mesh pm;
    mesh_init(&pm);
    mk_sphere(&pm, v3(0, 0, 0), 1.0f, 8, 6, 240, 238, 232);

    Cam cam = cam_make(v3(0.62f, 1.48f, 1.25f), v3(0.0f, 1.38f, 0.0f), 40.0f, W, H);
    const float yaw = -0.55f;   /* cast facing three-quarter to camera */
    const float t = 1.35f;
    M4 cm = m4_trs(v3(0, 0, 0), yaw, 1.0f);
    V3 mouth = m4_point(cm, v3(0.0f, 1.40f, 0.24f));   /* cast face is local +Z */
    float mx, my, md;
    cam_project(&cam, cam_view(&cam, mouth), &mx, &my, &md);
    int cx = (int)mx, cy = (int)my;
    /* box centred ahead of the mouth (where the stream goes), not on the face itself */
    float ax2, ay2, ad2;
    V3 ahead = v3(mouth.x + sinf(yaw) * 0.35f, mouth.y + 0.05f, mouth.z + cosf(yaw) * 0.35f);
    cam_project(&cam, cam_view(&cam, ahead), &ax2, &ay2, &ad2);
    cx = (int)ax2; cy = (int)ay2;
    int bx0 = cx - PUFF_BOX_HX < 0 ? 0 : cx - PUFF_BOX_HX, by0 = cy - PUFF_BOX_HY < 0 ? 0 : cy - PUFF_BOX_HY;
    int bx1 = cx + PUFF_BOX_HX > W ? W : cx + PUFF_BOX_HX, by1 = cy + PUFF_BOX_HY > H ? H : cy + PUFF_BOX_HY;

    int fails = 0;
    int dry = 0, wet = 0;
    for (int pass = 0; pass < 2; ++pass) {
        frame_clear(&f, 120, 140, 160);
        draw_mesh_deferred(&f, &cam, (Mesh *)cast_mesh(cast), cm, 0);
        if (pass == 1) {
            V3 fd = v3(sinf(yaw), 0.0f, cosf(yaw));
            V3 sd = v3(fd.z, 0.0f, -fd.x);
            float gate = 1.0f * (0.35f + 0.65f * 0.9f);
            for (int i = 0; i < 12; ++i) {
                if ((float)(i + 0.5f) / 12.0f > gate) continue;
                float cyc = t * 0.85f + (float)i * 0.0833f;
                cyc -= floorf(cyc);
                float fo = cyc < 0.75f ? 1.0f : 1.0f - (cyc - 0.75f) / 0.25f;
                fo = fo * fo * (3.0f - 2.0f * fo);
                float r = (0.03f + cyc * 0.14f) * fo * 1.0f;
                if (r < 0.004f) continue;
                float drift = 0.04f + cyc * 0.75f, sway = sinf(t * 3.1f + (float)i * 2.1f) * 0.035f * cyc;
                V3 pp = v3(mouth.x + fd.x * drift + sd.x * sway,
                           mouth.y + cyc * 0.30f + 0.05f * sinf(t * 2.0f + (float)i),
                           mouth.z + fd.z * drift + sd.z * sway);
                draw_mesh_deferred(&f, &cam, &pm, m4_trs(pp, 0.0f, r), 0);
            }
        }
        shade_pass(&f, &cam);
        int n = warm_count(&f, bx0, by0, bx1, by1);
        if (pass == 0) dry = n; else wet = n;
        if (!check_only && pass == 1) probe_write_ppm(&f, "puff.ppm");
    }
    printf("mouth box warm px dry %d puff %d %s\n", dry, wet, wet > dry + 250 ? "ok" : "FAIL");
    if (wet <= dry + 250) ++fails;
    printf("puff_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    frame_release(&f);
    cast_free(cast);
    return fails ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run(1);
    return run(0);
}
