/* wua_engine.h — what the wua layer's files say to each other, and nothing else.

The host is four translation units now, not one 532-line file:

    wua_engine.c   the engine object: scene, light rig, primitives, transforms, one render call
    wua_bind.c     the Lua surface — the `wu` table and the film record
    wua_tests.c    the host's own checks (ABI round-trips, a script that runs and renders)
    wua_main.c     wu3d_host

This header is the smallest set of declarations that lets those four talk. It is wua's header, not the engine's: no
engine module includes it, and the engine's own headers stay as narrow as they were. That distinction is the whole
reason the split is worth doing — a "host header" that engine modules started including would be the god header this
tree keeps avoiding.

`Wu` is defined here rather than hidden because wua_bind.c reads node positions through it and wua_engine.c writes
them; an opaque handle would add four accessor functions and buy nothing at this boundary, where both sides are the
same program's host layer rather than a public API.
*/
#ifndef WUA_ENGINE_H
#define WUA_ENGINE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_layout.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_shade.h"
#include "wu_raster.h"
#include "wu_text.h"
#include "wu_grade.h"
#include "wu_render.h"

/* the VM; only wua_bind.c needs it, but every unit sees the same header set by design */
#include "wb_lv.h"

#define MAX_LIGHTS 8

typedef struct {
    Scene scene;
    int w, h;
    int lights;
    V3 lpos[MAX_LIGHTS];
    float lint[MAX_LIGHTS];
    float fogd, fogh;
    V3 fogc;
} Wu;

/* ---- wua_engine.c ---- */
Wu   *wu_new(int w, int h);
void  wu_free(Wu *e);
Node *wu_node(Wu *e, const char *name);
void  wu_add_light(Wu *e, float x, float y, float z, float intensity);
void  wu_set_fog(Wu *e, float d, float h, float r, float g, float b);
int   wu_prim(Wu *e, const char *kind, const char *name, float x, float y, float z,
              float a, float b, float c, int r, int g, int bl);
int   wu_set_parent(Wu *e, const char *child, const char *parent);
int   wu_set_pos(Wu *e, const char *n, float x, float y, float z);
int   wu_set_rot(Wu *e, const char *n, float angle);
int   wu_set_scale(Wu *e, const char *n, float s);
int   wu_set_visible(Wu *e, const char *n, int v);
int   wu_render_ppm(Wu *e, const char *path, float ex, float ey, float ez,
                    float tx, float ty, float tz, float fov);

/* ---- wua_bind.c ---- */
void  install_wu_table(wb_lv *L);
wb_lv *make_state(Wu *e);
int   wu_run_src(Wu *e, const char *src, char *err, size_t errlen);
int   wu_run_file(Wu *e, const char *path, char *err, size_t errlen);

/* the film the last script built (wua_bind.c owns it) — NULL if no script declared one */
struct WuFilm *film_bound(void);

/* ---- wua_tests.c ---- */
extern int g_pass, g_fail;
void test_wua(void);
void test_abi(void);

#endif /* WUA_ENGINE_H */
