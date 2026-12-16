/* film_levels.c -- six simple, loadable game-levels built from the engine's own primitives.
   Each is a floor plus a handful of blocky props: enough to read as a place, cheap enough to rebuild
   per shot, and original geometry (no ripped maps). The level name is carried by the film's caption,
   not by a sign texture, so the set stays a mesh the renderer can shadow and frustum cull. */
#include "film_levels.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include <stdio.h>

static void bx(Mesh *m, V3 c, V3 h, int r, int g, int b) { mk_box(m, c, h, (uint8_t)r, (uint8_t)g, (uint8_t)b); }
static void sp(Mesh *m, V3 c, float rad, int rings, int segs, int r, int g, int b)
{ mk_sphere(m, c, rad, rings, segs, (uint8_t)r, (uint8_t)g, (uint8_t)b); }
static void cone(Mesh *m, V3 base, float rad, float h, int segs, int r, int g, int b)
{ mk_cone(m, base, rad, 0.0f, h * 0.5f, segs, (uint8_t)r, (uint8_t)g, (uint8_t)b); }
static void cap(Mesh *m, V3 c, float rad, float h, int seg, int ring, int r, int g, int b)
{ mk_capsule(m, c, rad, h, seg, ring, (uint8_t)r, (uint8_t)g, (uint8_t)b); }

static void ground(Mesh *m, int r, int g, int b)
{
    bx(m, v3(0, -0.12f, -120.0f), v3(120.0f, 0.12f, 120.0f), r, g, b);
    /* a horizon wall close enough to be inside the far plane: it hides the ground's far edge and the
       clear-colour band that otherwise reads as a black line across the shot */
    bx(m, v3(0.0f, 5.0f, -30.0f), v3(80.0f, 12.0f, 1.0f), 200, 226, 246);
}

static void mushrooms(Mesh *m)
{
    ground(m, 58, 142, 74);
    for (int i = 0; i < 9; ++i) {
        float x = -6.0f + 1.45f * (float)i;
        float z = -3.2f - 1.1f * (float)(i % 3);
        float h = 0.55f + 0.25f * (float)(i % 3);
        bx(m, v3(x, 0.22f * h, z), v3(0.16f, 0.22f * h, 0.16f), 122, 84, 56);
        sp(m, v3(x, 0.52f * h, z), 0.42f * h, 10, 8, 204, 46, 46);
        /* white spots, blocky and deliberate */
        for (int k = 0; k < 3; ++k) {
            float a = 0.9f * (float)k;
            bx(m, v3(x + 0.22f * cosf(a), 0.72f * h + 0.10f * (float)(k % 2), z + 0.20f * sinf(a)),
               v3(0.10f, 0.08f, 0.10f), 240, 236, 224);
        }
    }
    /* a pipe run and a couple of blocks, the classic landscape furniture */
    bx(m, v3(-4.5f, 0.55f, -2.0f), v3(0.55f, 0.55f, 0.28f), 54, 92, 214);
    bx(m, v3(-3.4f, 0.55f, -2.0f), v3(0.22f, 0.55f, 0.28f), 170, 174, 182);
    bx(m, v3(3.6f, 0.55f, -2.8f), v3(0.9f, 0.55f, 0.9f), 244, 206, 64);
    bx(m, v3(4.8f, 1.05f, -2.4f), v3(0.55f, 1.05f, 0.55f), 236, 132, 40);
}

