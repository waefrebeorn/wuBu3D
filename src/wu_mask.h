/* wu_mask.h — one measured silhouette, attributed to the body that owns each of its pixels.

   THE BAND. Visibility has always been measured by rasterising a body into its own depth buffer and comparing that
   buffer with the scene's depth at the same pixels: scene nearer than the mask by more than 10 cm is an occluder,
   nearer by less is the same body drawn through a different path. That 10 cm exists because the mask and the body in
   the scene are the SAME mesh drawn twice, and the two draws disagree by a few millimetres (measured: 0.005-0.047 m).

   BETWEEN TWO BODIES the band is a blind spot exactly its own width. At 5 cm of separation the body in front sits
   inside the tolerance, so the body behind claims the front body's pixels as its own and both read 1.00 visible while
   one is standing in front of the other. Nothing throws and nothing is discarded: the frame is measured wrongly, which
   is the failure a gate that only watches for refusals cannot see.

   THE OWNER IS GEOMETRY, NOT A TOLERANCE. Given the other body's own depth buffer, the nearest surface at a pixel
   owns it. A surface in front by more than WU_MASK_TOUCH_EPS is the other body (`over`, counted in `hidden`); closer
   than that is `touch`, because a depth buffer cannot separate the two and inventing a winner would be worse than
   saying so. `stray` is the part of the mask that agrees with no surface at all — the phantom a wrong-pose mask
   produces, and the only thing that can invalidate a reading. The veto's arithmetic is a property of this function:
   seen == fit + stray.

   This lived in tools/ once, where only a film could call it and only a shell gate could see it. It is a rule about
   depth buffers, so it lives in the engine and the unit suite owns it. */
#ifndef WU_WU_MASK_H
#define WU_WU_MASK_H

typedef struct {
    long  seen;        /* mask px with nothing in front, whether or not they are this body (fit + stray) */
    long  hidden;      /* mask px with something in front: the other body, or the set */
    long  over;        /* the part of `hidden` that is the other body */
    long  below;       /* the part of `hidden` below the frame's midline */
    long  fit;         /* mask px within FIT_EPS of the scene's own depth: the drawn body */
    long  stray;       /* mask px that agree with no surface at all: a phantom */
    long  touch;       /* mask px where the other body is in front by less than TOUCH_EPS */
    float fh;          /* the mask's height as a fraction of the frame */
    /* the worst set-occlusion pixel, for WU_VIS_PROBE; -1 when there was none */
    int   probe_x, probe_y;
    float probe_gap;
} WuMask;

#define WU_MASK_FIT_EPS   0.10f   /* the 10 cm that has always meant "two draws of one body, not two bodies" */
#define WU_MASK_TOUCH_EPS 0.01f   /* closer than this and the depth buffer cannot say which body owns the pixel */
#define WU_MASK_FAR       1e29f   /* the depth buffer's "nothing was drawn here" */

/* Attribute every pixel of `mask_z` (this body's own depth, w*h, WU_MASK_FAR where empty) to this body, to
   `other_z` (the co-star's depth, or NULL when the caller has one body), or to the set (`scene_z`).
   `flat` != 0 ignores `other_z` and restores the single-mask arithmetic, so a test can run the defect and the fix
   through one function. Returns 1 when the mask covered at least one pixel. */
int wu_mask_attribute(const float *mask_z, const float *other_z, const float *scene_z,
                      int w, int h, int flat, WuMask *out);

#endif /* WU_WU_MASK_H */
