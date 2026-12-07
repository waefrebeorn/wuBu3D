/* film_monitor — see film_monitor.h. */
#include "film_monitor.h"
#include "../src/wu_render.h"   /* draw_mesh_deferred */
#include "../src/wu_text.h"    /* text_face_to_buffer */

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Screen-UI constants, named once (values unchanged): the editor chrome colours shared by
   the four painted states, the waveform lane's shape constants, and the channel stride. */
#define MON_BG_R        26   /* editor background (EDIT/EXPORT/UPLOAD) */
#define MON_BG_G        30
#define MON_BG_B        38
#define MON_LANE_R      52   /* audio lane bed */
#define MON_LANE_G      60
#define MON_LANE_B      72
#define MON_RULER_R     120  /* ruler ticks / track chrome */
#define MON_RULER_G     130
#define MON_RULER_B     146
#define MON_GRID_R      90   /* slider tracks / timeline rule */
#define MON_GRID_G      100
#define MON_GRID_B      116
#define MON_CLAYGRID_R  84   /* clay viewport grid lines */
#define MON_CLAYGRID_G  88
#define MON_CLAYGRID_B  96
#define MON_WAVE_R      140  /* waveform lane ink */
#define MON_WAVE_G      190
#define MON_WAVE_B      160
#define MON_OK_R        70   /* progress fill / check mark green */
#define MON_OK_G        205
#define MON_OK_B        115
#define MON_METAL_R     84   /* stand/neck dark metal */
#define MON_METAL_G     86
#define MON_METAL_B     92
#define MON_LANE_X      8    /* audio lane rect (EDIT + EXPORT share it) */
#define MON_LANE_Y      152
#define MON_LANE_W      240
#define MON_LANE_H      20
#define MON_WAVE_CY     162  /* waveform lane centre line */
#define MON_WAVE_A      0.55f  /* waveform fundamental amplitude */
#define MON_WAVE_F      0.31f  /* waveform fundamental frequency (rad/px) */
#define MON_DEG2RAD     0.017453292f
#define MON_CH          3      /* RGB channel stride */

/* ------------------------------------------------------------------ screen painting */

static void px_rect(uint8_t *buf, int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b)
{
    for (int j = y; j < y + h; ++j) {
        if (j < 0 || j >= MON_H) continue;
        for (int i = x; i < x + w; ++i) {
            if (i < 0 || i >= MON_W) continue;
            uint8_t *p = buf + ((size_t)j * MON_W + (size_t)i) * MON_CH;
            p[0] = r; p[1] = g; p[2] = b;
        }
    }
}

static void px_line(uint8_t *buf, int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0);
    int steps = dx > dy ? dx : dy;
    if (steps == 0) steps = 1;
    for (int i = 0; i <= steps; ++i) {
        int x = x0 + (x1 - x0) * i / steps;
        int y = y0 + (y1 - y0) * i / steps;
        if (x < 0 || x >= MON_W || y < 0 || y >= MON_H) continue;
        uint8_t *p = buf + ((size_t)y * MON_W + (size_t)x) * MON_CH;
        p[0] = r; p[1] = g; p[2] = b;
    }
}

static void px_fill(uint8_t *buf, uint8_t r, uint8_t g, uint8_t b)
{
    px_rect(buf, 0, 0, MON_W, MON_H, r, g, b);
}

static const uint8_t TEXT_WHITE[3] = { 235, 238, 242 };
static const uint8_t TEXT_OUTLINE[3] = { 10, 12, 16 };

static void paint_clay_scene(uint8_t *buf, int ox, int oy, int w, int h)
{
    /* the clay viewport: gray world, grid floor converging, three clay boxes, horizon */
    px_rect(buf, ox, oy, w, h, 104, 108, 116);
    int horizon = oy + h * 55 / 100;
    px_rect(buf, ox, horizon, w, 1, 150, 154, 162);
    int vx = ox + w / 2;
    for (int i = -4; i <= 4; ++i)
        px_line(buf, vx + i * (w / 16), horizon, vx + i * (w / 5), oy + h - 1, MON_CLAYGRID_R, MON_CLAYGRID_G, MON_CLAYGRID_B);
    for (int i = 1; i <= 4; ++i) {
        int y = horizon + (oy + h - 1 - horizon) * i * i / 16;
        px_line(buf, ox, y, ox + w - 1, y, MON_CLAYGRID_R, MON_CLAYGRID_G, MON_CLAYGRID_B);
    }
    /* clay boxes: front face, darker top, side */
    static const int bx[3] = { 18, 46, 30 };
    static const int by[3] = { 52, 40, 62 };
    static const int bs[3] = { 22, 30, 16 };
    for (int i = 0; i < 3; ++i) {
        int x = ox + bx[i] * w / 160, y = oy + by[i] * h / 110, s = bs[i] * w / 160;
        if (s < 4) s = 4;
        int d = s / 4;
        px_rect(buf, x, y, s, s, 152, 152, 158);
        px_rect(buf, x - d, y - d, s, d, 118, 118, 126);
        px_rect(buf, x + s, y - d, d, s, 130, 130, 138);
    }
}

