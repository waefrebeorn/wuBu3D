/* wuapi_host — the demo host: main() and the two smoke tests that prove the plain-C ABI and the Wua table.
   Split out of wuapi.c, which had the ABI, the scripting bindings, a main() and two tests in one file. A test is not
   part of a library: keeping it in the ABI's translation unit meant every consumer compiled the tests, and it hid the
   fact that the ABI was `static` — nothing outside this file could have bound to it. */
#include "wuapi.h"
#include "wu_check.h"
#include "wb_lv.h"          /* wb_lv_version: the host prints which Wua it linked */
#include "wu_scene.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* ---------------------------------------------------------------- tests */

static void test_wua(void)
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
    wu_update(e);
    Node *body = wu_node(e, "body");
    Node *head = wu_node(e, "head");
    CHECK(body && head, "wua: nodes exist after script");
    CHECK(body && fabsf(body->rot_y - 0.5f) < 1e-6f, "wua: rotation applied -> %.3f",
          body ? body->rot_y : -1.0f);
    CHECK(head && fabsf(head->world.m[3]) > 0.2f, "wua: parenting composes -> head x %.3f",
          head ? head->world.m[3] : 0.0f);
    /* asked through the ABI, not read out of the context: this test used to `e->lights` straight out of the struct, which
       is a test depending on the layout it is meant to be checking the behaviour of */
    CHECK(wu_light_count(e) == 1 && wu_fog(e) > 0.0f,
          "wua: light and fog reached the renderer -> %d lights, fog %.3f", wu_light_count(e), (double)wu_fog(e));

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

static void test_abi(void)
{
    Wu *e = wu_new(32, 32);
    CHECK(wu_prim(e, "box", "a", 0, 1, 0, 0.5f, 0.5f, 0.5f, 200, 200, 200) == 1, "abi: prim returns 1");
    CHECK(wu_prim(e, "nonsense", "b", 0, 0, 0, 1, 1, 1, 0, 0, 0) == 0, "abi: unknown kind returns 0");
    CHECK(wu_set_pos(e, "a", 1.5f, 0.0f, 0.0f) == 1, "abi: set_pos returns 1");
    wu_update(e);
    Node *n = wu_node(e, "a");
    CHECK(n && fabsf(n->world.m[3] - 1.5f) < 1e-6f, "abi: read back -> %.3f", n ? n->world.m[3] : 0.0f);
    CHECK(wu_set_pos(e, "missing", 0, 0, 0) == 0, "abi: missing node returns 0");
    wu_free(e);
}

int main(int argc, char **argv)
{
    printf("wu3d host — C11 engine + Wua %s\n", wb_lv_version());
    test_wua();
    test_abi();
    if (argc > 1) {
        Wu *e = wu_new(540, 960);
        char err[512] = {0};
        if (!wu_run_file(e, argv[1], err, sizeof(err))) {
            fprintf(stderr, "script error: %s\n", err);
            wu_free(e);
            return 1;
        }
        const char *out = argc > 2 ? argv[2] : "/tmp/wu3d_wua.ppm";
        int cov = wu_render_ppm(e, out, 0.15f, 1.35f, 2.6f, 0.0f, 0.95f, -2.4f, 46.0f);
        printf("script %s -> %s (%d px)\n", argv[1], out, cov);
        wu_free(e);
    }
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
