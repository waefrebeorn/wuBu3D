/* wua_tests.c — the host's own checks: the ABI round-trips, and a Lua script runs and renders. */
#include <stdio.h>
#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_layout.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_film.h"
#include "wu_sky.h"
#include "wu_shade.h"
#include "wu_raster.h"
#include "wu_text.h"
#include "wu_check.h"   /* CHECK: it lived in wu_tests.h until that header stopped being included everywhere, and
                           nothing caught the break because `make check` never built the host */
#include "wu_grade.h"
#include "wu_render.h"

#include "wb_lv.h"

#define MAX_LIGHTS 8

#include "wua_engine.h"

/* g_pass/g_fail are DEFINED by the engine test harness (build/wu_tests.o) and only declared here — the first version
   of this file defined them again and the link failed with a multiple definition. */

/* ---------------------------------------------------------------- tests */

void test_wua(void)
{
    Wu *e = wu_new(64, 64);
    CHECK0(e != NULL, "host: engine context created");

    char err[512] = {0};
    const char *src =
        "wu.light(2.0, 4.0, 2.5, 20.0)\n"
        "wu.fog(0.01, 0.05, 0.4, 0.45, 0.55)\n"
        "wu.prim('box', 'body', 0, 1.0, -2.0, 0.3, 0.35, 0.2, 210, 90, 70)\n"
        "wu.prim('sphere', 'head', 0, 1.0, -2.0, 0.3, 18, 12, 238, 206, 176)\n"
        "wu.parent('head', 'body')\n"
        "wu.pos('head', 0, 0.62, 0.8)\n"
        "wu.prim('capsule', 'leg', -0.12, 0.66, -2.0, 0.095, 0.30, 12, 70, 84, 120)\n"
        "wu.rot('body', 0.5)\n"
        "wu.hide('leg', false)\n"
        /* count() counts ROOT children: body, head and leg collapse to body + leg once head is
           parented, so the honest expectation is 2 — the first version asserted 3 and the assert
           fired, which is exactly what an assert is for */
        "local n = wu.count()\n"
        "assert(n == 2, 'root children: ' .. n)\n";

    int ok = wu_run_src(e, src, err, sizeof(err));
    CHECK(ok, "wua: script runs on slerm-Lua -> %s", ok ? "ok" : err);
    scene_update(&e->scene);
    Node *body = wu_node(e, "body");
    Node *head = wu_node(e, "head");
    CHECK0(body && head, "wua: nodes exist after script");
    CHECK(body && fabsf(body->rot_y - 0.5f) < 1e-6f, "wua: rotation applied -> %.3f",
          body ? body->rot_y : -1.0f);
    CHECK(head && fabsf(head->world.m[3]) > 0.2f, "wua: parenting composes -> head x %.3f",
          head ? head->world.m[3] : 0.0f);
    CHECK(e->lights == 1 && e->fogd > 0.0f,
          "wua: light and fog reached the renderer -> %d lights, fog %.3f", e->lights, e->fogd);

    int covered = wu_render_ppm(e, "/tmp/wu3d_wua.ppm", 0.1f, 1.4f, 1.6f, 0.0f, 1.0f, -2.0f, 46.0f);
    CHECK(covered > 200, "wua: frame renders from the scripted scene -> %d px", covered);

    char err2[512] = {0};
    int bad = wu_run_src(e, "this is not lua", err2, sizeof(err2));
    CHECK(!bad && err2[0] != 0, "wua: syntax error reported, host survives -> %s", err2[0] ? err2 : "none");

    char err3[512] = {0};
    int bad2 = wu_run_src(e, "error('deliberate')", err3, sizeof(err3));
    CHECK(!bad2 && strstr(err3, "deliberate") != NULL, "wua: runtime error surfaces -> %s", err3);

    /* the .WET pass, driven from script: three 0.5-tall children, gap 0.1, centred in 3.0 */
    char errL[512] = {0};
    /* a panel only arranges ITS children, so p2 and p3 must be parented to p1 first — measuring an
       empty node returns zeros, which is correct and was the first version's mistake */
    int okL = wu_run_src(e,
        "wu.prim('box','p1',0,0,0,0.5,0.5,0.5,10,10,10)\n"
        "wu.prim('box','p2',0,0,0,0.5,0.5,0.5,10,10,10)\n"
        "wu.prim('box','p3',0,0,0,0.5,0.5,0.5,10,10,10)\n"
        "wu.parent('p2','p1')\n"
        "wu.parent('p3','p1')\n"
        "wu.scale('p2',0.5)\n"
        "wu.scale('p3',0.5)\n"
        "assert(wu.layout('p1', 1, 0.1, 3.0, 1), 'layout failed')\n", errL, sizeof(errL));
    CHECK(okL, "wua: layout() callable from script -> %s", okL ? "ok" : errL);
    /* span 0.5+0.1+0.5 = 1.1, centred in 3.0 starts at 0.95, so centres land at 1.20 and 1.80 */
    CHECK(okL && fabsf(wu_node(e, "p2")->pos.y - 1.20f) < 1e-4f &&
          fabsf(wu_node(e, "p3")->pos.y - 1.80f) < 1e-4f,
          "wua: layout centred the stack -> %.2f / %.2f want 1.20 / 1.80",
          okL ? wu_node(e, "p2")->pos.y : -1.0f, okL ? wu_node(e, "p3")->pos.y : -1.0f);

    char err4[512] = {0};
    int good_after = wu_run_src(e, "wu.prim('box','b2',0,0,0,0.1,0.1,0.1,9,9,9)", err4, sizeof(err4));
    CHECK(good_after, "wua: clean state after two failures -> %s", good_after ? "ok" : err4);

    wu_free(e);
}

