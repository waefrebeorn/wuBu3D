/* wu_ink implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_ink.h"
#include <string.h>


/* ---------------------------------------------------------------- ink (/outline) pass */

/* A cartoon engine without an outline is a renderer wearing a hat. The G-buffer already holds depth
   and normal, so the ink is a detection problem, not a modelling one: a pixel is ink when a neighbour
   differs in depth (silhouette against the background or a hard step), or in normal (a crease), or is
   part of the background edge where an object ends. Runs once, after shading, over the whole image. */
/* One global strength made a close-up and a wide shot carry the same line: a rim two metres from the
   lens and a rim thirty metres out were both multiplied by 0.70. In a frame, distance thins the line
   the same way it lifts the surface toward the fog — the ink's own contrast is what aerial perspective
   eats. Weight is a smoothstep from 1 at ink_near to ink_far_scale at ink_far, and it holds that floor
   past ink_far: a silhouette that fades to nothing reads as a hole in the object, not as depth.
   Fading toward the fog colour is what attenuating the darkening does — at weight 0 the pixel keeps its
   shaded value, and the shade pass has already pushed that toward f->fogc. */
float ink_weight_at(const Frame *f, float z)
{
    if (!(f->ink_far > f->ink_near) || !(f->ink_far_scale < 1.0f)) return 1.0f;
    if (!(z > f->ink_near)) return 1.0f;              /* also catches NaN: an unknown depth inks as near */
    float floor_w = f->ink_far_scale > 0.0f ? f->ink_far_scale : 0.0f;
    if (z >= f->ink_far) return floor_w;
    float t = (z - f->ink_near) / (f->ink_far - f->ink_near);
    t = t * t * (3.0f - 2.0f * t);                    /* smoothstep: no visible kink where the fade starts */
    float w = 1.0f - t * (1.0f - floor_w);
    return w < 0.0f ? 0.0f : (w > 1.0f ? 1.0f : w);
}

int ink_pass(Frame *f, float depth_rel, float normal_cos, float strength)
{
    if (!f->alb || !f->gnrm) return 0;
    int painted = 0;
    const int W = f->w, H = f->h;
    for (int y = 1; y < H - 1; ++y) {
        for (int x = 1; x < W - 1; ++x) {
            int i = y * W + x;
            if (f->zb[i] >= 1e30f) continue;                  /* sky is not ink */
            float z = f->zb[i];
            for (int k = 0; k < 2; ++k) {                     /* right, then down */
                int j = k == 0 ? i + 1 : i + W;
                if (f->zb[j] >= 1e30f) {                      /* silhouette against the background */
                    painted++;
                    goto write;
                }
                float zz = f->zb[j];
                if (fabsf(zz - z) / z > depth_rel) { painted++; goto write; }
                float d = f->gnrm[i * 3] * f->gnrm[j * 3] + f->gnrm[i * 3 + 1] * f->gnrm[j * 3 + 1] +
                          f->gnrm[i * 3 + 2] * f->gnrm[j * 3 + 2];
                if (d < normal_cos) { painted++; goto write; }
            }
            continue;
        write: {
            float s = strength * ink_weight_at(f, z);     /* the same line, weighted by how far it is */
            f->rgb[i * 3]     = (uint8_t)(f->rgb[i * 3]     * (1.0f - s));
            f->rgb[i * 3 + 1] = (uint8_t)(f->rgb[i * 3 + 1] * (1.0f - s));
            f->rgb[i * 3 + 2] = (uint8_t)(f->rgb[i * 3 + 2] * (1.0f - s));
        }
        }
    }
    return painted;
}

/* near-plane clipping: a quad whose vertices straddle the camera plane becomes a polygon.
   This is the bug that made every large ground plane disappear: unclipped vertices project to
   tens of thousands of pixels and the triangle covers nothing. */
