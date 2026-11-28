/* wuapi.c — the host layer: a plain-C ABI plus scripting on **Wua** (slerm-Lua), not lua.org.

The engine is included as a single translation unit, so no engine line is duplicated and no engine
symbol had to be made public. Scripting is Wua, the ground-up Lua 5.4 in C11: linking a third-party
lua.org build would have bolted someone else's runtime to our code, which is the opposite of the intent.

    sh scripts/fetch_wua.sh third_party
    gcc -O3 -march=native -std=c11 -I third_party/Wua/src -o wu3d_host wuapi.c \
        third_party/Wua/src/OBJ -lm        (the glob's star-slash would close this comment)

The ABI is plain C — int, float, char*, void* and nothing else — because that is the surface a .NET
P/Invoke declaration binds to:

    [DllImport("wu3d")] static extern IntPtr wu_new(int w, int h);
    [DllImport("wu3d")] static extern int wu_prim(IntPtr e, string kind, string name, float x, ...);
*/

#define WU3D_NO_MAIN
/* the split into modules dropped the transitive <stdio.h> that the monolith got from its one include
   block; wu_run_file opens the script and wu_run_src writes an error string, so it is needed here */
#include <stdio.h>
#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_layout.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_film.h"
#include "wu_shade.h"
#include "wu_raster.h"
#include "wu_text.h"
#include "wu_grade.h"
#include "wu_render.h"

#include "wb_lv.h"

#define MAX_LIGHTS 8

/* ---------------------------------------------------------------- context */

typedef struct {
    Scene scene;
    int w, h;
    int lights;
    V3 lpos[MAX_LIGHTS];
    float lint[MAX_LIGHTS];
    float fogd, fogh;
    V3 fogc;
} Wu;

static Wu *wu_new(int w, int h)
{
    Wu *e = (Wu *)calloc(1, sizeof(Wu));
    if (!e) return NULL;
    e->w = w; e->h = h;
    e->scene.root = node_new("world", v3(0, 0, 0));
    e->fogc = v3(0.42f, 0.48f, 0.58f);
    return e;
}

static void wu_free(Wu *e)
{
    if (!e) return;
    node_free(e->scene.root);
    free(e);
}

static Node *wu_node(Wu *e, const char *name) { return node_find(e->scene.root, name); }

static void wu_add_light(Wu *e, float x, float y, float z, float intensity)
{
    if (e->lights >= MAX_LIGHTS) return;
    e->lpos[e->lights] = v3(x, y, z);
    e->lint[e->lights++] = intensity;
}

static void wu_set_fog(Wu *e, float d, float h, float r, float g, float b)
{
    e->fogd = d; e->fogh = h; e->fogc = v3(r, g, b);
}

static uint8_t chan(int v) { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

static int wu_prim(Wu *e, const char *kind, const char *name, float x, float y, float z,
                   float a, float b, float c, int r, int g, int bl)
{
    if (!e || !kind || !name) return 0;
    Node *n = node_new(name, v3(x, y, z));
    n->has_mesh = 1;
    uint8_t cr = chan(r), cg = chan(g), cb = chan(bl);
    if (strcmp(kind, "box") == 0)          mk_box(&n->mesh, v3(0, 0, 0), v3(a, b, c), cr, cg, cb);
    else if (strcmp(kind, "sphere") == 0)  mk_sphere(&n->mesh, v3(0, 0, 0), a, (int)b, (int)c, cr, cg, cb);
    else if (strcmp(kind, "capsule") == 0) mk_capsule(&n->mesh, v3(0, 0, 0), a, b, (int)c, 6, cr, cg, cb);
    else if (strcmp(kind, "cone") == 0)    mk_cone(&n->mesh, v3(0, 0, 0), a, b, c, 16, cr, cg, cb);
    else if (strcmp(kind, "torus") == 0)   mk_torus(&n->mesh, v3(0, 0, 0), a, b, (int)c, 10, cr, cg, cb);
    else if (strcmp(kind, "lathe") == 0) {
        float prof[10] = {0.0f, 0.0f, a, 0.05f, b, 0.40f, c, 0.62f, b * 0.7f, 0.70f};
        mk_lathe(&n->mesh, v3(0, 0, 0), prof, 5, 16, cr, cg, cb);
    } else {
        node_free(n);
        return 0;
    }
    node_add(e->scene.root, n);
    return 1;
}

static int wu_set_parent(Wu *e, const char *child, const char *parent)
{
    Node *c = wu_node(e, child), *p = wu_node(e, parent);
    if (!c || !p) return 0;
    node_detach(c);                  /* also repairs scene.root->last; see node_detach in wu3d.c */
    node_add(p, c);
    return 1;
}

static int wu_set_pos(Wu *e, const char *n, float x, float y, float z)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->pos = v3(x, y, z);
    return 1;
}