static void paint_state(Monitor *m, int state)
{
    uint8_t *buf = m->px[state];
    if (state == MON_CLAY) {
        paint_clay_scene(buf, 0, 0, MON_W, MON_H);
        px_rect(buf, 0, 0, MON_W, 16, 38, 42, 52);
        for (int i = 0; i < 4; ++i) px_rect(buf, 8 + i * 18, 5, 12, 6, 150, 156, 166);
        text_face_to_buffer(buf, MON_W, MON_H, "CLAY RENDER", 0.085f, 11.0f, TEXT_WHITE, TEXT_OUTLINE, 1);
    } else if (state == MON_EDIT) {
        px_fill(buf, MON_BG_R, MON_BG_G, MON_BG_B);
        paint_clay_scene(buf, 8, 8, 148, 100);
        px_rect(buf, 164, 8, 84, 100, 40, 46, 58);
        for (int i = 0; i < 3; ++i) {                       /* inspector sliders */
            int y = 24 + i * 26;
            px_rect(buf, 174, y, 64, 3, MON_GRID_R, MON_GRID_G, MON_GRID_B);
            px_rect(buf, 174 + (i * 23) % 44, y - 2, 6, 7, 190, 198, 210);
        }
        text_face_to_buffer(buf, MON_W, MON_H, "EDIT", 0.02f, 10.0f, TEXT_WHITE, TEXT_OUTLINE, 1);
        /* timeline: ruler, title track, main track, waveform lane, playhead */
        px_rect(buf, 8, 114, 240, 1, MON_GRID_R, MON_GRID_G, MON_GRID_B);
        for (int x = 16; x < 248; x += 16) px_rect(buf, x, 114, 1, 5, MON_RULER_R, MON_RULER_G, MON_RULER_B);
        px_rect(buf, 40, 122, 80, 9, 150, 130, 220);        /* V2 title clip */
        px_rect(buf, 16, 136, 94, 11, 80, 140, 210);        /* V1 clip */
        px_rect(buf, 118, 136, 92, 11, 80, 140, 210);       /* V1 clip */
        px_rect(buf, MON_LANE_X, MON_LANE_Y, MON_LANE_W, MON_LANE_H, MON_LANE_R, MON_LANE_G, MON_LANE_B);          /* A1 lane */
        for (int x = 10; x < 246; ++x) {
            float a = MON_WAVE_A * sinf((float)x * MON_WAVE_F) + 0.30f * sinf((float)x * 0.083f + 1.7f);
            int hh = (int)(8.0f * (0.25f + 0.75f * fabsf(a)));
            px_rect(buf, x, MON_WAVE_CY - hh, 1, hh * 2, MON_WAVE_R, MON_WAVE_G, MON_WAVE_B);
        }
        px_rect(buf, 102, 114, 2, 70, 226, 64, 64);         /* playhead */
    } else if (state == MON_EXPORT) {
        px_fill(buf, MON_BG_R, MON_BG_G, MON_BG_B);
        text_face_to_buffer(buf, MON_W, MON_H, "EXPORTING", 0.10f, 20.0f, TEXT_WHITE, TEXT_OUTLINE, 2);
        px_rect(buf, 28, 84, 200, 16, 20, 24, 30);
        px_rect(buf, 28, 84, 200, 16, MON_RULER_R, MON_RULER_G, MON_RULER_B);
        px_rect(buf, 30, 86, 122, 12, MON_OK_R, MON_OK_G, MON_OK_B);        /* 62% */
        text_face_to_buffer(buf, MON_W, MON_H, "62%", 0.52f, 26.0f, TEXT_WHITE, TEXT_OUTLINE, 2);
        px_rect(buf, MON_LANE_X, MON_LANE_Y, MON_LANE_W, MON_LANE_H, MON_LANE_R, MON_LANE_G, MON_LANE_B);
        for (int x = 10; x < 246; ++x) {
            float a = MON_WAVE_A * sinf((float)x * MON_WAVE_F);
            int hh = (int)(8.0f * (0.25f + 0.75f * fabsf(a)));
            px_rect(buf, x, MON_WAVE_CY - hh, 1, hh * 2, MON_WAVE_R, MON_WAVE_G, MON_WAVE_B);
        }
    } else { /* MON_UPLOAD */
        px_fill(buf, MON_BG_R, MON_BG_G, MON_BG_B);
        text_face_to_buffer(buf, MON_W, MON_H, "UPLOADED", 0.08f, 20.0f, TEXT_WHITE, TEXT_OUTLINE, 2);
        px_rect(buf, 28, 64, 200, 12, MON_RULER_R, MON_RULER_G, MON_RULER_B);
        px_rect(buf, 30, 66, 196, 8, 80, 165, 240);         /* 100% */
        text_face_to_buffer(buf, MON_W, MON_H, "VIEWS", 0.42f, 13.0f, TEXT_WHITE, TEXT_OUTLINE, 1);
        text_face_to_buffer(buf, MON_W, MON_H, "1,042", 0.52f, 40.0f, TEXT_WHITE, TEXT_OUTLINE, 2);
        /* the check mark */
        px_line(buf, 108, 158, 122, 172, MON_OK_R, MON_OK_G, MON_OK_B);
        px_line(buf, 109, 159, 123, 173, MON_OK_R, MON_OK_G, MON_OK_B);
        px_line(buf, 122, 172, 148, 146, MON_OK_R, MON_OK_G, MON_OK_B);
        px_line(buf, 123, 173, 149, 147, MON_OK_R, MON_OK_G, MON_OK_B);
    }
    m->tex[state].px = buf;
    m->tex[state].w = MON_W;
    m->tex[state].h = MON_H;
}

