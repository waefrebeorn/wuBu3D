/* wua_bind.c — the Lua surface: the `wu` table, one host function per engine call, plus the film record. */
#include <stdio.h>
#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_layout.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_film.h"
#include "wu_sky.h"      /* sky_film_default: the record starts from the same dusk the C description does */
#include "wu_shade.h"
#include "wu_raster.h"
#include "wu_text.h"
#include "wu_grade.h"
#include "wu_render.h"

#include "wb_lv.h"

#define MAX_LIGHTS 8

#include "wua_engine.h"
#include "wu_film.h"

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

/* "Did the script say this?" is a different question from "what is its value", and the difference is the whole point of
   the record's defaults: a field the script does not mention must keep the value the C description also starts from,
   not the zero the VM returns for a missing key. `t_num` with a default answers the second question only. */
static int t_present(wb_lv *L, wb_lv_table *t, const char *k)
{
    wb_lv_value v = wb_lv_table_get(L, t, wb_lv_str(k));
    return v.t == WB_LV_NUM || v.t == WB_LV_INT;
}

/* A three-channel field, stated as <pre>_r/<pre>_g/<pre>_b. Flat keys are the table convention here (cx/cy/cz, not a
   nested vector) because reading a {x,y,z} table out of the VM needs numeric-key handling that fails silently. */
static void t_rgb(wb_lv *L, wb_lv_table *t, const char *pre, float out[3])
{
    char key[32];
    static const char suf[3] = { 'r', 'g', 'b' };
    for (int c = 0; c < 3; ++c) {
        snprintf(key, sizeof key, "%s_%c", pre, suf[c]);
        if (t_present(L, t, key)) out[c] = t_num(L, t, key, out[c]);
    }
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
    /* Exposure lives in the record (each set needs its own), so the script has to be able to say it. Without these two
       the Lua could describe every shot's camera and none of its lighting, and the "the script is the film" claim
       would be false for the one field that most changes how a shot reads. */
    s.light.strength = t_num(L, t, "strength", 0.34f);
    s.light.dist = t_num(L, t, "dist", 14.0f);
    /* THE BACKDROP. `sky = 1` is the opt-in; every other sky_* key is optional and starts from the same dusk the C
       description starts from, so a script that states the shot and not its sky is not a different film — it is the
       same film with the same defaults. Angles are DEGREES here and radians in the record: the conversion happens at
       this boundary and nowhere else, because a script author should not have to write 0.021 to mean 1.2 degrees. */
    sky_film_default(&s.sky);
    if (t_present(L, t, "sky")) s.sky.on = (int)t_num(L, t, "sky", 0);
    if (t_present(L, t, "sky_strength")) s.sky.strength = t_num(L, t, "sky_strength", 1.0f);
    if (t_present(L, t, "sky_gamma")) s.sky.gamma = t_num(L, t, "sky_gamma", 1.0f);
    if (t_present(L, t, "sky_glow")) s.sky.glow = t_num(L, t, "sky_glow", 0.0f);
    if (t_present(L, t, "sky_glow_pow")) s.sky.glow_pow = t_num(L, t, "sky_glow_pow", 1.0f);
    t_rgb(L, t, "sky_zen", s.sky.zenith);
    t_rgb(L, t, "sky_hor", s.sky.horizon);
    t_rgb(L, t, "sky_gnd", s.sky.ground);
    t_rgb(L, t, "sky_sun_col", s.sky.sun_col);
    if (t_present(L, t, "sky_sun_x")) s.sky.sun[0] = t_num(L, t, "sky_sun_x", 0.0f);
    if (t_present(L, t, "sky_sun_y")) s.sky.sun[1] = t_num(L, t, "sky_sun_y", 0.0f);
    if (t_present(L, t, "sky_sun_z")) s.sky.sun[2] = t_num(L, t, "sky_sun_z", 0.0f);
    if (t_present(L, t, "sky_radius")) s.sky.sun_radius = t_num(L, t, "sky_radius", 0.0f) * (3.14159265f / 180.0f);
    if (t_present(L, t, "sky_soft")) s.sky.sun_soft = t_num(L, t, "sky_soft", 0.0f) * (3.14159265f / 180.0f);
    /* FOCUS, on the same rule as the backdrop: absent keys mean the shot is sharp, which is what every script written
       before the field existed says, and `dof = 1` is the opt-in. Metres, as in the record and on the command line —
       depth is the one quantity here that a script author already thinks in metres, so no unit is converted. */
    if (t_present(L, t, "dof")) s.dof.on = (int)t_num(L, t, "dof", 0);
    if (t_present(L, t, "dof_focus")) s.dof.focus_z = t_num(L, t, "dof_focus", 0.0f);
    if (t_present(L, t, "dof_band")) s.dof.band = t_num(L, t, "dof_band", 0.0f);
    if (t_present(L, t, "dof_radius")) s.dof.max_radius = t_num(L, t, "dof_radius", 0.0f);
    if (t_present(L, t, "dof_levels")) s.dof.levels = (int)t_num(L, t, "dof_levels", 0);
    /* STAGING, on the same rule a third time: absent keys mean the film's own mark, `stage = 1` opts in, and
       stage_x/stage_y/stage_z place the feet. Metres, no unit conversion — a mark is a world position, which is the
       number an author is already reading off the set. */
    if (t_present(L, t, "stage"))   s.stage.on    = (int)t_num(L, t, "stage", 0);
    if (t_present(L, t, "stage_x")) s.stage.at[0] = t_num(L, t, "stage_x", 0.0f);
    if (t_present(L, t, "stage_y")) s.stage.at[1] = t_num(L, t, "stage_y", 0.0f);
    if (t_present(L, t, "stage_z")) s.stage.at[2] = t_num(L, t, "stage_z", 0.0f);
    int idx = film_add(g_film, t_num(L, t, "dur", 1.0f), (int)t_num(L, t, "hold", 1), &s);
    return wb_lv_bool(idx >= 0);
}

/* A renderer needs the film the script built, not just its duration — otherwise the only thing that can consume a Lua
   edit is the one-frame PPM host. */
WuFilm *film_bound(void) { return g_film; }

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
void install_wu_table(wb_lv *L)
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

wb_lv *make_state(Wu *e)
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

