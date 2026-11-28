/* wubu3d_wet.c — the .WET binding: an applet that edits the film record.

.WET is the WPF-style applet framework (WetApp / WetWidget, two-pass measure/arrange, a Lua surface). wuBu3D is the
renderer. The join that makes sense is not "WET draws the film" — the engine has its own rasteriser — but **WET hosts
the editor**: an applet reads the shot record, shows every shot with the numbers that matter (duration, hold, cue), and
can re-render the soundtrack from exactly that record.

The bridge is deliberately three functions wide. A wider one would mean an editor that duplicates the engine's
arithmetic in Lua, which is the double-coding this tree keeps avoiding:

    wu3d.summary()      "3 shots, 4.00 s, 24 fps"
    wu3d.shot(i)        "shot 0  1.60 s  on 1  cue 4"      (or nil past the end)
    wu3d.audio(path)    re-render the soundtrack from the record, returns a status string

Everything numeric comes from wu_film / wu_cut. The applet never computes a duration, so it cannot disagree with the
renderer about one.
*/
#include "wet.h"
#include "wet_lua.h"
#include "wb_lv.h"
#include "wu_film.h"
#include "wua_engine.h"   /* Wu, wu_run_file, film_bound: the applet loads the same script the renderer does */

#include <stdio.h>
#include <string.h>

static WuFilm *g_film;
static const char *g_script = "examples/film.lua";   /* argv[2] or $WU_FILM_SCRIPT override it */

/* The record the applet is editing — loaded from the SCRIPT, not rebuilt here.
 *
 * This function used to build the film with three `film_add` calls of its own: a fourth description of the same edit,
 * after the C renderer's and the Lua script's. It agreed with them by hand. The moment one duration changes in the
 * script, an applet that rebuilds the record shows the old one — and an editor that disagrees with the film about how
 * long a shot is has no reason to exist. `wu3d.summary()` is only worth reading if it reads what will be rendered.
 *
 * The path is `argv[2]` when given, else $WU_FILM_SCRIPT, else examples/film.lua, so a gate can point it at an
 * alternate edit and prove the applet is really reading the file. */
static int build_record(const char *script)
{
    if (g_film) return 1;
    Wu *vm = wu_new(64, 64);
    char err[256] = {0};
    if (!vm) return 0;
    if (!wu_run_file(vm, script, err, sizeof err)) {
        fprintf(stderr, "wet: cannot load the film script %s: %s\n", script, err[0] ? err : "failed");
        return 0;
    }
    g_film = film_bound();
    return g_film != NULL;
}

static double arg_num(const wb_lv_value *a, int n, int i, double def)
{
    if (i >= n) return def;
    if (a[i].t == WB_LV_NUM) return a[i].as.n;
    if (a[i].t == WB_LV_INT) return (double)a[i].as.i;
    return def;
}

static wb_lv_value l_summary(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    static char buf[160];   /* called once per applet, so a single buffer is safe here */
    (void)L; (void)a; (void)n; (void)ud;
    if (!build_record(g_script)) return wb_lv_str("no record");
    snprintf(buf, sizeof buf, "%d shots, %.2f s, %d fps",
             film_count(g_film), (double)film_duration(g_film), film_fps(g_film));
    return wb_lv_str(buf);
}

static wb_lv_value l_shot(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    /* wb_lv_str keeps a POINTER, it does not copy. One static buffer returned from every call left all three applet
       labels pointing at the same bytes, so every shot read as the last one — "shot 2" three times, with the tree
       built correctly and nothing else wrong. Rotate the buffers; a VM that borrows strings needs strings that
       outlive the call. */
    static char ring[8][160];
    static int ri;
    char *line = ring[ri++ & 7];
    int i = (int)arg_num(a, n, 0, -1);
    (void)L; (void)ud;
    if (!build_record(g_script) || i < 0 || i >= film_count(g_film)) return wb_lv_nil();
    FilmShot s;
    if (!film_shot(g_film, i, &s)) return wb_lv_nil();
    snprintf(line, 160, "shot %d   %.2f s   on %d   cue %d",
             i, (double)film_duration_of(g_film, i), film_hold_of(g_film, i), s.cue);
    return wb_lv_str(line);
}

static wb_lv_value l_audio(wb_lv *L, wb_lv_value *a, int n, void *ud)
{
    static char msg[200];
    const char *path = (n > 0 && a[0].t == WB_LV_STR) ? a[0].as.s : NULL;
    (void)L; (void)ud;
    if (!build_record(g_script) || !path) return wb_lv_str("no path");
    int ok = film_cues_to_wav(g_film, 48000.0f, path);
    snprintf(msg, sizeof msg, ok ? "soundtrack written: %s" : "soundtrack FAILED: %s", path);
    return wb_lv_str(msg);
}

/* Install the `wu3d` table into the applet's Lua state. Called after wet_lua_new, before the script runs. */
int wubu3d_wet_register(WetApp *app)
{
    wb_lv *L = (wb_lv *)wet_app_lua(app);
    if (!L) return 0;
    static const struct { const char *name; wb_lv_cfn fn; } fns[] = {
        { "summary", l_summary }, { "shot", l_shot }, { "audio", l_audio },
    };
    const int nf = (int)(sizeof(fns) / sizeof(fns[0]));
    wb_lv_table *t = wb_lv_table_new(L, 0, nf);
    for (int i = 0; i < nf; ++i) {
        wb_lv_value v;
        memset(&v, 0, sizeof v);
        v.t = WB_LV_CFUNCTION;
        v.as.cf.f = fns[i].fn;
        v.as.cf.ud = NULL;
        wb_lv_table_set(L, t, wb_lv_str(fns[i].name), v);
    }
    wb_lv_value tv;
    memset(&tv, 0, sizeof tv);
    tv.t = WB_LV_TABLE;
    tv.as.tab = t;
    wb_lv_set_global(L, "wu3d", tv);
    return 1;
}

/* The host picks the edit: argv[2], else $WU_FILM_SCRIPT, else examples/film.lua. Exposed so the gate can point the
   applet at a modified script and prove its numbers move with the file. */
void wubu3d_wet_set_script(const char *path)
{
    if (path && *path) g_script = path;
}

void wubu3d_wet_shutdown(void)
{
    film_free(g_film);
    g_film = NULL;
}
