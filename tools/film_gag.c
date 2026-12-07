/* film_gag — scale-gag insert props (GAPS section G, @Rebel_Roblox 2129195771086230009):
   the height chart (tick every inch, numbered every foot — the wall growth-chart convention),
   the pocket-sign payoff ("THINGS ONLY I CAN DO:" with a count that goes 0 -> 1), and a
   calendar insert (month grid, one date circled). Each is a backing box + a painted tile on
   the wu_tex quad, framed as an insert shot would be. Drawn by toon_props staging. */
#include "film_sets.h"
#include "film_gag.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* film_gag.h contents inlined for the TU (single consumer pair: toon_props + probe) */

static Mesh g_box, g_red;
static int g_box_init = 0;
static Tex g_chart, g_sign, g_cal;
static uint8_t g_chart_px[256 * 1024 * 3], g_sign_px[256 * 192 * 3], g_cal_px[256 * 320 * 3];
static int g_sign_n = -1;
static int g_gag_init = 0;

static void gg_fill(uint8_t *px, int n, int r, int g, int b)
{
    for (int i = 0; i < n; ++i) { px[i * 3] = (uint8_t)r; px[i * 3 + 1] = (uint8_t)g; px[i * 3 + 2] = (uint8_t)b; }
}

static void gg_paint_sign(int n)
{
    /* white card, red inset border, two text lines and the big count */
    gg_fill(g_sign_px, 256 * 192, 244, 242, 236);
    for (int y = 0; y < 192; ++y)
        for (int x = 0; x < 256; ++x) {
            if (x < 10 || y < 10 || x >= 246 || y >= 182) {
                uint8_t *p = g_sign_px + ((size_t)y * 256 + (size_t)x) * 3;
                p[0] = 168; p[1] = 44; p[2] = 38;
            }
        }
    const uint8_t ink[3] = { 36, 36, 40 }, out[3] = { 244, 242, 236 };
    text_face_to_buffer(g_sign_px, 256, 192, "THINGS ONLY I", 0.24f, 24.0f, ink, out, 1);
    text_face_to_buffer(g_sign_px, 256, 192, "CAN DO:", 0.46f, 24.0f, ink, out, 1);
    char buf[16];
    snprintf(buf, sizeof buf, ": %d", n);
    text_face_to_buffer(g_sign_px, 256, 192, buf, 0.70f, 40.0f, ink, out, 2);
    g_sign_n = n;
}

static void gg_init(void)
{
    if (g_gag_init) return;
    g_gag_init = 1;
    mesh_init(&g_box);
    mesh_init(&g_red);
    mk_rbox(&g_box, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0.004f, 1, 200, 196, 188);   /* unit backing, scaled per draw */
    mk_rbox(&g_red, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0.004f, 1, 196, 40, 34);      /* chart marker tab */
    /* height chart tile: 0..72 in over the tile height, tick each inch, longer each 6, numbered each foot */
    gg_fill(g_chart_px, 256 * 1024, 242, 240, 232);
    const uint8_t ink[3] = { 44, 44, 50 }, out[3] = { 242, 240, 232 };
    const int H = 1024;
    for (int inch = 0; inch <= 72; ++inch) {
        float fy = 1.0f - (float)inch / 73.0f;              /* tile row fraction (0 at bottom = 0 in) */
        int y = (int)(fy * (float)(H - 8)) + 4;
        int len = (inch % 12 == 0) ? 90 : (inch % 6 == 0) ? 60 : 34;
        if (inch == 0) len = 90;
        for (int x = 8; x < 8 + len; ++x)
            for (int t = 0; t < 3; ++t) {
                uint8_t *p = g_chart_px + ((size_t)(y + t) * 256 + (size_t)x) * 3;
                p[0] = 44; p[1] = 44; p[2] = 50;
            }
        if (inch % 12 == 0 && inch > 0) {
            char buf[8];
            snprintf(buf, sizeof buf, "%d", inch);
            text_face_to_buffer(g_chart_px, 256, H, buf, fy + 0.006f, 21.0f, ink, out, 1);
        }
    }
    text_face_to_buffer(g_chart_px, 256, H, "INCHES", 0.038f, 20.0f, ink, out, 1);
    g_chart.px = g_chart_px; g_chart.w = 256; g_chart.h = H;
    gg_paint_sign(0);
    g_sign.px = g_sign_px; g_sign.w = 256; g_sign.h = 192;
    /* calendar tile: big-day page (the text painter centres every line, so a 7x5 grid cannot be
       placed with it): red month band, the day huge, weekday + year under it */
    gg_fill(g_cal_px, 256 * 320, 246, 244, 238);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 256; ++x) {
            uint8_t *pp = g_cal_px + ((size_t)y * 256 + (size_t)x) * 3;
            pp[0] = 168; pp[1] = 44; pp[2] = 38;
        }
    const uint8_t wh[3] = { 250, 248, 244 };
    text_face_to_buffer(g_cal_px, 256, 320, "DECEMBER", 0.09f, 26.0f, wh, (const uint8_t[]){ 168, 44, 38 }, 1);
    text_face_to_buffer(g_cal_px, 256, 320, "17", 0.52f, 110.0f, ink, out, 2);
    text_face_to_buffer(g_cal_px, 256, 320, "THURSDAY", 0.82f, 21.0f, ink, out, 1);
    text_face_to_buffer(g_cal_px, 256, 320, "2026", 0.93f, 15.0f, ink, out, 1);
    g_cal.px = g_cal_px; g_cal.w = 256; g_cal.h = 320;
}

