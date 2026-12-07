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

/* Gag tile dimensions and shared colours, named once (values unchanged): all four tiles
   share the 256 px width; heights are per tile. */
#define GAG_TILE_W    256  /* every gag tile's width (px) */
#define GAG_CHART_H   1024 /* height chart tile height */
#define GAG_SIGN_H    192  /* pocket sign tile height */
#define GAG_CAL_H     320  /* calendar tile height */
#define GAG_POSTER_H  336  /* wanted poster tile height */
#define GAG_CH        3    /* RGB channel stride */
#define GAG_RED_R     168  /* sign border / calendar band red */
#define GAG_RED_G     44
#define GAG_RED_B     38
#define GAG_SIGNPAPER_R 244  /* pocket-sign card white (fill + text outline) */
#define GAG_SIGNPAPER_G 242
#define GAG_SIGNPAPER_B 236
#define GAG_CHARTINK_R  44   /* height-chart ink (text + tick pixels) */
#define GAG_CHARTINK_G  44
#define GAG_CHARTINK_B  50
#define GAG_PAPER_R     238  /* wanted-poster aged paper (fill + text outline) */
#define GAG_PAPER_G     222
#define GAG_PAPER_B     182
#define GAG_POSTERINK_R 40   /* poster border ink */
#define GAG_POSTERINK_G 36
#define GAG_POSTERINK_B 30
/* film_gag.h contents inlined for the TU (single consumer pair: toon_props + probe) */

static Mesh g_box, g_red;
static int g_box_init = 0;
static Tex g_chart, g_sign, g_cal, g_poster;
static uint8_t g_chart_px[GAG_TILE_W * GAG_CHART_H * GAG_CH], g_sign_px[GAG_TILE_W * GAG_SIGN_H * GAG_CH], g_cal_px[GAG_TILE_W * GAG_CAL_H * GAG_CH], g_poster_px[GAG_TILE_W * GAG_POSTER_H * GAG_CH];
static int g_sign_n = -1;
static int g_gag_init = 0;

static void gg_fill(uint8_t *px, int n, int r, int g, int b)
{
    for (int i = 0; i < n; ++i) { px[i * GAG_CH] = (uint8_t)r; px[i * GAG_CH + 1] = (uint8_t)g; px[i * GAG_CH + 2] = (uint8_t)b; }
}

