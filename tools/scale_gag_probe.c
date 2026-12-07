/* scale_gag_probe — insert-prop evidence: height chart + marker beside the cast, pocket sign
   payoff pair (0 -> 1), calendar page. --check: chart tick ink, sign digit-region diff between
   the two renders, calendar red px. Default writes gag.ppm, gag_sign0.ppm, gag_sign1.ppm. */
#include "film_cast.h"

/* Probe staging shared by gag_render() placements and run()'s measurement rects
   (values unchanged): frame size, actor yaw, and the gag object anchors. */
#define GAGP_W 720
#define GAGP_CH 3
#define GAGP_H        540
#define GAGP_YAW      0.17f  /* actor yaw; every gag item faces the same way */
#define GAGP_CHART_X  (-0.75f)
#define GAGP_CHART_Z  0.1f
#define GAGP_CAL_X    1.25f
#define GAGP_CAL_Z    0.15f
#define GAGP_SIGN_POS v3(0.45f, 1.18f, 0.42f)
#include "film_gag.h"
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

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "scale_gag_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * GAGP_CH, fp);
    fclose(fp);
}

static void rect_px(const Cam *cam, V3 c, float w, float h, int W, int H, int *x0, int *y0, int *x1, int *y1)
{
    V3 corners[4] = { v3(c.x - w * 0.5f, c.y + h * 0.5f, c.z), v3(c.x + w * 0.5f, c.y + h * 0.5f, c.z),
                      v3(c.x + w * 0.5f, c.y - h * 0.5f, c.z), v3(c.x - w * 0.5f, c.y - h * 0.5f, c.z) };
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < 4; ++i) {
        float sx, sy, dd;
        cam_project(cam, cam_view(cam, corners[i]), &sx, &sy, &dd);
        if (sx < mnx) mnx = sx; if (sx > mxx) mxx = sx;
        if (sy < mny) mny = sy; if (sy > mxy) mxy = sy;
    }
    float px2 = (mxx - mnx) * 0.08f, py2 = (mxy - mny) * 0.08f;
    *x0 = (int)(mnx + px2) < 0 ? 0 : (int)(mnx + px2);
    *y0 = (int)(mny + py2) < 0 ? 0 : (int)(mny + py2);
    *x1 = (int)(mxx - px2) > W ? W : (int)(mxx - px2);
    *y1 = (int)(mxy - py2) > H ? H : (int)(mxy - py2);
}

static Frame *gag_render(Cam *cam, int sign_n)
{
    const int W = GAGP_W, H = GAGP_H;
    Frame *f = malloc(sizeof *f);
    memset(f, 0, sizeof *f);
    if (!frame_alloc(f, W, H, 1)) return NULL;
    f->lights[0] = v3(0.4f, 0.8f, 0.5f);
    f->lint[0] = 1.35f;
    f->lcol[0] = v3(1, 1, 1);
    f->amb_sky = v3(0.38f, 0.40f, 0.42f);
    f->amb_ground = v3(0.30f, 0.27f, 0.24f);
    f->fogd = 0.004f; f->fogh = 0.05f; f->fogc = v3(0.55f, 0.66f, 0.80f);
    frame_clear(f, 120, 140, 160);

    Mesh ground;
    mesh_init(&ground);
    mk_rbox(&ground, v3(0, -0.03f, 0), v3(4.0f, 0.03f, 3.0f), 0.004f, 1, 150, 128, 100);
    draw_mesh_deferred(f, cam, &ground, m4_identity(), 0);

    CastLook look;
    cast_look_default(&look);
    FilmCast *cast = cast_new_look(v3(0.35f, 0, 0), 1.0f, &look);
    if (cast) {
        cast_pose_clear(cast);
        cast_apply_pose(cast);
        draw_mesh_deferred(f, cam, (Mesh *)cast_mesh(cast), m4_trs(v3(0.35f, 0, 0), GAGP_YAW, 1.0f), 0);
    }
    film_gag_chart(f, cam, v3(GAGP_CHART_X, 0, GAGP_CHART_Z), GAGP_YAW, 67.7f);
    film_gag_sign(f, cam, GAGP_SIGN_POS, GAGP_YAW, sign_n);
    film_gag_calendar(f, cam, v3(GAGP_CAL_X, 0, GAGP_CAL_Z), GAGP_YAW);
    shade_pass(f, cam);
    if (cast) cast_free(cast);
    return f;
}

static int count_kind(const Frame *f, int x0, int y0, int x1, int y1, int red)
{
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const uint8_t *p = f->rgb + ((size_t)y * (size_t)f->w + (size_t)x) * GAGP_CH;
            if (red) { if (p[0] > 100 && p[1] < 90 && p[2] < 90) ++n; }   /* red band shades to ~120s */
            else if (p[0] < 110 && p[1] < 110 && p[2] < 120) ++n;
        }
    return n;
}

static int run(int check_only)
{
    const int W = GAGP_W, H = GAGP_H;
    Cam cam = cam_make(v3(0.25f, 1.05f, 3.1f), v3(0.25f, 0.95f, 0.0f), 50.0f, W, H);
    Frame *f1 = gag_render(&cam, 1);
    if (!f1) { printf("scale_gag_probe: no frame\n"); return 1; }
    Frame *f0 = gag_render(&cam, 0);
    if (!f0) { printf("scale_gag_probe: no frame0\n"); return 1; }

    int cx0, cy0, cx1, cy1, sx0, sy0, sx1, sy1, kx0, ky0, kx1, ky1;
    rect_px(&cam, v3(GAGP_CHART_X, 0.95f, GAGP_CHART_Z), 0.55f, 1.9f, W, H, &cx0, &cy0, &cx1, &cy1);
    rect_px(&cam, GAGP_SIGN_POS, 0.38f, 0.26f, W, H, &sx0, &sy0, &sx1, &sy1);
    rect_px(&cam, v3(GAGP_CAL_X, 0.34f, GAGP_CAL_Z), 0.46f, 0.58f, W, H, &kx0, &ky0, &kx1, &ky1);
    int ticks = count_kind(f1, cx0, cy0, cx1, cy1, 0);
    int reds = count_kind(f1, kx0, ky0, kx1, ky1, 1);
    int diff = 0;
    for (int y = sy0; y < sy1; ++y)
        for (int x = sx0; x < sx1; ++x) {
            const uint8_t *a = f0->rgb + ((size_t)y * (size_t)W + (size_t)x) * GAGP_CH;
            const uint8_t *b = f1->rgb + ((size_t)y * (size_t)W + (size_t)x) * GAGP_CH;
            if (abs((int)a[0] - (int)b[0]) + abs((int)a[1] - (int)b[1]) + abs((int)a[2] - (int)b[2]) > 40) ++diff;
        }
    int fails = 0;
    printf("chart tick ink px %d (want > 300)\n", ticks);
    printf("calendar red px %d (want > 40)\n", reds);
    printf("sign 0->1 diff px %d (want > 10)\n", diff);
    if (ticks <= 300) ++fails;
    if (reds <= 40) ++fails;
    if (diff <= 10) ++fails;
    printf("gag_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    if (!check_only) {
        probe_write_ppm(f1, "gag.ppm");
        probe_write_ppm(f0, "gag_sign0.ppm");
        probe_write_ppm(f1, "gag_sign1.ppm");
    }
    frame_release(f0); free(f0);
    frame_release(f1); free(f1);
    return fails ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run(1);
    return run(0);
}