static int wu_set_rot(Wu *e, const char *n, float a)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->rot_y = a;
    return 1;
}

static int wu_set_scale(Wu *e, const char *n, float s)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->scale = s;
    return 1;
}

static int wu_set_visible(Wu *e, const char *n, int v)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->visible = v ? 1 : 0;
    return 1;
}

static int wu_render_ppm(Wu *e, const char *path, float ex, float ey, float ez,
                         float tx, float ty, float tz, float fov)
{
    if (!e || !path) return -1;
    Frame f;
    memset(&f, 0, sizeof(f));
    f.w = e->w; f.h = e->h;
    f.rgb = (uint8_t *)malloc((size_t)f.w * f.h * 3);
    f.zb = (float *)malloc((size_t)f.w * f.h * sizeof(float));
    f.nbuf = (float *)calloc((size_t)f.w * f.h * 3, sizeof(float));
    if (!f.rgb || !f.zb) { free(f.rgb); free(f.zb); return -1; }
    frame_clear(&f, 26, 30, 40);
    for (int i = 0; i < e->lights; ++i) { f.lights[i] = e->lpos[i]; f.lint[i] = e->lint[i]; }
    f.fogd = e->fogd; f.fogh = e->fogh; f.fogc = e->fogc;
    scene_update(&e->scene);
    Cam cam = cam_make(v3(ex, ey, ez), v3(tx, ty, tz), fov, f.w, f.h);
    draw_scene(&f, &cam, e->scene.root);
    write_ppm(path, &f);
    int covered = 0;
    for (int i = 0; i < f.w * f.h; ++i) covered += f.zb[i] < 1e30f;
    free(f.rgb); free(f.zb); free(f.nbuf);
    return covered;
}

/* ---------------------------------------------------------------- Wua binding */

static Wu *g_eng;

static double arg_num(wb_lv_value *a, int n, int i, double def)
{
    if (i >= n) return def;
    int ok = 0;
    double d = wb_lv_tonumber(a[i], &ok);
    return ok ? d : def;
}

static const char *arg_str(wb_lv_value *a, int n, int i)
{
    if (i >= n || a[i].t != WB_LV_STR) return NULL;
    return a[i].as.s;
}

/* wu.prim(kind, name, x, y, z, a, b, c, r, g, b) */
static wb_lv_value l_prim(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    return wb_lv_bool(wu_prim(g_eng, arg_str(a, n, 0), arg_str(a, n, 1),
                              (float)arg_num(a, n, 2, 0), (float)arg_num(a, n, 3, 0),
                              (float)arg_num(a, n, 4, 0), (float)arg_num(a, n, 5, 0.5),
                              (float)arg_num(a, n, 6, 0.5), (float)arg_num(a, n, 7, 0.5),
                              (int)arg_num(a, n, 8, 180), (int)arg_num(a, n, 9, 180),
                              (int)arg_num(a, n, 10, 190)));
}

static wb_lv_value l_pos(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    return wb_lv_bool(wu_set_pos(g_eng, arg_str(a, n, 0), (float)arg_num(a, n, 1, 0),
                                 (float)arg_num(a, n, 2, 0), (float)arg_num(a, n, 3, 0)));
}

static wb_lv_value l_rot(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    return wb_lv_bool(wu_set_rot(g_eng, arg_str(a, n, 0), (float)arg_num(a, n, 1, 0)));
}

static wb_lv_value l_scale(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    return wb_lv_bool(wu_set_scale(g_eng, arg_str(a, n, 0), (float)arg_num(a, n, 1, 1)));
}

static wb_lv_value l_hide(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    int v = (n > 1 && a[1].t == WB_LV_BOOL) ? a[1].as.b : 0;
    return wb_lv_bool(wu_set_visible(g_eng, arg_str(a, n, 0), v));
}

