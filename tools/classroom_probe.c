/* classroom_probe — WU_SET_CLASSROOM evidence: wide room render + poster close-up.
   --check: projected-rect ink counts prove the three legible surfaces drew (chalk-white strokes
   on the board, dark ink on poster paper, lit clock face). Default writes classroom.ppm and
   classroom_poster.ppm for the eye. */
#include "film_sets.h"
#include "../src/wu_camera.h"
#include "../src/wu_film.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_labels;
int g_planar_shadow = 1;

/* Object anchors shared by the gate rects and the close-up cameras (values unchanged):
   moving the poster/clock means updating both the measured rect and the close-up aim. */
#define CRP_POSTER_X   3.35f
#define CRP_POSTER_Y   1.62f
#define CRP_CLOCK_Y    2.62f
#define CRP_CLOSE_FOV  40.0f

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "classroom_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * 3, fp);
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
    float pad_x = (mxx - mnx) * 0.06f, pad_y = (mxy - mny) * 0.06f;
    *x0 = (int)(mnx + pad_x) < 0 ? 0 : (int)(mnx + pad_x);
    *y0 = (int)(mny + pad_y) < 0 ? 0 : (int)(mny + pad_y);
    *x1 = (int)(mxx - pad_x) > W ? W : (int)(mxx - pad_x);
    *y1 = (int)(mxy - pad_y) > H ? H : (int)(mxy - pad_y);
}

enum { PX_WHITE, PX_DARK, PX_LIGHT };
static int count_px(const Frame *f, int x0, int y0, int x1, int y1, int kind)
{
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const uint8_t *p = f->rgb + ((size_t)y * (size_t)f->w + (size_t)x) * 3;
            int mx = p[0] > p[1] ? p[0] : p[1]; mx = mx > p[2] ? mx : p[2];
            int mn = p[0] < p[1] ? p[0] : p[1]; mn = mn < p[2] ? mn : p[2];
            if (kind == PX_WHITE && mn > 105 && mx - mn < 50) ++n;   /* chalk shades to ~130s on the dark green */
            if (kind == PX_DARK && mx < 100) ++n;
            if (kind == PX_LIGHT && mn > 100) ++n;   /* face mip-averages with rim/hands at 11 m */
        }
    return n;
}

static Frame *render(FilmSets *s, FilmShot *shot, Cam *cam, int W, int H)
{
    Frame *f = malloc(sizeof *f);
    memset(f, 0, sizeof *f);
    if (!frame_alloc(f, W, H, 1)) return NULL;
    f->lights[0] = v3(0.4f, 0.8f, 0.5f);
    f->lint[0] = 1.35f;
    f->lcol[0] = v3(1, 1, 1);
    f->amb_sky = v3(0.38f, 0.40f, 0.42f);
    f->amb_ground = v3(0.30f, 0.27f, 0.24f);
    f->fogd = 0.004f; f->fogh = 0.05f; f->fogc = v3(0.55f, 0.66f, 0.80f);
    float glow[3] = { 1.0f, 1.0f, 1.0f };
    frame_clear(f, 30, 30, 36);
    film_build_set(f, cam, shot, s, 1.0f, 4.0f, glow, NULL, v3(0, 0, 0), 0);
    shade_pass(f, cam);
    (void)W; (void)H;
    return f;
}

static int run(int check_only)
{
    FilmSets *s = film_sets_new();
    if (!s) { printf("classroom_probe: no sets\n"); return 1; }
    FilmShot shot;
    memset(&shot, 0, sizeof shot);
    shot.set = WU_SET_CLASSROOM;
    const int W = 720, H = 405;
    Cam cam = cam_make(v3(0.0f, 1.55f, 2.2f), v3(0.0f, 1.30f, -8.0f), 55.0f, W, H);
    Frame *f = render(s, &shot, &cam, W, H);
    if (!f) { printf("classroom_probe: no frame\n"); return 1; }

    int fails = 0;
    int bx0, by0, bx1, by1, px0, py0, px1, py1, cx0, cy0, cx1, cy1;
    rect_px(&cam, v3(0, 1.47f, -8.90f), 4.3f, 1.45f, W, H, &bx0, &by0, &bx1, &by1);
    rect_px(&cam, v3(CRP_POSTER_X, CRP_POSTER_Y, -8.88f), 0.72f, 1.08f, W, H, &px0, &py0, &px1, &py1);
    rect_px(&cam, v3(0, CRP_CLOCK_Y, -8.88f), 0.58f, 0.58f, W, H, &cx0, &cy0, &cx1, &cy1);
    int chalk = count_px(f, bx0, by0, bx1, by1, PX_WHITE);
    int ink = count_px(f, px0, py0, px1, py1, PX_DARK);
    int face = count_px(f, cx0, cy0, cx1, cy1, PX_LIGHT);
    int carea = (cx1 - cx0) * (cy1 - cy0);
    printf("board chalk px %d (want > 150)\n", chalk);
    printf("poster ink px %d (want > 35)\n", ink);
    printf("clock face px %d of %d (want > 35%%)\n", face, carea);
    if (chalk <= 150) ++fails;
    if (ink <= 35) ++fails;
    if (carea <= 0 || face * 100 <= carea * 35) ++fails;
    printf("classroom_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);

    if (!check_only) {
        probe_write_ppm(f, "classroom.ppm");
        Cam cam2 = cam_make(v3(CRP_POSTER_X, CRP_POSTER_Y, -6.3f), v3(CRP_POSTER_X, 1.55f, -8.9f), CRP_CLOSE_FOV, W, H);
        Frame *f2 = render(s, &shot, &cam2, W, H);
        if (f2) { probe_write_ppm(f2, "classroom_poster.ppm"); frame_release(f2); free(f2); }
        Cam cam3 = cam_make(v3(0.0f, CRP_CLOCK_Y, -6.9f), v3(0.0f, 2.55f, -8.9f), CRP_CLOSE_FOV, W, H);
        Frame *f3 = render(s, &shot, &cam3, W, H);
        if (f3) { probe_write_ppm(f3, "classroom_clock.ppm"); frame_release(f3); free(f3); }
    }
    frame_release(f);
    free(f);
    film_sets_free(s);
    return fails ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run(1);
    return run(0);
}
