/* film_keyboard — see film_keyboard.h. */
#include "film_keyboard.h"
#include "../src/wu_render.h"   /* draw_mesh_deferred */

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Keycap geometry shared by keycap() and the inline spacebar (values unchanged). */
#define KB_KEY_WF   0.92f     /* cap width factor of pitch */
#define KB_KEY_HD_F 0.46f     /* cap half-depth as a fraction of pitch */
#define KB_KEY_HH   0.0175f   /* cap half-height (centre offset = half-height) */
#define KB_KEY_R    0.006f    /* cap corner radius */
#define KB_CAP_BASE 0.050f    /* cap base height above the case */
#define KB_SPACE_U  6.25f     /* spacebar slot width in units */
#define KB_DEG2RAD  0.017453292f

/* layout rows in units, back row first (ANSI main block, 15u wide). 0 = the spacebar's slot. */
static const float ROW_FN[15] = { 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1 };
static const float ROW_NUM[14] = { 1,1,1,1,1,1,1,1,1,1,1,1,1,2 };
static const float ROW_TAB[14] = { 1.5f,1,1,1,1,1,1,1,1,1,1,1,1,1.5f };
static const float ROW_CAPS[13] = { 1.75f,1,1,1,1,1,1,1,1,1,1,1,2.25f };
static const float ROW_SHIFT[12] = { 2.25f,1,1,1,1,1,1,1,1,1,1,2.75f };
static const float ROW_BOT[8] = { 1.25f,1.25f,1.25f,0,1.25f,1.25f,1.25f,1.25f };

typedef struct { const float *u; int n; } KbRow;

static void keycap(Mesh *m, float cx, float cz, float wu, uint8_t r, uint8_t g, uint8_t b)
{
    float w = wu * KB_PITCH * KB_KEY_WF;
    float base_y = KB_CAP_BASE;
    mk_rbox(m, v3(cx, base_y + KB_KEY_HH, cz), v3(w * 0.5f, KB_KEY_HH, KB_PITCH * KB_KEY_HD_F),
            KB_KEY_R, 3, r, g, b);
}

Keyboard *keyboard_new(void)
{
    Keyboard *kb = (Keyboard *)calloc(1, sizeof(Keyboard));
    if (!kb) return NULL;
    mesh_init(&kb->base);
    mesh_init(&kb->keys);
    mesh_init(&kb->space);
    /* case + top plate */
    mk_rbox(&kb->base, v3(0, 0.025f, 0), v3(KB_W * 0.5f, 0.025f, KB_D * 0.5f), 0.012f, 4, 62, 64, 70);
    mk_rbox(&kb->base, v3(0, 0.052f, 0), v3(KB_W * 0.47f, 0.004f, KB_D * 0.46f), 0.002f, 2, 44, 46, 52);
    const KbRow rows[6] = { { ROW_FN, 15 }, { ROW_NUM, 14 }, { ROW_TAB, 14 },
                            { ROW_CAPS, 13 }, { ROW_SHIFT, 12 }, { ROW_BOT, 8 } };
    const float key_r = 224, key_g = 222, key_b = 216;
    const float mod_r = 176, mod_g = 172, mod_b = 164;
    for (int r = 0; r < 6; ++r) {
        float cz = -2.5f * KB_PITCH + (float)r * KB_PITCH;
        float x = -7.5f * KB_PITCH;
        for (int i = 0; i < rows[r].n; ++i) {
            float wu = rows[r].u[i];
            float adv = wu == 0.0f ? KB_SPACE_U : wu;   /* the spacebar slot advances its full 6.25u */
            float cx = x + adv * KB_PITCH * 0.5f;
            if (wu == 0.0f) {   /* the spacebar: its own mesh, centred on its slot */
                float w = KB_SPACE_U * KB_PITCH * KB_KEY_WF;
                mk_rbox(&kb->space, v3(cx, KB_CAP_BASE + KB_KEY_HH, cz), v3(w * 0.5f, KB_KEY_HH, KB_PITCH * KB_KEY_HD_F),
                        KB_KEY_R, 3, (uint8_t)key_r, (uint8_t)key_g, (uint8_t)key_b);
            } else {
                uint8_t cr = (uint8_t)key_r, cg = (uint8_t)key_g, cb = (uint8_t)key_b;
                if (wu > 1.05f) { cr = (uint8_t)mod_r; cg = (uint8_t)mod_g; cb = (uint8_t)mod_b; }
                if (r == 0 && i == 0) { cr = 198; cg = 68; cb = 58; }          /* Esc */
                if (r == 3 && i == rows[r].n - 1) { cr = 72; cg = 124; cb = 196; }  /* Enter */
                keycap(&kb->keys, cx, cz, wu, cr, cg, cb);
            }
            x += adv * KB_PITCH;
        }
    }
    return kb;
}

void keyboard_free(Keyboard *kb)
{
    if (!kb) return;
    mesh_free(&kb->base);
    mesh_free(&kb->keys);
    mesh_free(&kb->space);
    free(kb);
}

void keyboard_draw(Frame *fr, Cam *cam, const Keyboard *kb, V3 pos, float yaw_degrees, float tilt_degrees,
                   float press)
{
    float p = press < 0.0f ? 0.0f : (press > 1.0f ? 1.0f : press);
    M4 g = m4_mul(m4_trs(pos, yaw_degrees * KB_DEG2RAD, 1.0f),
                  m4_rotx(tilt_degrees * KB_DEG2RAD));
    draw_mesh_deferred(fr, cam, (Mesh *)&kb->base, g, 0);
    draw_mesh_deferred(fr, cam, (Mesh *)&kb->keys, g, 0);
    M4 sm = m4_mul(g, m4_trs(v3(0, -0.012f * p, 0), 0.0f, 1.0f));
    draw_mesh_deferred(fr, cam, (Mesh *)&kb->space, sm, 0);
}