static wb_lv_value l_parent(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    return wb_lv_bool(wu_set_parent(g_eng, arg_str(a, n, 0), arg_str(a, n, 1)));
}

static wb_lv_value l_light(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    wu_add_light(g_eng, (float)arg_num(a, n, 0, 0), (float)arg_num(a, n, 1, 0),
                 (float)arg_num(a, n, 2, 0), (float)arg_num(a, n, 3, 8));
    return wb_lv_nil();
}

static wb_lv_value l_fog(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    wu_set_fog(g_eng, (float)arg_num(a, n, 0, 0), (float)arg_num(a, n, 1, 0),
               (float)arg_num(a, n, 2, 0.42), (float)arg_num(a, n, 3, 0.48),
               (float)arg_num(a, n, 4, 0.58));
    return wb_lv_nil();
}

static wb_lv_value l_count(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)a; (void)n; (void)ud;
    int c = 0;
    for (Node *k = g_eng->scene.root->child; k; k = k->sibling) c++;
    return wb_lv_integer(c);
}

static wb_lv_value l_x(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    Node *t = wu_node(g_eng, arg_str(a, n, 0));
    return wb_lv_number(t ? t->world.m[3] : 0.0);
}

static wb_lv_value l_y(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    Node *t = wu_node(g_eng, arg_str(a, n, 0));
    return wb_lv_number(t ? t->world.m[7] : 0.0);
}

/* wu.layout(name, axis, gap, extent, align) — the .WET measure/arrange pass over a node's children.
   axis 0/1/2 = x/y/z, align 0/1/2 = start/centre/end, extent 0 = grow to fit. */
static wb_lv_value l_layout(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    Node *t = wu_node(g_eng, arg_str(a, n, 0));
    if (!t) return wb_lv_bool(0);
    Panel p;
    memset(&p, 0, sizeof(p));
    p.axis = (int)arg_num(a, n, 1, 1);
    p.gap = (float)arg_num(a, n, 2, 0.0);
    p.extent = (float)arg_num(a, n, 3, 0.0);
    p.align = (int)arg_num(a, n, 4, 0);
    float org[3] = {0, 0, 0};
    arrange(t, p, org);
    return wb_lv_bool(1);
}

/* ---------------------------------------------------------------- film binding

The engine's film record, exposed to Lua. A script declares the edit and the host renders the soundtrack from exactly
that record — the same WuFilm the C renderer uses, so a .lua and a C caller cannot disagree about the cut.

    wu.film_new(24, 8)
    wu.film_shot{ set = 1, dur = 1.6, hold = 1, cue = 4, gain = 0.55,
                 cx = 0, cy = 0.9, cz = 6.2, lx = 0, ly = 0.7, lz = -2, fov = 58 }

Fields are FLAT (cx/cy/cz, lx/ly/lz) on purpose: reading a nested {x,y,z} array out of the VM's table needs numeric
key handling that is easy to get subtly wrong, and a host API that fails silently on a malformed table is the exact
class of defect this tree keeps finding. */

static WuFilm *g_film;

static float t_num(wb_lv *L, wb_lv_table *t, const char *k, float def)
{
    wb_lv_value v = wb_lv_table_get(L, t, wb_lv_str(k));
    if (v.t == WB_LV_NUM) return (float)v.as.n;
    if (v.t == WB_LV_INT) return (float)v.as.i;
    return def;
}

static wb_lv_value l_film_new(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    if (g_film) { film_free(g_film); g_film = NULL; }
    g_film = film_new((int)arg_num(a, n, 1, 16), (float)arg_num(a, n, 0, 24));
    return wb_lv_bool(g_film != NULL);
}

static wb_lv_value l_film_shot(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)ud;
    if (!g_film || n < 1 || a[0].t != WB_LV_TABLE) return wb_lv_bool(0);
    wb_lv_table *t = a[0].as.tab;
    FilmShot s;
    memset(&s, 0, sizeof s);
    s.set = (int)t_num(L, t, "set", 0);
    s.cue = (int)t_num(L, t, "cue", 0);
    s.cue_gain = t_num(L, t, "gain", 1.0f);
    s.fov_deg = t_num(L, t, "fov", 55.0f);
    s.cam[0] = t_num(L, t, "cx", 0); s.cam[1] = t_num(L, t, "cy", 1); s.cam[2] = t_num(L, t, "cz", 5);
    s.look[0] = t_num(L, t, "lx", 0); s.look[1] = t_num(L, t, "ly", 0); s.look[2] = t_num(L, t, "lz", -2);
    int idx = film_add(g_film, t_num(L, t, "dur", 1.0f), (int)t_num(L, t, "hold", 1), &s);
    return wb_lv_bool(idx >= 0);
}

