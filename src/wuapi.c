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
#include "wuapi.h"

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

/* The struct is DEFINED here and only declared in wuapi.h, so `Wu` stays opaque across the ABI: a .NET caller gets an
   IntPtr and cannot depend on the field order, which is the whole reason the surface is int/float/char* and nothing else. */
struct Wu {
    Scene scene;
    int w, h;
    int lights;
    V3 lpos[MAX_LIGHTS];
    float lint[MAX_LIGHTS];
    float fogd, fogh;
    V3 fogc;
};

Wu *wu_new(int w, int h)
{
    Wu *e = (Wu *)calloc(1, sizeof(Wu));
    if (!e) return NULL;
    e->w = w; e->h = h;
    e->scene.root = node_new("world", v3(0, 0, 0));
    e->fogc = v3(0.42f, 0.48f, 0.58f);
    return e;
}

void wu_free(Wu *e)
{
    if (!e) return;
    node_free(e->scene.root);
    free(e);
}

Node *wu_node(Wu *e, const char *name) { return e ? node_find(e->scene.root, name) : NULL; }

/* Commit the scene graph: a host that has just moved things needs the world matrices, and it should not have to reach
   into the context to ask. This exists because the test that used to live in this file wrote `scene_update(&e->scene)`,
   which is how a test ends up depending on a struct layout it is supposed to be checking the behaviour of. */
void wu_update(Wu *e) { if (e) scene_update(&e->scene); }

/* Host state, readable through the ABI. An editor that sets a light from a script needs to ask what it set, and the
   alternative — a test reaching into the context struct — is what kept this file from being split for so long. */
int   wu_light_count(Wu *e) { return e ? e->lights : 0; }
float wu_fog(Wu *e)         { return e ? e->fogd : 0.0f; }

void wu_add_light(Wu *e, float x, float y, float z, float intensity)
{
    if (e->lights >= MAX_LIGHTS) return;
    e->lpos[e->lights] = v3(x, y, z);
    e->lint[e->lights++] = intensity;
}

void wu_set_fog(Wu *e, float d, float h, float r, float g, float b)
{
    e->fogd = d; e->fogh = h; e->fogc = v3(r, g, b);
}

static uint8_t chan(int v) { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

int wu_prim(Wu *e, const char *kind, const char *name, float x, float y, float z,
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

int wu_set_parent(Wu *e, const char *child, const char *parent)
{
    Node *c = wu_node(e, child), *p = wu_node(e, parent);
    if (!c || !p) return 0;
    node_detach(c);                  /* also repairs scene.root->last; see node_detach in wu3d.c */
    node_add(p, c);
    return 1;
}

int wu_set_pos(Wu *e, const char *n, float x, float y, float z)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->pos = v3(x, y, z);
    return 1;
}

int wu_set_rot(Wu *e, const char *n, float a)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->rot_y = a;
    return 1;
}

int wu_set_scale(Wu *e, const char *n, float s)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->scale = s;
    return 1;
}

int wu_set_visible(Wu *e, const char *n, int v)
{
    Node *t = wu_node(e, n);
    if (!t) return 0;
    t->visible = v ? 1 : 0;
    return 1;
}

int wu_render_ppm(Wu *e, const char *path, float ex, float ey, float ez,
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

int wu_run_src(Wu *e, const char *src, char *err, size_t errlen)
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

int wu_run_file(Wu *e, const char *path, char *err, size_t errlen)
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
