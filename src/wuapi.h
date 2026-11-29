/* wuapi.h — the plain-C ABI of the engine host.
   Every symbol here is exported on purpose: this is the surface a .NET P/Invoke declaration binds to, and a `static`
   function cannot be P/Invoked at all. They were static until the host layer was split, which made the ABI ship as
   documentation rather than as a linkable contract.

       [DllImport("wu3d")] static extern IntPtr wu_new(int w, int h);
       [DllImport("wu3d")] static extern int wu_prim(IntPtr e, string kind, string name, float x, ...);

   Nothing else about the engine is public: the types below are opaque, the arguments are int, float, char* and void*,
   and there is no struct layout to agree on across the boundary. */
#ifndef WUAPI_H
#define WUAPI_H

#include "wu_frame.h"
#include "wu_camera.h"
#include "wu_scene.h"          /* Node: a borrowed handle, never owned by the caller */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Wu Wu;            /* opaque: the host's context */

Wu  *wu_new(int w, int h);
void wu_free(Wu *e);

void  wu_add_light(Wu *e, float x, float y, float z, float intensity);
void  wu_set_fog(Wu *e, float d, float h, float r, float g, float b);
int   wu_prim(Wu *e, const char *kind, const char *name, float x, float y, float z,
              float a, float b, float c, int r, int g, int bl);
int   wu_set_parent(Wu *e, const char *child, const char *parent);
int   wu_set_pos(Wu *e, const char *n, float x, float y, float z);
int   wu_set_rot(Wu *e, const char *n, float a);
int   wu_set_scale(Wu *e, const char *n, float s);
int   wu_set_visible(Wu *e, const char *n, int v);
int   wu_render_ppm(Wu *e, const char *path, float ex, float ey, float ez,
                    float tx, float ty, float tz, float fov);

void  wu_update(Wu *e);                       /* commit transforms, so world matrices are readable */
Node *wu_node(Wu *e, const char *name);       /* borrowed; NULL when the name is unknown */
int   wu_light_count(Wu *e);                  /* lights currently set */
float wu_fog(Wu *e);                          /* fog distance, 0 when none */

int   wu_run_src(Wu *e, const char *src, char *err, size_t errlen);
int   wu_run_file(Wu *e, const char *path, char *err, size_t errlen);

#ifdef __cplusplus
}
#endif
#endif
