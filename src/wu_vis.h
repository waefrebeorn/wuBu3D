/* wu_vis — visibility: what is in front, what can be skipped, and how transparent surfaces compose.

Three retired files collapse into this one because they answer the same question from three angles:

    visbuf   rasterise an ID per pixel plus depth — shade only what survived (legacy/visbuf.c)
    occl     test an object's screen rectangle against last frame's depth — skip whole meshes (legacy/occl.c)
    oit      order-independent transparency by weight, so glass does not need sorting (legacy/oit.c)

All three read or write a depth-style buffer of W*H floats, so they share one module and one convention:
larger z is farther, an empty pixel is >= 1e29. `wu_frame`'s zb already uses exactly this.
*/
#ifndef WU_WU_VIS_H
#define WU_WU_VIS_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "wu_math.h"
#include "wu_frame.h"

#define WU_VIS_FAR 1e29f

/* --- visibility buffer: nearest triangle id per pixel --------------------------------------------- */

typedef struct {
    float x0, y0, z0;   /* screen-space triangle (z = view depth) */
    float x1, y1, z1;
    float x2, y2, z2;
    int   id;           /* caller's identity for this triangle */
} VisTri;

/* Writes `out_id` (-1 where empty) and `out_z` (depth). Returns the number of covered pixels. */
int vis_raster(const VisTri *tris, int ntris, int w, int h, int32_t *out_id, float *out_z);

/* --- occlusion: can a screen rectangle be hidden by what is already in the depth buffer? ----------- */

/* 1 = possibly visible, 0 = certainly hidden. Returns the count of visible boxes when given `n` boxes. */
int vis_box_visible(const float *zb, int w, int h, float x0, float y0, float x1, float y1, float near_z);
int vis_cull(const float *zb, int w, int h, const float *boxes /* n*4: x0,y0,x1,y1 */,
             const float *near_z, int n, uint8_t *out_visible);

/* --- order-independent transparency: weighted blended (McGuire & Bavoil) ------------------------- */

typedef struct {
    float *acc;         /* w*h*3 accumulated premultiplied colour */
    float *rev;         /* w*h revealing weight */
    int w, h;
} OitBuffer;

int  oit_init(OitBuffer *b, int w, int h);
void oit_free(OitBuffer *b);
void oit_clear(OitBuffer *b);
/* one fragment: premultiplied rgb, coverage alpha in 0..1, view depth, and a depth scale that sets how
   strongly nearer fragments win */
/* McGuire's weighted-blend falloff, clamped to [0.01a, 3000a]: the floor keeps a distant face from
   vanishing entirely, the ceiling keeps a fragment on the near plane from swamping every other layer.
   `scale` multiplies z before the curve, so a caller can retune the depth response without editing the
   formula. One implementation: oit_add calls this, and callers who need the weight alone call it too. */
float oit_weight(float alpha, float z, float scale);
void oit_add(OitBuffer *, int , int , V3 , float , float , float );
/* composite over the opaque frame: out = f->rgb * (1 - coverage) + accumulated colour */
int  oit_resolve(const OitBuffer *b, Frame *f);

#endif /* WU_WU_VIS_H */