/* ------------------------------------------------------------------ build + draw */

Monitor *monitor_new(void)
{
    Monitor *m = (Monitor *)calloc(1, sizeof(Monitor));
    if (!m) return NULL;
    mesh_init(&m->body);
    /* stand + neck, then the CRT shell (beige, bevelled) and its charcoal bezel */
    mk_rbox(&m->body, v3(0, 0.03f, -0.02f), v3(0.30f, 0.03f, 0.22f), 0.008f, 3, MON_METAL_R, MON_METAL_G, MON_METAL_B);
    mk_rbox(&m->body, v3(0, 0.17f, -0.05f), v3(0.09f, 0.17f, 0.09f), 0.012f, 4, MON_METAL_R, MON_METAL_G, MON_METAL_B);
    mk_rbox(&m->body, v3(0, 0.62f, 0), v3(0.575f, 0.44f, 0.27f), 0.03f, 6, 196, 188, 168);
    mk_rbox(&m->body, v3(0, 0.66f, 0.235f), v3(0.52f, 0.38f, 0.06f), 0.02f, 5, 52, 54, 58);
    mk_rbox(&m->body, v3(0, 0.30f, 0.26f), v3(0.20f, 0.05f, 0.03f), 0.008f, 3, 150, 142, 126);
    for (int i = 0; i < MON_NSTATES; ++i) {
        m->px[i] = (uint8_t *)malloc((size_t)MON_W * MON_H * MON_CH);
        if (!m->px[i]) { monitor_free(m); return NULL; }
        paint_state(m, i);
    }
    return m;
}

void monitor_free(Monitor *m)
{
    if (!m) return;
    mesh_free(&m->body);
    for (int i = 0; i < MON_NSTATES; ++i) free(m->px[i]);
    free(m);
}

void monitor_draw(Frame *fr, Cam *cam, const Monitor *m, V3 pos, float yaw_degrees, float tilt_degrees,
                  int state, float scale)
{
    if (state < 0 || state >= MON_NSTATES) state = MON_CLAY;
    if (scale <= 0.05f) scale = 1.0f;
    M4 g = m4_mul(m4_trs(pos, yaw_degrees * MON_DEG2RAD, scale),
                  m4_rotx(-tilt_degrees * MON_DEG2RAD));
    draw_mesh_deferred(fr, cam, (Mesh *)&m->body, g, 0);
    /* the screen: corners in monitor-local space (top-left first, image order), carried by the group */
    const float scr_z = 0.30f; /* screen plane in monitor-local space */
    V3 local[4] = { v3(-0.49f, 1.01f, scr_z), v3(0.49f, 1.01f, scr_z),
                    v3(0.49f, 0.31f, scr_z), v3(-0.49f, 0.31f, scr_z) };
    V3 corners[4], nrm;
    for (int i = 0; i < 4; ++i) corners[i] = m4_point(g, local[i]);
    nrm = vsub(m4_point(g, v3(0, 0, 1)), m4_point(g, v3(0, 0, 0)));
    float nl = sqrtf(nrm.x * nrm.x + nrm.y * nrm.y + nrm.z * nrm.z);
    if (nl > 0.0f) { nrm.x /= nl; nrm.y /= nl; nrm.z /= nl; }
    float tint[3] = { 1.0f, 1.0f, 1.0f };
    tex_quad(fr, cam, &m->tex[state], corners, nrm, tint, 0);
}
