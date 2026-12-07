/* film_classroom — WU_SET_CLASSROOM: a dressed classroom (GAPS section G, measured from
   @Rebel_Roblox 2129408545238196687 second half: chalkboard spelling list, class-rules poster,
   wall clock, desk rows facing the board).
   Layout from published classroom dimensions: room 7.6-10 m deep, board bottom ~0.9 m, pupil
   desks 0.60 x 0.45 m in rows on ~0.95 m pitch, 60+ cm aisles. The room runs down -Z like every
   other set: board on the far wall, desks facing it, camera behind the desks.
   Shell + furniture are one baked mesh drawn deferred; the three legible surfaces (chalkboard,
   rules poster, clock) are painted RGB tiles presented with tex_quad on the far wall, the same
   primitive as the monitor screen. */
#include "film_sets.h"
#include "film_sets_priv.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include "../src/wu_tex.h"
#include "../src/wu_text.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CR_W 5.0f      /* half width: 10 m room */
#define CR_H 3.1f      /* ceiling height */
#define CR_Z0 2.5f     /* near wall behind the camera */
#define CR_Z1 -9.0f    /* board wall */
#define CR_BOARD_Z -8.90f
#define CR_TAUF 6.2831853f /* full circle: clock hand angles */
#define CR_HALFF 0.5f /* halving: centres + rbox half-extents */
/* Tile sizes and shared construction constants (values unchanged): each wall tile's pixel
   dimensions, the clock's centre/radius reference, the rbox corner radius used by every
   shell/desk box, and the RGB channel stride. */
#define CR_BOARD_W   512   /* chalkboard tile */
#define CR_BOARD_H   256
#define CR_POSTER_W  256   /* rules poster tile */
#define CR_POSTER_H  384
#define CR_CLOCK_PX  256   /* clock tile (square) */
#define CR_WOOD_R    96    /* board frame + tray wood */
#define CR_WOOD_G    74
#define CR_WOOD_B    52
#define CR_LEG_R     96    /* pupil desk legs */
#define CR_LEG_G     96
#define CR_LEG_B     100
#define CR_TDESK_R   112   /* teacher desk side panels */
#define CR_TDESK_G   84
#define CR_TDESK_B   54
#define CR_WINBAR_R  220   /* window cross bars */
#define CR_WINBAR_G  220
#define CR_WINBAR_B  214
#define CR_CLOCK_C   128.0f /* clock face centre (px) */
#define CR_RBOX_R    0.004f /* corner radius on every shell/desk box */
#define CR_CH        3     /* RGB channel stride */

static Mesh g_shell, g_desk;
static Tex g_white; static uint8_t g_white_px[16 * 16 * CR_CH];   /* ceiling tile */
static Tex g_board, g_poster, g_clock;
static uint8_t g_board_px[CR_BOARD_W * CR_BOARD_H * CR_CH], g_poster_px[CR_POSTER_W * CR_POSTER_H * CR_CH], g_clock_px[CR_CLOCK_PX * CR_CLOCK_PX * CR_CH];
static int g_cr_init = 0;

static void cr_fill(uint8_t *px, int w, int h, int r, int g, int b)
{
    for (int i = 0; i < w * h; ++i) { px[i * CR_CH] = (uint8_t)r; px[i * CR_CH + 1] = (uint8_t)g; px[i * CR_CH + 2] = (uint8_t)b; }
}

static void cr_line(uint8_t *px, int w, int h, float x0, float y0, float x1, float y1, int r, int g, int b, int rad)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    int n = (int)(len * 2.0f) + 1;
    for (int i = 0; i <= n; ++i) {
        int cx = (int)(x0 + dx * (float)i / (float)(n ? n : 1) + 0.5f);
        int cy = (int)(y0 + dy * (float)i / (float)(n ? n : 1) + 0.5f);
        for (int oy = -rad; oy <= rad; ++oy)
            for (int ox = -rad; ox <= rad; ++ox) {
                int X = cx + ox, Y = cy + oy;
                if (X < 0 || Y < 0 || X >= w || Y >= h) continue;
                uint8_t *p = px + ((size_t)Y * (size_t)w + (size_t)X) * CR_CH;
                p[0] = (uint8_t)r; p[1] = (uint8_t)g; p[2] = (uint8_t)b;
            }
    }
}

