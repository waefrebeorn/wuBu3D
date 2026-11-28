/* wua_engine.c — the host's engine object: a scene, a light rig, primitives and one render call.

The plain-C half of the wua layer. Nothing here knows about Lua; wua_bind.c is the only file that does. */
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

#include "wua_engine.h"

/* ---------------------------------------------------------------- context */

/* `Wu` itself lives in wua_engine.h: wua_bind.c reads node positions through the same object, and a struct that only
   one of the two files could see would have needed four accessors to say nothing. */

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

Node *wu_node(Wu *e, const char *name) { return node_find(e->scene.root, name); }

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

