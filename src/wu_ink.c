/* wu_ink implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_ink.h"
#include <stdio.h>
#include <string.h>


/* ---------------------------------------------------------------- ink (/outline) pass */

/* A cartoon engine without an outline is a renderer wearing a hat. The G-buffer already holds depth
   and normal, so the ink is a detection problem, not a modelling one: a pixel is ink when a neighbour
   differs in depth (silhouette against the background or a hard step), or in normal (a crease), or is
   part of the background edge where an object ends. Runs once, after shading, over the whole image. */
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
        write:
            f->rgb[i * 3]     = (uint8_t)(f->rgb[i * 3]     * (1.0f - strength));
            f->rgb[i * 3 + 1] = (uint8_t)(f->rgb[i * 3 + 1] * (1.0f - strength));
            f->rgb[i * 3 + 2] = (uint8_t)(f->rgb[i * 3 + 2] * (1.0f - strength));
        }
    }
    return painted;
}

/* near-plane clipping: a quad whose vertices straddle the camera plane becomes a polygon.
   This is the bug that made every large ground plane disappear: unclipped vertices project to
   tens of thousands of pixels and the triangle covers nothing. */