static void desert(Mesh *m)
{
    ground(m, 232, 198, 142);
    /* two pyramids, four-sided */
    cone(m, v3(-3.0f, 0.0f, -3.0f), 1.8f, 3.2f, 4, 168, 152, 128);
    cone(m, v3(3.4f, 0.0f, -3.6f), 1.3f, 2.4f, 4, 188, 168, 138);
    /* palms */
    for (int i = 0; i < 5; ++i) {
        float x = -6.0f + 3.0f * (float)i;
        float z = -3.6f - 1.5f * (float)(i % 2);
        cap(m, v3(x, 1.25f, z), 0.13f, 2.4f, 8, 5, 112, 78, 52);
        sp(m, v3(x, 2.65f, z), 0.85f, 8, 8, 58, 138, 78);
        sp(m, v3(x - 0.55f, 2.35f, z + 0.25f), 0.55f, 6, 6, 68, 150, 86);
    }
    /* cacti */
    for (int i = 0; i < 4; ++i) {
        float x = -5.0f + 3.4f * (float)i;
        cap(m, v3(x, 0.75f, -3.0f - 0.8f * (float)(i % 2)), 0.24f, 1.5f, 8, 5, 92, 164, 92);
        bx(m, v3(x - 0.55f, 1.05f, -3.0f), v3(0.18f, 0.55f, 0.18f), 92, 164, 92);
    }
    /* rocks */
    for (int i = 0; i < 6; ++i)
        sp(m, v3(-6.0f + 2.4f * (float)i, 0.35f, -2.6f - 1.4f * (float)(i % 3)), 0.55f, 6, 6, 190, 178, 152);
}

static void ice(Mesh *m)
{
    ground(m, 224, 234, 242);
    /* frozen pond */
    bx(m, v3(0.0f, 0.015f, -1.5f), v3(9.0f, 0.02f, 7.0f), 168, 214, 232);
    /* pillars */
    for (int i = 0; i < 7; ++i) {
        float x = -7.0f + 2.3f * (float)i;
        float h = 1.4f + 1.6f * (float)(i % 3);
        bx(m, v3(x, h * 0.5f, -3.0f - 1.2f * (float)(i % 2)), v3(0.55f, h * 0.5f, 0.55f), 140, 204, 236);
        bx(m, v3(x + 0.18f, h * 0.5f + 0.12f, -3.0f - 1.2f * (float)(i % 2)), v3(0.12f, h * 0.5f, 0.12f), 210, 240, 250);
    }
    /* pines */
    for (int i = 0; i < 6; ++i) {
        float x = -6.0f + 2.6f * (float)i;
        float z = -0.8f - 1.8f * (float)(i % 2);
        cap(m, v3(x, 0.9f, z), 0.14f, 1.8f, 8, 5, 104, 78, 56);
        cone(m, v3(x, 1.9f, z), 1.1f, 1.8f, 6, 58, 132, 88);
        cone(m, v3(x, 2.55f, z), 0.85f, 1.5f, 6, 72, 148, 100);
    }
}

static void castle(Mesh *m)
{
    ground(m, 132, 128, 120);
    /* courtyard path */
    bx(m, v3(0.0f, 0.015f, -2.0f), v3(4.0f, 0.02f, 12.0f), 188, 182, 166);
    /* back wall */
    bx(m, v3(0.0f, 1.6f, -5.2f), v3(11.0f, 1.6f, 0.5f), 112, 108, 102);
    /* towers */
    for (int s = -1; s <= 1; s += 2) {
        float x = 4.4f * (float)s;
        bx(m, v3(x, 2.6f, -4.2f), v3(1.6f, 2.6f, 1.6f), 142, 136, 126);
        cone(m, v3(x, 4.4f, -4.2f), 2.1f, 2.0f, 4, 92, 88, 84);
        bx(m, v3(x, 5.6f, -4.2f), v3(0.08f, 1.1f, 0.08f), 220, 210, 190);
        bx(m, v3(x + 0.9f * (float)s, 5.55f, -4.2f), v3(1.2f, 0.65f, 0.08f), 210, 60, 56);
    }
    /* banners on the wall */
    for (int i = 0; i < 3; ++i) {
        float x = -4.0f + 4.0f * (float)i;
        bx(m, v3(x, 2.5f, -4.85f), v3(0.08f, 1.3f, 0.08f), 220, 210, 190);
        bx(m, v3(x + 0.8f, 2.45f, -4.85f), v3(1.2f, 1.0f, 0.08f), 210, 60, 56);
    }
}

