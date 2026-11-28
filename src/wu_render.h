/* wu_render — module of the wu3d engine (ranges [(1478, 1529), (1530, 1539), (2428, 2441), (2442, 2663)] of the former single TU). */
#ifndef WU_WU_RENDER_H
#define WU_WU_RENDER_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_mesh.h"
#include "wu_scene.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_shade.h"
/* wu_raster.h, wu_shadow.h, wu_ink.h and wu_check.h named nothing this header uses: ShadowMap reaches consumers
   through Frame (by value), which is why the shadow include looked necessary and was not. A unit that needs one of
   these includes it itself — the header that names a type is the header that includes it. Verified by a clean build of
   the whole tree, not by the static tool, which also wanted to remove wu_math.h and wu_scene.h and was wrong. */


typedef struct {
    Frame f;               /* shallow copy: pointers shared, band/counters private */
    Cam cam;
    Scene *scene;
    int deferred;
    int shade;             /* 0 = raster only, used to split raster cost from lighting cost */
} BandJob;

/* Two entry points, and choosing the wrong one fails silently — which is why they are named for the path rather
   than one of them being called "draw_mesh". FORWARD shades each triangle as it rasterises into f->rgb. DEFERRED
   writes the G-buffer (albedo, normal, world position, depth) for a later shade_pass. Calling forward on a deferred
   frame leaves the G-buffer empty under those pixels, and shade_pass then overwrites the frame from that empty
   buffer: a lit box came out black, with every assertion passing. */
void draw_mesh_forward(Frame *, Cam *, Mesh *, M4 , int , int);
/* How many times a mesh was drawn on the wrong path for its frame (forward on deferred, or deferred on forward).
   The call still proceeds — a renderer in the middle of a frame should not abort — but it is counted and reported
   once on stderr, because the failure mode is a black object with every assertion passing. */
int  draw_path_warnings(void);
void draw_mesh_deferred(Frame *f, Cam *cam, Mesh *m, M4 world, int two_sided);
void draw_unlit_pass(Frame *, Cam *, Node *);
void draw_scene(Frame *, Cam *, Node *);
int write_ppm(const char *, Frame *);
void render_scene(Frame *, Cam *, Scene *);
void * band_worker(void *);
void render_scene_mt(Frame *, Cam *, Scene *, int , int);
double now_ms(void);
Scene * bench_scene(void);
void run_bench(int , int);

#endif /* WU_WU_RENDER_H */