static void gg_card(Frame *f, Cam *cam, const Tex *t, V3 pos, float yaw, float w, float h, float back_r, float back_g, float back_b)
{
    /* backing box (unit mesh scaled: m4 from basis so the card faces (sin yaw, cos yaw)) */
    float sy = sinf(yaw), cy = cosf(yaw);
    M4 m = m4_identity();
    m.m[0] = cy * w; m.m[1] = 0; m.m[2] = sy * 0.05f; m.m[3] = pos.x;
    m.m[4] = 0; m.m[5] = h; m.m[6] = 0; m.m[7] = pos.y;
    m.m[8] = -sy * w; m.m[9] = 0; m.m[10] = cy * 0.05f; m.m[11] = pos.z;
    /* tint the shared unit mesh per use is not possible (colour baked): the backing draws in its
       baked warm grey for every card; borders live in the tiles */
    (void)back_r; (void)back_g; (void)back_b;
    draw_mesh_deferred(f, cam, &g_box, m, 0);
    V3 rx = v3(cy, 0, -sy), nz = v3(sy, 0, cy);
    V3 c = v3(pos.x + nz.x * 0.032f, pos.y, pos.z + nz.z * 0.032f);
    V3 q[4] = { v3(c.x - rx.x * w * 0.5f, c.y + h * 0.5f, c.z - rx.z * w * 0.5f),
                v3(c.x + rx.x * w * 0.5f, c.y + h * 0.5f, c.z + rx.z * w * 0.5f),
                v3(c.x + rx.x * w * 0.5f, c.y - h * 0.5f, c.z + rx.z * w * 0.5f),
                v3(c.x - rx.x * w * 0.5f, c.y - h * 0.5f, c.z - rx.z * w * 0.5f) };
    static const float one3[3] = { 1.0f, 1.0f, 1.0f };
    tex_quad(f, cam, t, q, nz, one3, 1);
}

void film_gag_chart(Frame *f, Cam *cam, V3 pos, float yaw, float inches)
{
    gg_init();
    float h = 1.9f;
    gg_card(f, cam, &g_chart, v3(pos.x, pos.y + h * 0.5f, pos.z), yaw, 0.55f, h, 0, 0, 0);
    /* red marker tab at the measured height */
    float mh = inches * 0.0254f;
    if (mh > 0.02f && mh < h - 0.02f) {
        float sy = sinf(yaw), cy = cosf(yaw);
        V3 rx = v3(cy, 0, -sy);
        V3 mp = v3(pos.x + rx.x * 0.30f, pos.y + mh, pos.z + rx.z * 0.30f);
        M4 m = m4_identity();
        m.m[0] = cy * 0.16f; m.m[2] = sy * 0.03f; m.m[3] = mp.x;
        m.m[5] = 0.045f; m.m[7] = mp.y;
        m.m[8] = -sy * 0.16f; m.m[10] = cy * 0.03f; m.m[11] = mp.z;
        (void)inches;
        draw_mesh_deferred(f, cam, &g_red, m, 0);
    }
}

void film_gag_sign(Frame *f, Cam *cam, V3 pos, float yaw, int n)
{
    gg_init();
    if (n != g_sign_n) gg_paint_sign(n);
    gg_card(f, cam, &g_sign, pos, yaw, 0.38f, 0.26f, 0, 0, 0);
}

void film_gag_calendar(Frame *f, Cam *cam, V3 pos, float yaw)
{
    gg_init();
    gg_card(f, cam, &g_cal, v3(pos.x, pos.y + 0.34f, pos.z), yaw, 0.46f, 0.58f, 0, 0, 0);
}