/* The Lua side of item 17. `lua_gate` proves the two records RENDER alike, which is the claim that matters and is
   blind to a field neither record states. This test makes the script state every sky field and reads them back out of
   the WuFilm the host would render, so a key the binding forgot is a failing line here rather than a shot whose sky is
   quietly the default. Degrees in, radians in the record: that boundary is asserted, not described. */
void test_film_sky(void)
{
    Wu *e = wu_new(64, 64);
    char err[512] = {0};
    const char *src =
        "wu.film_new(4, 24)\n"
        "wu.film_shot{ set = 3, dur = 1.0, hold = 1, cue = 0, gain = 0.5,\n"
        "              cx = 0, cy = 1.5, cz = 6, lx = 0, ly = 1.4, lz = -8, fov = 58,\n"
        "              strength = 0.34, dist = 14, sky = 1, sky_strength = 0.75,\n"
        "              sky_zen_r = 10, sky_zen_g = 20, sky_zen_b = 30,\n"
        "              sky_hor_r = 210, sky_hor_g = 190, sky_hor_b = 170,\n"
        "              sky_gnd_r = 60, sky_gnd_g = 50, sky_gnd_b = 40,\n"
        "              sky_gamma = 0.7, sky_glow = 12, sky_glow_pow = 8,\n"
        "              sky_sun_x = 0.3, sky_sun_y = 0.42, sky_sun_z = -0.85,\n"
        "              sky_radius = 1.2, sky_soft = 0.2,\n"
        "              sky_sun_col_r = 255, sky_sun_col_g = 240, sky_sun_col_b = 220 }\n"
        "wu.film_shot{ set = 0, dur = 1.0, hold = 1, cue = 0, gain = 0.5, sky = 0 }\n";
    int ok = wu_run_src(e, src, err, sizeof(err));
    CHECK(ok, "film sky: script declares two shots -> %s", ok ? "ok" : err);
    WuFilm *fl = film_bound();
    FilmShot a, b;
    int got = fl && film_shot(fl, 0, &a) && film_shot(fl, 1, &b);
    CHECK(got, "film sky: both shots are in the record");
    CHECK(got && a.sky.on == 1 && b.sky.on == 0,
          "film sky: sky = 1 and 0 reached on (%d / %d)", got ? a.sky.on : -1, got ? b.sky.on : -1);
    float d2r = 3.14159265f / 180.0f;
    CHECK(got && a.sky.strength == 0.75f && a.sky.gamma == 0.7f &&
          a.sky.glow == 12.0f && a.sky.glow_pow == 8.0f,
          "film sky: scalar keys reached the record (strength %.2f gamma %.2f glow %.2f pow %.2f)",
          got ? (double)a.sky.strength : -1, got ? (double)a.sky.gamma : -1,
          got ? (double)a.sky.glow : -1, got ? (double)a.sky.glow_pow : -1);
    CHECK(got && a.sky.zenith[0] == 10.0f && a.sky.zenith[1] == 20.0f && a.sky.zenith[2] == 30.0f &&
          a.sky.horizon[0] == 210.0f && a.sky.horizon[1] == 190.0f && a.sky.horizon[2] == 170.0f &&
          a.sky.ground[0] == 60.0f && a.sky.ground[1] == 50.0f && a.sky.ground[2] == 40.0f,
          "film sky: every palette channel crossed the script boundary");
    CHECK(got && a.sky.sun[0] == 0.3f && a.sky.sun[1] == 0.42f && a.sky.sun[2] == -0.85f &&
          a.sky.sun_col[0] == 255.0f && a.sky.sun_col[1] == 240.0f && a.sky.sun_col[2] == 220.0f,
          "film sky: the sun direction and colour crossed the script boundary");
    CHECK(got && fabsf(a.sky.sun_radius - 1.2f * d2r) < 1e-6f && fabsf(a.sky.sun_soft - 0.2f * d2r) < 1e-6f,
          "film sky: degrees in the script became radians in the record (radius %.6f soft %.6f)",
          got ? (double)a.sky.sun_radius : -1, got ? (double)a.sky.sun_soft : -1);
    Sky s;
    CHECK(got && sky_from_film(&a.sky, &s) == 1 && s.strength == 0.75f && s.horizon.x == 210.0f,
          "film sky: the record converts to the pass\'s Sky");
    CHECK(got && sky_from_film(&b.sky, &s) == 0, "film sky: sky = 0 converts to no pass");
    wu_free(e);
}

void test_abi(void)
{
    Wu *e = wu_new(32, 32);
    CHECK0(wu_prim(e, "box", "a", 0, 1, 0, 0.5f, 0.5f, 0.5f, 200, 200, 200) == 1, "abi: prim returns 1");
    CHECK0(wu_prim(e, "nonsense", "b", 0, 0, 0, 1, 1, 1, 0, 0, 0) == 0, "abi: unknown kind returns 0");
    CHECK0(wu_set_pos(e, "a", 1.5f, 0.0f, 0.0f) == 1, "abi: set_pos returns 1");
    scene_update(&e->scene);
    Node *n = wu_node(e, "a");
    CHECK(n && fabsf(n->world.m[3] - 1.5f) < 1e-6f, "abi: read back -> %.3f", n ? n->world.m[3] : 0.0f);
    CHECK0(wu_set_pos(e, "missing", 0, 0, 0) == 0, "abi: missing node returns 0");
    wu_free(e);
}