static void swamp(Mesh *m)
{
    ground(m, 54, 82, 62);
    /* water sheen */
    bx(m, v3(0.0f, 0.02f, -20.0f), v3(20.0f, 0.015f, 20.0f), 44, 92, 104);
    /* trees */
    for (int i = 0; i < 7; ++i) {
        float x = -8.0f + 2.7f * (float)i;
        float z = -3.0f - 2.0f * (float)(i % 3);
        cap(m, v3(x, 1.6f, z), 0.28f, 3.2f, 8, 5, 96, 74, 52);
        sp(m, v3(x, 3.4f, z), 1.6f, 10, 8, 54, 118, 74);
        sp(m, v3(x + 1.1f, 2.9f, z + 0.5f), 1.0f, 8, 6, 66, 132, 84);
    }
    /* lily pads */
    for (int i = 0; i < 12; ++i) {
        float x = -7.0f + 1.3f * (float)(i % 7);
        float z = -4.0f + 1.7f * (float)(i % 5);
        bx(m, v3(x, 0.06f, z), v3(0.7f, 0.04f, 0.45f), 72, 148, 92);
    }
    /* reeds */
    for (int i = 0; i < 20; ++i) {
        float x = -9.0f + 1.0f * (float)(i % 9);
        float z = -5.0f + 1.4f * (float)(i % 6);
        cap(m, v3(x, 0.55f, z), 0.05f, 1.1f, 5, 3, 150, 160, 92);
    }
    /* rocks */
    for (int i = 0; i < 5; ++i)
        sp(m, v3(-7.0f + 3.5f * (float)i, 0.5f, -3.0f - 1.5f * (float)(i % 2)), 0.9f, 8, 6, 120, 124, 118);
}

static void factory(Mesh *m)
{
    ground(m, 104, 106, 116);
    /* catwalk */
    bx(m, v3(0.0f, 2.6f, -3.6f), v3(9.0f, 0.18f, 2.0f), 132, 134, 142);
    bx(m, v3(0.0f, 2.5f, -4.7f), v3(9.0f, 0.12f, 0.18f), 92, 94, 102);
    /* chimneys */
    bx(m, v3(-5.0f, 3.4f, -3.0f), v3(1.1f, 3.4f, 1.1f), 126, 128, 136);
    bx(m, v3(-5.0f, 6.95f, -3.0f), v3(1.35f, 0.18f, 1.35f), 72, 74, 82);
    bx(m, v3(5.0f, 3.9f, -3.2f), v3(1.3f, 3.9f, 1.3f), 142, 92, 72);
    bx(m, v3(5.0f, 8.0f, -3.2f), v3(1.6f, 0.2f, 1.6f), 84, 58, 48);
    /* conveyor */
    bx(m, v3(0.0f, 0.55f, -3.0f), v3(9.0f, 0.3f, 1.2f), 150, 152, 160);
    for (int i = -4; i <= 4; ++i)
        sp(m, v3(2.0f + 1.0f * (float)i, 0.95f, -3.0f), 0.22f, 6, 6, 190, 192, 200);
    /* gears, behind the cast and up the wall */
    for (int i = 0; i < 3; ++i)
        mk_torus(m, v3(-4.0f + 4.0f * (float)i, 2.8f, -4.4f), 0.60f, 0.18f, 18, 10, 204, 164, 64);
    /* crates */
    for (int i = 0; i < 6; ++i) {
        float x = -6.0f + 2.4f * (float)i;
        bx(m, v3(x, 0.7f, -3.2f - 1.0f * (float)(i % 2)), v3(0.9f, 0.7f, 0.9f), 190, 150, 74);
    }
}

void film_levels_draw(Frame *f, Cam *cam, const FilmShot *shot, float local, float dur,
                      const Mesh *extra, V3 extra_pos)
{
    (void)local; (void)dur; (void)extra; (void)extra_pos;
    Mesh m;
    mesh_init(&m);
    switch (shot->set) {
        case WU_SET_MUSHROOM: mushrooms(&m); break;
        case WU_SET_DESERT:   desert(&m);   break;
        case WU_SET_ICE:      ice(&m);      break;
        case WU_SET_CASTLE:   castle(&m);   break;
        case WU_SET_SWAMP:    swamp(&m);    break;
        case WU_SET_FACTORY:  factory(&m);  break;
        default: mesh_free(&m); return;
    }
    draw_mesh_deferred(f, cam, &m, m4_identity(), 0);
    mesh_free(&m);
}