/* underwater_probe — the water column's own evidence: inverted cast readable through murk.
   --check: at the far warm rock, the underwater frame must shift teal (g > r) and lose red
   against the dry frame (per-channel absorption), and the bubble stream must add pale pixels
   the dry frame does not have. Default: writes underwater.ppm + dry.ppm for the eye. */
#include "film_light.h"     /* film_underwater */
#include "film_cast.h"

#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"
#include "../src/wu_tex.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UWP_CH 3 /* RGB stride: frame writes and pixel probes */

int g_labels;
int g_planar_shadow = 1;

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "underwater_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * UWP_CH, fp);
    fclose(fp);
}

static Mesh bub_mesh;
static int bub_init = 0;

static void uw_draw_scene(Frame *f, Cam *cam, FilmCast *cast, Mesh *bed, Mesh *rock, Mesh *farrock,
                       int bubbles, float t)
{
    frame_clear(f, 20, 60, 70);
    M4 id = m4_identity();
    draw_mesh_deferred(f, cam, bed, id, 0);
    M4 r1 = m4_trs(v3(-1.1f, 0.05f, -1.2f), 0.5f, 1.0f);
    draw_mesh_deferred(f, cam, rock, r1, 0);
    M4 r2 = m4_trs(v3(1.7f, 0.10f, -5.2f), -0.4f, 2.2f);
    draw_mesh_deferred(f, cam, farrock, r2, 0);
    /* the surface from below: one bright emissive plane overhead (Snell window, stylised) */
    static uint8_t surf_px[3] = { 150, 205, 215 };
    Tex surf = { surf_px, 1, 1 };
    V3 sq[4] = { v3(-4, 2.3f, 3), v3(4, 2.3f, 3), v3(4, 2.3f, -5), v3(-4, 2.3f, -5) };
    tex_quad(f, cam, &surf, sq, v3(0, 1, 0), (const float[3]){ 2.4f, 2.8f, 2.8f }, 1);
    /* the cast, inverted: whole-body pitch pi about the hips' height, feet to the surface */
    M4 m = m4_mul(m4_trs(v3(0.0f, 1.78f, -0.6f), 0.4f, 1.0f), m4_rotx(3.14159265f));
    draw_mesh_deferred(f, cam, (Mesh *)cast_mesh(cast), m, 0);
    if (bubbles) {
        if (!bub_init) { mesh_init(&bub_mesh); mk_sphere(&bub_mesh, v3(0, 0, 0), 1.0f, 8, 6, 195, 228, 238); bub_init = 1; }
        V3 head = m4_point(m, v3(0.0f, 1.52f, 0.20f));
        for (int i = 0; i < 20; ++i) {
            float cyc = t * 0.16f + (float)i * 0.0714f;
            cyc -= floorf(cyc);
            V3 bp = v3(head.x + sinf(t * 2.3f + (float)i * 1.7f) * 0.05f * (1.0f + cyc),
                       head.y + cyc * 2.0f,
                       head.z + cosf(t * 1.9f + (float)i * 2.3f) * 0.05f * (1.0f + cyc));
            float r = (0.016f + cyc * 0.055f);
            draw_mesh_deferred(f, cam, &bub_mesh, m4_trs(bp, 0.0f, r), 0);
        }
    }
}

static void px_at(const Frame *f, V3 world, Cam *cam, uint8_t out[3])
{
    float sx, sy, d;
    cam_project(cam, cam_view(cam, world), &sx, &sy, &d);
    int x = (int)sx, y = (int)sy;
    if (x < 0 || y < 0 || x >= f->w || y >= f->h) { out[0] = out[1] = out[2] = 0; return; }
    const uint8_t *p = f->rgb + ((size_t)y * (size_t)f->w + (size_t)x) * UWP_CH;
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
}

/* the shared air-haze setup both passes start from (values unchanged) */
static void uw_fog(Frame *f) { f->fogd = 0.004f; f->fogh = 0.05f; f->fogc = v3(0.55f, 0.66f, 0.80f); f->absorb = v3(0, 0, 0); }