static void cr_init(void)
{
    if (g_cr_init) return;
    g_cr_init = 1;
    mesh_init(&g_shell);
    /* floor slab (top at y=0.02 over the dispatch ground strips), walls, ceiling */
    mk_rbox(&g_shell, v3(0, -0.01f, (CR_Z0 + CR_Z1) * CR_HALFF), v3((CR_W * 2) * CR_HALFF, (0.06f) * CR_HALFF, (CR_Z0 - CR_Z1) * CR_HALFF), CR_RBOX_R, 1, 146, 120, 92);
    mk_rbox(&g_shell, v3(0, CR_H * CR_HALFF, CR_Z1 - 0.05f), v3((CR_W * 2) * CR_HALFF, (CR_H) * CR_HALFF, (0.1f) * CR_HALFF), CR_RBOX_R, 1, 196, 192, 168);       /* board wall */
    mk_rbox(&g_shell, v3(-CR_W, CR_H * CR_HALFF, (CR_Z0 + CR_Z1) * CR_HALFF), v3((0.1f) * CR_HALFF, (CR_H) * CR_HALFF, (CR_Z0 - CR_Z1) * CR_HALFF), CR_RBOX_R, 1, 188, 198, 196); /* window wall */
    mk_rbox(&g_shell, v3(CR_W, CR_H * CR_HALFF, (CR_Z0 + CR_Z1) * CR_HALFF), v3((0.1f) * CR_HALFF, (CR_H) * CR_HALFF, (CR_Z0 - CR_Z1) * CR_HALFF), CR_RBOX_R, 1, 192, 190, 172);
    cr_fill(g_white_px, 16, 16, 238, 236, 228);
    g_white.px = g_white_px; g_white.w = 16; g_white.h = 16;
    /* wainscot band on the board wall (the lower band every classroom paint scheme has) */
    mk_rbox(&g_shell, v3(0, 0.45f, CR_Z1 + 0.02f), v3((CR_W * 2) * CR_HALFF, (0.9f) * CR_HALFF, (0.04f) * CR_HALFF), CR_RBOX_R, 1, 118, 140, 132);
    /* board frame + tray */
    mk_rbox(&g_shell, v3(0, 1.47f, CR_BOARD_Z - 0.04f), v3((4.5f) * CR_HALFF, (1.62f) * CR_HALFF, (0.06f) * CR_HALFF), CR_RBOX_R, 1, CR_WOOD_R, CR_WOOD_G, CR_WOOD_B);
    mk_rbox(&g_shell, v3(0, 0.68f, CR_BOARD_Z + 0.06f), v3((4.5f) * CR_HALFF, (0.05f) * CR_HALFF, (0.18f) * CR_HALFF), CR_RBOX_R, 1, CR_WOOD_R, CR_WOOD_G, CR_WOOD_B);
    /* windows: bright slabs + cross bars on the left wall */
    for (int i = 0; i < 3; ++i) {
        float wz = -2.0f - (float)i * 3.0f;
        mk_rbox(&g_shell, v3(-CR_W + 0.06f, 1.85f, wz), v3((0.06f) * CR_HALFF, (1.9f) * CR_HALFF, (1.7f) * CR_HALFF), CR_RBOX_R, 1, 205, 225, 242);
        mk_rbox(&g_shell, v3(-CR_W + 0.10f, 1.85f, wz), v3((0.05f) * CR_HALFF, (0.07f) * CR_HALFF, (1.7f) * CR_HALFF), CR_RBOX_R, 1, CR_WINBAR_R, CR_WINBAR_G, CR_WINBAR_B);
        mk_rbox(&g_shell, v3(-CR_W + 0.10f, 1.85f, wz), v3((0.05f) * CR_HALFF, (1.9f) * CR_HALFF, (0.07f) * CR_HALFF), CR_RBOX_R, 1, CR_WINBAR_R, CR_WINBAR_G, CR_WINBAR_B);
    }
    /* teacher desk at the front-left */
    mk_rbox(&g_shell, v3(-2.9f, 0.74f, -6.9f), v3((1.5f) * CR_HALFF, (0.05f) * CR_HALFF, (0.75f) * CR_HALFF), CR_RBOX_R, 1, 128, 96, 62);
    mk_rbox(&g_shell, v3(-3.55f, 0.36f, -6.9f), v3((0.06f) * CR_HALFF, (0.72f) * CR_HALFF, (0.7f) * CR_HALFF), CR_RBOX_R, 1, CR_TDESK_R, CR_TDESK_G, CR_TDESK_B);
    mk_rbox(&g_shell, v3(-2.25f, 0.36f, -6.9f), v3((0.06f) * CR_HALFF, (0.72f) * CR_HALFF, (0.7f) * CR_HALFF), CR_RBOX_R, 1, CR_TDESK_R, CR_TDESK_G, CR_TDESK_B);

    /* one pupil desk + chair, authored at origin facing -Z (drawn 12x by translation) */
    mesh_init(&g_desk);
    mk_rbox(&g_desk, v3(0, 0.72f, 0), v3((0.60f) * CR_HALFF, (0.04f) * CR_HALFF, (0.45f) * CR_HALFF), CR_RBOX_R, 1, 150, 116, 76);          /* top */
    mk_rbox(&g_desk, v3(0, 0.52f, -0.18f), v3((0.56f) * CR_HALFF, (0.36f) * CR_HALFF, (0.04f) * CR_HALFF), CR_RBOX_R, 1, 132, 100, 64);     /* modesty panel */
    mk_rbox(&g_desk, v3(-0.26f, 0.35f, 0.18f), v3((0.05f) * CR_HALFF, (0.70f) * CR_HALFF, (0.05f) * CR_HALFF), CR_RBOX_R, 1, CR_LEG_R, CR_LEG_G, CR_LEG_B);  /* legs */
    mk_rbox(&g_desk, v3(0.26f, 0.35f, 0.18f), v3((0.05f) * CR_HALFF, (0.70f) * CR_HALFF, (0.05f) * CR_HALFF), CR_RBOX_R, 1, CR_LEG_R, CR_LEG_G, CR_LEG_B);
    mk_rbox(&g_desk, v3(-0.26f, 0.35f, -0.18f), v3((0.05f) * CR_HALFF, (0.70f) * CR_HALFF, (0.05f) * CR_HALFF), CR_RBOX_R, 1, CR_LEG_R, CR_LEG_G, CR_LEG_B);
    mk_rbox(&g_desk, v3(0.26f, 0.35f, -0.18f), v3((0.05f) * CR_HALFF, (0.70f) * CR_HALFF, (0.05f) * CR_HALFF), CR_RBOX_R, 1, CR_LEG_R, CR_LEG_G, CR_LEG_B);
    mk_rbox(&g_desk, v3(0, 0.44f, 0.62f), v3((0.42f) * CR_HALFF, (0.04f) * CR_HALFF, (0.40f) * CR_HALFF), CR_RBOX_R, 1, 110, 92, 70);        /* chair seat (behind the desk) */
    mk_rbox(&g_desk, v3(0, 0.78f, 0.82f), v3((0.42f) * CR_HALFF, (0.55f) * CR_HALFF, (0.04f) * CR_HALFF), CR_RBOX_R, 1, 110, 92, 70);        /* chair back */

    /* chalkboard tile: dark green, title + spelling list in chalk white */
    cr_fill(g_board_px, CR_BOARD_W, CR_BOARD_H, 34, 64, 50);
    const uint8_t chalk[3] = { 238, 240, 235 }, chalk_out[3] = { 30, 58, 45 };
    text_face_to_buffer(g_board_px, CR_BOARD_W, CR_BOARD_H, "SPELLING", 0.13f, 30.0f, chalk, chalk_out, 2);
    text_face_to_buffer(g_board_px, CR_BOARD_W, CR_BOARD_H, "because   different", 0.36f, 23.0f, chalk, chalk_out, 2);
    text_face_to_buffer(g_board_px, CR_BOARD_W, CR_BOARD_H, "quiet   beautiful", 0.54f, 23.0f, chalk, chalk_out, 2);
    text_face_to_buffer(g_board_px, CR_BOARD_W, CR_BOARD_H, "their   through", 0.72f, 23.0f, chalk, chalk_out, 2);
    text_face_to_buffer(g_board_px, CR_BOARD_W, CR_BOARD_H, "friday: test!", 0.89f, 20.0f, chalk, chalk_out, 2);
    g_board.px = g_board_px; g_board.w = CR_BOARD_W; g_board.h = CR_BOARD_H;

    /* rules poster tile: paper, dark ink */
    cr_fill(g_poster_px, CR_POSTER_W, CR_POSTER_H, 238, 232, 208);
    const uint8_t ink[3] = { 42, 42, 46 }, ink_out[3] = { 238, 232, 208 };
    const uint8_t red[3] = { 168, 44, 38 };
    text_face_to_buffer(g_poster_px, CR_POSTER_W, CR_POSTER_H, "CLASS RULES", 0.09f, 21.0f, red, ink_out, 1);
    text_face_to_buffer(g_poster_px, CR_POSTER_W, CR_POSTER_H, "1. LISTEN", 0.26f, 20.0f, ink, ink_out, 1);
    text_face_to_buffer(g_poster_px, CR_POSTER_W, CR_POSTER_H, "2. BE KIND", 0.41f, 20.0f, ink, ink_out, 1);
    text_face_to_buffer(g_poster_px, CR_POSTER_W, CR_POSTER_H, "3. TRY HARD", 0.56f, 20.0f, ink, ink_out, 1);
    text_face_to_buffer(g_poster_px, CR_POSTER_W, CR_POSTER_H, "4. SHARE", 0.71f, 20.0f, ink, ink_out, 1);
    text_face_to_buffer(g_poster_px, CR_POSTER_W, CR_POSTER_H, "5. TIDY UP", 0.86f, 20.0f, ink, ink_out, 1);
    g_poster.px = g_poster_px; g_poster.w = CR_POSTER_W; g_poster.h = CR_POSTER_H;

    /* clock tile: white face, rim, ticks, hands at 9:05 */
    cr_fill(g_clock_px, CR_CLOCK_PX, CR_CLOCK_PX, 60, 60, 66);
    for (int y = 0; y < CR_CLOCK_PX; ++y)
        for (int x = 0; x < CR_CLOCK_PX; ++x) {
            float dx = (float)x - CR_CLOCK_C, dy = (float)y - CR_CLOCK_C;
            float rr = sqrtf(dx * dx + dy * dy);
            if (rr > 118.0f) continue;
            uint8_t *pp = g_clock_px + ((size_t)y * CR_CLOCK_PX + (size_t)x) * CR_CH;
            if (rr > 108.0f) { pp[0] = 44; pp[1] = 44; pp[2] = 50; }
            else { pp[0] = 240; pp[1] = 238; pp[2] = 230; }
        }
    for (int i = 0; i < 12; ++i) {
        float a = (float)i * 0.5235988f;
        float x0 = CR_CLOCK_C + sinf(a) * 92.0f, y0 = CR_CLOCK_C - cosf(a) * 92.0f;
        float x1 = CR_CLOCK_C + sinf(a) * 104.0f, y1 = CR_CLOCK_C - cosf(a) * 104.0f;
        cr_line(g_clock_px, CR_CLOCK_PX, CR_CLOCK_PX, x0, y0, x1, y1, 44, 44, 50, 2);
    }
    {
        float ha = (9.0f + 5.0f / 60.0f) / 12.0f * CR_TAUF;   /* hour hand */
        float ma = 5.0f / 60.0f * CR_TAUF;                    /* minute hand */
        cr_line(g_clock_px, CR_CLOCK_PX, CR_CLOCK_PX, CR_CLOCK_C, CR_CLOCK_C, CR_CLOCK_C + sinf(ha) * 58.0f, CR_CLOCK_C - cosf(ha) * 58.0f, 44, 44, 50, 4);
        cr_line(g_clock_px, CR_CLOCK_PX, CR_CLOCK_PX, CR_CLOCK_C, CR_CLOCK_C, CR_CLOCK_C + sinf(ma) * 88.0f, CR_CLOCK_C - cosf(ma) * 88.0f, 44, 44, 50, 3);
        cr_line(g_clock_px, CR_CLOCK_PX, CR_CLOCK_PX, CR_CLOCK_C, CR_CLOCK_C, CR_CLOCK_C, CR_CLOCK_C, 168, 44, 38, 5);
    }
    g_clock.px = g_clock_px; g_clock.w = CR_CLOCK_PX; g_clock.h = CR_CLOCK_PX;
}