static void gg_paint_sign(int n)
{
    /* white card, red inset border, two text lines and the big count */
    gg_fill(g_sign_px, GAG_TILE_W * GAG_SIGN_H, GAG_SIGNPAPER_R, GAG_SIGNPAPER_G, GAG_SIGNPAPER_B);
    for (int y = 0; y < GAG_SIGN_H; ++y)
        for (int x = 0; x < GAG_TILE_W; ++x) {
            if (x < 10 || y < 10 || x >= 246 || y >= 182) {
                uint8_t *p = g_sign_px + ((size_t)y * GAG_TILE_W + (size_t)x) * GAG_CH;
                p[0] = GAG_RED_R; p[1] = GAG_RED_G; p[2] = GAG_RED_B;
            }
        }
    const uint8_t ink[3] = { 36, 36, 40 }, out[3] = { GAG_SIGNPAPER_R, GAG_SIGNPAPER_G, GAG_SIGNPAPER_B };
    text_face_to_buffer(g_sign_px, GAG_TILE_W, GAG_SIGN_H, "THINGS ONLY I", 0.24f, 24.0f, ink, out, 1);
    text_face_to_buffer(g_sign_px, GAG_TILE_W, GAG_SIGN_H, "CAN DO:", 0.46f, 24.0f, ink, out, 1);
    char buf[16];
    snprintf(buf, sizeof buf, ": %d", n);
    text_face_to_buffer(g_sign_px, GAG_TILE_W, GAG_SIGN_H, buf, 0.70f, 40.0f, ink, out, 2);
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
    gg_fill(g_chart_px, GAG_TILE_W * GAG_CHART_H, 242, 240, 232);
    const uint8_t ink[3] = { GAG_CHARTINK_R, GAG_CHARTINK_G, GAG_CHARTINK_B }, out[3] = { 242, 240, 232 };
    const int H = GAG_CHART_H;
    for (int inch = 0; inch <= 72; ++inch) {
        float fy = 1.0f - (float)inch / 73.0f;              /* tile row fraction (0 at bottom = 0 in) */
        int y = (int)(fy * (float)(H - 8)) + 4;
        int len = (inch % 12 == 0) ? 90 : (inch % 6 == 0) ? 60 : 34;
        if (inch == 0) len = 90;
        for (int x = 8; x < 8 + len; ++x)
            for (int t = 0; t < 3; ++t) {
                uint8_t *p = g_chart_px + ((size_t)(y + t) * GAG_TILE_W + (size_t)x) * GAG_CH;
                p[0] = GAG_CHARTINK_R; p[1] = GAG_CHARTINK_G; p[2] = GAG_CHARTINK_B;
            }
        if (inch % 12 == 0 && inch > 0) {
            char buf[8];
            snprintf(buf, sizeof buf, "%d", inch);
            text_face_to_buffer(g_chart_px, GAG_TILE_W, H, buf, fy + 0.006f, 21.0f, ink, out, 1);
        }
    }
    text_face_to_buffer(g_chart_px, GAG_TILE_W, H, "INCHES", 0.038f, 20.0f, ink, out, 1);
    g_chart.px = g_chart_px; g_chart.w = GAG_TILE_W; g_chart.h = H;
    gg_paint_sign(0);
    g_sign.px = g_sign_px; g_sign.w = GAG_TILE_W; g_sign.h = GAG_SIGN_H;
    /* calendar tile: big-day page (the text painter centres every line, so a 7x5 grid cannot be
       placed with it): red month band, the day huge, weekday + year under it */
    gg_fill(g_cal_px, GAG_TILE_W * GAG_CAL_H, 246, 244, 238);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < GAG_TILE_W; ++x) {
            uint8_t *pp = g_cal_px + ((size_t)y * GAG_TILE_W + (size_t)x) * GAG_CH;
            pp[0] = GAG_RED_R; pp[1] = GAG_RED_G; pp[2] = GAG_RED_B;
        }
    const uint8_t wh[3] = { 250, 248, 244 };
    text_face_to_buffer(g_cal_px, GAG_TILE_W, GAG_CAL_H, "DECEMBER", 0.09f, 26.0f, wh, (const uint8_t[]){ GAG_RED_R, GAG_RED_G, GAG_RED_B }, 1);
    text_face_to_buffer(g_cal_px, GAG_TILE_W, GAG_CAL_H, "17", 0.52f, 110.0f, ink, out, 2);
    text_face_to_buffer(g_cal_px, GAG_TILE_W, GAG_CAL_H, "THURSDAY", 0.82f, 21.0f, ink, out, 1);
    text_face_to_buffer(g_cal_px, GAG_TILE_W, GAG_CAL_H, "2026", 0.93f, 15.0f, ink, out, 1);
    g_cal.px = g_cal_px; g_cal.w = GAG_TILE_W; g_cal.h = GAG_CAL_H;
    /* wanted-poster tile (parody batch 6 hand insert): researched layout — WANTED headline,
       DEAD OR ALIVE under it, framed portrait centre, name, REWARD large at the foot, double
       border on aged paper. The portrait is a flat silhouette plate (head + shoulders). */
    gg_fill(g_poster_px, GAG_TILE_W * GAG_POSTER_H, GAG_PAPER_R, GAG_PAPER_G, GAG_PAPER_B);
    for (int b = 0; b < 2; ++b) {
        const int m0 = 6 + b * 7, m1 = GAG_TILE_W - 7 - b * 7, t0 = 6 + b * 7, t1 = GAG_POSTER_H - 7 - b * 7;
        for (int x = m0; x < m1; ++x)
            for (int t = 0; t < 3; ++t) {
                uint8_t *p0 = g_poster_px + ((size_t)(t0 + t) * GAG_TILE_W + x) * GAG_CH;
                uint8_t *p1 = g_poster_px + ((size_t)(t1 - t) * GAG_TILE_W + x) * GAG_CH;
                p0[0] = GAG_POSTERINK_R; p0[1] = GAG_POSTERINK_G; p0[2] = GAG_POSTERINK_B; p1[0] = GAG_POSTERINK_R; p1[1] = GAG_POSTERINK_G; p1[2] = GAG_POSTERINK_B;
            }
        for (int y = t0; y < t1; ++y)
            for (int t = 0; t < 3; ++t) {
                uint8_t *p0 = g_poster_px + ((size_t)y * GAG_TILE_W + m0 + t) * GAG_CH;
                uint8_t *p1 = g_poster_px + ((size_t)y * GAG_TILE_W + m1 - 1 - t) * GAG_CH;
                p0[0] = GAG_POSTERINK_R; p0[1] = GAG_POSTERINK_G; p0[2] = GAG_POSTERINK_B; p1[0] = GAG_POSTERINK_R; p1[1] = GAG_POSTERINK_G; p1[2] = GAG_POSTERINK_B;
            }
    }
    const uint8_t paper[3] = { GAG_PAPER_R, GAG_PAPER_G, GAG_PAPER_B };
    text_face_to_buffer(g_poster_px, GAG_TILE_W, GAG_POSTER_H, "WANTED", 0.095f, 42.0f, ink, paper, 2);
    text_face_to_buffer(g_poster_px, GAG_TILE_W, GAG_POSTER_H, "DEAD OR ALIVE", 0.215f, 17.0f, ink, paper, 1);
    for (int y = 128; y < 228; ++y)          /* portrait box: sepia plate, ink frame */
        for (int x = 62; x < 194; ++x) {
            uint8_t *pp = g_poster_px + ((size_t)y * GAG_TILE_W + x) * GAG_CH;
            const int edge = (x < 66 || x >= 190 || y < 132 || y >= 224);
            if (edge) { pp[0] = GAG_POSTERINK_R; pp[1] = GAG_POSTERINK_G; pp[2] = GAG_POSTERINK_B; }
            else { pp[0] = 150; pp[1] = 130; pp[2] = 102; }
        }
    for (int y = 196; y < 224; ++y)          /* shoulders */
        for (int x = 82; x < 174; ++x) {
            uint8_t *pp = g_poster_px + ((size_t)y * GAG_TILE_W + x) * GAG_CH;
            pp[0] = 110; pp[1] = 92; pp[2] = 74;
        }
    for (int y = 140; y < 196; ++y) {        /* hair cap + simple face cues so the plate reads as a portrait */
        for (int x = 100; x < 156; ++x) {
            const float dx = (float)x - 128.0f, dy = (float)y - 168.0f;
            const float d2 = dx * dx + dy * dy;
            uint8_t *pp = g_poster_px + ((size_t)y * GAG_TILE_W + x) * GAG_CH;
            if (d2 < 26.0f * 26.0f && dy < -6.0f) { pp[0] = 74; pp[1] = 58; pp[2] = 44; }
            if ((x >= 114 && x < 122 && y >= 168 && y < 172) || (x >= 134 && x < 142 && y >= 168 && y < 172)) { pp[0] = 30; pp[1] = 26; pp[2] = 22; }
            if (x >= 120 && x < 136 && y >= 182 && y < 186) { pp[0] = 52; pp[1] = 40; pp[2] = 34; }
        }
    }
    text_face_to_buffer(g_poster_px, GAG_TILE_W, GAG_POSTER_H, "THE CAPTAIN", 0.745f, 23.0f, ink, paper, 1);
    text_face_to_buffer(g_poster_px, GAG_TILE_W, GAG_POSTER_H, "REWARD", 0.835f, 18.0f, ink, paper, 1);
    text_face_to_buffer(g_poster_px, GAG_TILE_W, GAG_POSTER_H, "10,000,000", 0.915f, 27.0f, ink, paper, 2);
    g_poster.px = g_poster_px; g_poster.w = GAG_TILE_W; g_poster.h = GAG_POSTER_H;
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

void film_gag_poster(Frame *f, Cam *cam, V3 pos, float yaw)
{
    gg_init();
    gg_card(f, cam, &g_poster, pos, yaw, 0.44f, 0.58f, 0, 0, 0);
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