static int run(int check_only)
{
    const int W = 640, H = 480;
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, W, H, 1)) { printf("underwater_probe: no frame\n"); return 1; }
    f.lights[0] = v3(0.35f, 0.85f, 0.40f);
    f.lint[0] = 1.3f;
    f.lcol[0] = v3(1, 1, 1);
    f.amb_sky = v3(0.30f, 0.40f, 0.42f);
    f.amb_ground = v3(0.22f, 0.20f, 0.16f);

    Mesh bed, rock, farrock;
    mesh_init(&bed); mesh_init(&rock); mesh_init(&farrock);
    mk_rbox(&bed, v3(0, -0.06f, -1.5f), v3(9.0f, 0.12f, 9.0f), 0.02f, 3, 168, 156, 118);
    mk_rbox(&rock, v3(0, 0.05f, 0), v3(0.32f, 0.20f, 0.26f), 0.05f, 5, 118, 120, 124);
    mk_rbox(&farrock, v3(0, 0.10f, 0), v3(0.34f, 0.22f, 0.28f), 0.05f, 5, 190, 84, 62);

    CastLook look;
    cast_look_default(&look);
    look.shirt[0] = 30; look.shirt[1] = 160; look.shirt[2] = 165;
    look.pants[0] = 24; look.pants[1] = 30; look.pants[2] = 66;
    FilmCast *cast = cast_new_look(v3(0, 0, 0), 1.0f, &look);
    if (!cast) { printf("underwater_probe: no cast\n"); return 1; }
    cast_pose_clear(cast);
    cast_apply_pose(cast);

    Cam cam = cam_make(v3(1.7f, 1.15f, 3.1f), v3(0.0f, 1.15f, -0.8f), 42.0f, W, H);
    const float t = 1.35f;

    /* dry pass: air haze only */
    uw_fog(&f);
    uw_draw_scene(&f, &cam, cast, &bed, &rock, &farrock, 0, t);
    shade_pass(&f, &cam);
    const V3 far_pt = v3(1.7f, 0.30f, -5.2f); /* the far warm rock both passes sample */
    uint8_t dry_far[3], dry_bed[3];
    int dry_pale = 0;
    for (int y = 20; y < H * 3 / 4; ++y)
        for (int x = W / 4; x < 3 * W / 4; ++x) {
            const uint8_t *p = f.rgb + ((size_t)y * (size_t)W + (size_t)x) * UWP_CH;
            if (p[1] > 90 && p[2] >= p[1] && p[1] > p[0] + 10) ++dry_pale;
        }
    px_at(&f, far_pt, &cam, dry_far);
    px_at(&f, v3(-2.2f, 0.05f, -3.4f), &cam, dry_bed);
    if (!check_only) probe_write_ppm(&f, "dry.ppm");

    /* underwater pass: same scene through the water column, bubbles on */
    uw_fog(&f);
    film_underwater(&f, 1.0f);
    uw_draw_scene(&f, &cam, cast, &bed, &rock, &farrock, 1, t);
    shade_pass(&f, &cam);
    uint8_t uw_far[3], uw_bed[3];
    px_at(&f, far_pt, &cam, uw_far);
    px_at(&f, v3(-2.2f, 0.05f, -3.4f), &cam, uw_bed);
    if (!check_only) probe_write_ppm(&f, "underwater.ppm");

    int fails = 0;
    int teal = (int)uw_far[1] > (int)uw_far[0] + 8;
    int absorbed = (int)uw_far[0] < (int)dry_far[0] - 18;
    printf("far rock dry (%d,%d,%d) uw (%d,%d,%d) teal %d absorbed %d\n",
           dry_far[0], dry_far[1], dry_far[2], uw_far[0], uw_far[1], uw_far[2], teal, absorbed);
    if (!teal) ++fails;
    if (!absorbed) ++fails;
    int teal_bed = (int)uw_bed[1] > (int)uw_bed[0] + 8;
    printf("far bed uw (%d,%d,%d) teal %d\n", uw_bed[0], uw_bed[1], uw_bed[2], teal_bed);
    if (!teal_bed) ++fails;
    /* bubbles: teal-bright pixels the dry pass does not have (fogged bubble colour, not raw pale) */
    int pale = 0;
    for (int y = 20; y < H * 3 / 4; ++y)
        for (int x = W / 4; x < 3 * W / 4; ++x) {
            const uint8_t *p = f.rgb + ((size_t)y * (size_t)W + (size_t)x) * UWP_CH;
            if (p[1] > 90 && p[2] >= p[1] && p[1] > p[0] + 10) ++pale;
        }
    printf("bubble teal-bright px %d dry %d %s\n", pale, dry_pale, pale > dry_pale + 120 ? "ok" : "FAIL");
    if (pale <= dry_pale + 120) ++fails;
    printf("underwater_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    frame_release(&f);
    cast_free(cast);
    return fails ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run(1);
    return run(0);
}