static void cr_quad(Frame *f, Cam *cam, const Tex *t, V3 c, float w, float h)
{
    /* corner order (0,0),(1,0),(1,1),(0,1): top-left, top-right, bottom-right, bottom-left */
    V3 q[4] = { v3(c.x - w * CR_HALFF, c.y + h * CR_HALFF, c.z), v3(c.x + w * CR_HALFF, c.y + h * CR_HALFF, c.z),
                v3(c.x + w * CR_HALFF, c.y - h * CR_HALFF, c.z), v3(c.x - w * CR_HALFF, c.y - h * CR_HALFF, c.z) };
    static const float one3[3] = { 1.0f, 1.0f, 1.0f };
    tex_quad(f, cam, t, q, v3(0, 0, 1), one3, 1);
}

void film_classroom_build(Frame *f, Cam *cam, const FilmShot *shot, FilmSets *s,
                          float local, float dur, const float glow_gain[3], const Mesh *extra,
                          V3 extra_pos, int night)
{
    (void)shot; (void)s; (void)local; (void)dur; (void)glow_gain; (void)extra; (void)extra_pos; (void)night;
    cr_init();
    draw_mesh_deferred(f, cam, &g_shell, m4_identity(), 0);
    {   /* ceiling as a tex quad with an UP normal: a down-facing deferred normal only ever sees
           ground ambient and reads as a black void band across the top of every wide shot */
        static const float one3[3] = { 1.0f, 1.0f, 1.0f };
        float znear = cam->eye.z - 0.5f;   /* tex_tri rejects any triangle crossing the eye plane (no near clip) */
        if (znear > CR_Z0) znear = CR_Z0;
        V3 cq[4] = { v3(-CR_W, CR_H, CR_Z1), v3(CR_W, CR_H, CR_Z1), v3(CR_W, CR_H, znear), v3(-CR_W, CR_H, znear) };
        tex_quad(f, cam, &g_white, cq, v3(0, 1, 0), one3, 1);
    }
    /* desk rows: 4 rows x 3 columns on 0.95 m pitch down the room, aisles between columns */
    for (int r = 0; r < 4; ++r)
        for (int col = 0; col < 3; ++col) {
            float dx = -2.4f + (float)col * 2.4f;
            float dz = -1.4f - (float)r * 1.55f;
            draw_mesh_deferred(f, cam, &g_desk, m4_trs(v3(dx, 0.02f, dz), 0.0f, 1.0f), 0);
        }
    cr_quad(f, cam, &g_board, v3(0, 1.47f, CR_BOARD_Z), 4.3f, 1.45f);
    cr_quad(f, cam, &g_clock, v3(0, 2.62f, CR_BOARD_Z + 0.02f), 0.58f, 0.58f);
    cr_quad(f, cam, &g_poster, v3(3.35f, 1.62f, CR_BOARD_Z + 0.02f), 0.72f, 1.08f);
}
