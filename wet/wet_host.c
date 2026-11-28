/* wet_host.c — run a .wet applet against the wuBu3D engine, headless.

The applet is built (measure/arrange runs, the tree exists), then every label it created is read back and printed.
That is the whole claim of this binding: a WPF-style applet is hosting the engine's film record, and the numbers on its
labels came from wu_cut rather than from the script.

    ./wu3d_wet wet/film.wet
*/
#include "wet.h"
#include "wet_lua.h"
#include "wb_lv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdlib.h>

int  wubu3d_wet_register(WetApp *app);
void wubu3d_wet_shutdown(void);

static char *slurp(const char *path, long *len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) { fclose(fp); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, fp);
    buf[got] = 0;
    fclose(fp);
    if (len) *len = (long)got;
    return buf;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "wet/film.wet";
    char err[256] = {0};

    WetApp *app = wet_app_new(460, 260);
    if (!app) { printf("wet: no app\n"); return 1; }
    WetLua *wl = wet_lua_new(app, err, sizeof err);
    if (!wl) { printf("wet: no lua: %s\n", err); wet_app_free(app); return 1; }

    /* the .WET binding's only non-applet entry point: which script holds the edit */
    extern void wubu3d_wet_set_script(const char *path);
    {
        const char *script = argc > 2 ? argv[2] : getenv("WU_FILM_SCRIPT");
        if (script) wubu3d_wet_set_script(script);
    }

    if (!wubu3d_wet_register(app)) { printf("wet: engine binding failed\n"); return 1; }

    char *src = slurp(path, NULL);
    if (!src) { printf("wet: cannot open %s\n", path); return 1; }
    const char *msg = wet_lua_run(wl, src, path);
    free(src);
    if (msg) { printf("wet: script error: %s\n", msg); return 1; }

    /* the tree the applet built, read back through the framework */
    static const char *ids[] = { "head", "s0", "s1", "s2" };
    const char *texts[4] = { NULL, NULL, NULL, NULL };
    for (int i = 0; i < 4; ++i) {
        WetWidget *w = wet_app_find(app, ids[i]);
        if (w) texts[i] = wet_label_text(w);
        printf("  %-5s %s\n", ids[i], texts[i] ? texts[i] : "(missing)");
    }
    printf("wet: applet %s built, %d label(s) read back\n", path,
           (texts[0] != NULL) + (texts[1] != NULL) + (texts[2] != NULL) + (texts[3] != NULL));

    wet_lua_free(wl);
    wet_app_free(app);
    wubu3d_wet_shutdown();
    return 0;
}