static wb_lv_value l_film_info(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)a; (void)n; (void)ud;
    if (!g_film) return wb_lv_number(0);
    printf("film: %d shots, %.3f s, %d fps\n", film_count(g_film),
           (double)film_duration(g_film), film_fps(g_film));
    return wb_lv_number((double)film_duration(g_film));
}

static wb_lv_value l_film_audio(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    (void)L; (void)ud;
    const char *path = arg_str(a, n, 0);
    if (!g_film || !path) return wb_lv_bool(0);
    int ok = film_cues_to_wav(g_film, 48000.0f, path);
    printf("film: soundtrack %s -> %s\n", ok ? "written" : "FAILED", path);
    return wb_lv_bool(ok);
}

/* a table of host functions, installed as the global `wu` */
static void install_wu_table(wb_lv *L)
{
    static const struct { const char *name; wb_lv_cfn fn; } fns[] = {
        {"prim", l_prim}, {"pos", l_pos}, {"rot", l_rot}, {"scale", l_scale},
        {"hide", l_hide}, {"parent", l_parent}, {"light", l_light}, {"fog", l_fog},
        {"count", l_count}, {"x", l_x}, {"y", l_y}, {"layout", l_layout},
        {"film_new", l_film_new}, {"film_shot", l_film_shot},
        {"film_info", l_film_info}, {"film_audio", l_film_audio},
    };
    const int nf = (int)(sizeof(fns) / sizeof(fns[0]));
    wb_lv_table *t = wb_lv_table_new(L, 0, nf);
    for (int i = 0; i < nf; ++i) {
        wb_lv_value v;
        memset(&v, 0, sizeof(v));
        v.t = WB_LV_CFUNCTION;
        v.as.cf.f = fns[i].fn;
        v.as.cf.ud = NULL;
        wb_lv_table_set(L, t, wb_lv_str(fns[i].name), v);
    }
    wb_lv_value tv;
    memset(&tv, 0, sizeof(tv));
    tv.t = WB_LV_TABLE;
    tv.as.tab = t;
    wb_lv_set_global(L, "wu", tv);
}

static wb_lv *make_state(Wu *e)
{
    wb_lv *L = wb_lv_new();
    if (!L) return NULL;
    wb_lv_openlibs(L);
    g_eng = e;
    install_wu_table(L);
    return L;
}

static int wu_run_src(Wu *e, const char *src, char *err, size_t errlen)
{
    wb_lv *L = make_state(e);
    if (!L) { if (err) snprintf(err, errlen, "no state"); return 0; }
    const char *msg = wb_lv_run(L, src, "script");
    int ok = msg == NULL;
    if (!ok && err) snprintf(err, errlen, "%s", msg);
    wb_lv_free(L);
    g_eng = NULL;
    return ok;
}

static int wu_run_file(Wu *e, const char *path, char *err, size_t errlen)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) { if (err) snprintf(err, errlen, "cannot open %s", path); return 0; }
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) { fclose(fp); return 0; }
    size_t got = fread(buf, 1, (size_t)n, fp);
    buf[got] = 0;
    fclose(fp);
    int ok = wu_run_src(e, buf, err, errlen);
    free(buf);
    return ok;
}

/* ---------------------------------------------------------------- tests */

static void test_wua(void)
{
    Wu *e = wu_new(64, 64);
    CHECK(e != NULL, "host: engine context created");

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
    CHECK(body && head, "wua: nodes exist after script");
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

static void test_abi(void)
{
    Wu *e = wu_new(32, 32);
    CHECK(wu_prim(e, "box", "a", 0, 1, 0, 0.5f, 0.5f, 0.5f, 200, 200, 200) == 1, "abi: prim returns 1");
    CHECK(wu_prim(e, "nonsense", "b", 0, 0, 0, 1, 1, 1, 0, 0, 0) == 0, "abi: unknown kind returns 0");
    CHECK(wu_set_pos(e, "a", 1.5f, 0.0f, 0.0f) == 1, "abi: set_pos returns 1");
    scene_update(&e->scene);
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
