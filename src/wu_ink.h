/* wu_ink — module of the wu3d engine (ranges [(1415, 1455)] of the former single TU). */
#ifndef WU_WU_INK_H
#define WU_WU_INK_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_frame.h"
#include "wu_camera.h"   /* the hull pass takes a camera and a mesh; the image pass needs neither */
#include "wu_mesh.h"



float ink_weight_at(const Frame *, float );
/* One ink pixel: the value `v` after the line is laid on it, given `strength` (0..1) attenuated by
   `weight` (the depth curve's 0..1 result). Darkening is a multiply, which cannot register on a pixel
   that has almost no value left. Where that multiply would leave less than f->ink_min_contrast*weight
   of contrast, the line is lifted by that much instead, so a black object inside a shadow still shows
   an edge. With ink_min_contrast 0 this is exactly the old `v * (1 - strength*weight)`. */
float ink_apply(const Frame *, float , float , float );
int ink_pass(Frame *, float , float , float);

/* The other half of the outline: an INVERTED HULL.
   Rasterises the mesh's back faces with every vertex pushed out along its normal by `width_px` device pixels, so the
   shell pokes past the silhouette while the depth test hides everything inside it. `ink_pass` is a detection pass on
   depth and normal: it finds creases and interior contours, and it cannot find an object's edge against a background
   of the same value. The hull can, because it draws the edge instead of looking for it.

   The extrusion is `width_px * z / f` in world units — the world size of one device pixel at that vertex's depth —
   so the line is the same thickness near and far. A world-space constant would give a fat line on a close-up and a
   hairline on a wide shot, which is the mistake that makes hull outlines look bolted on.

   Draws into the deferred G-buffer (albedo, normal, depth) like any other surface, so the shading pass lights it;
   pass a near-black colour for an ink line. Call it AFTER the object's own geometry. Returns pixels painted. */
int ink_hull(Frame *f, Cam *cam, const Mesh *m, float width_px, V3 colour);

#endif /* WU_WU_INK_H */
