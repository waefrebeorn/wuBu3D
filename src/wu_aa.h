/* wu_aa — antialiasing: analytic coverage, FXAA, temporal accumulation.

Ingested from legacy/render3.c. Kept apart from wu_post because none of these are grading — they are all
about the edge between two colours, and the blocky look lives or dies on whether that edge stays crisp while
stopping the stair-step crawl.

The distinction that matters: coverage is ANALYTIC (you know where the edge is), FXAA is a filter (you only
know the pixels), TAA is history (you know the last frame). They are not interchangeable and each one has a
failure mode the others do not.
*/
#ifndef WU_WU_AA_H
#define WU_WU_AA_H

#include "wu_frame.h"

/* Coverage of a pixel by a half-plane whose signed distance to the pixel centre is `edge_sd` (positive
   inward), sampled on a rotated grid. An edge through the centre must give exactly 0.5 — a single boolean
   test can never produce that, which is why 1-sample coverage is the degenerate case and not the default. */
float aa_coverage(float edge_sd, int samples);

/* FXAA: one pass, luma-driven, blends along the edge normal only where the local contrast passes `thresh`.
   A flat image is returned byte-identical — that is the negative control, and it is the whole reason the
   contrast gate exists: a filter that touches every pixel blurs the style away. */
void aa_fxaa(Frame *f, float thresh);

/* Temporal accumulation with a history clamp: a pixel whose difference from its reprojected history exceeds
   `clamp_col` takes the CURRENT value instead of blending, so a hard cut or a teleport does not smear across
   frames. `mv` is a per-pixel motion vector in pixels, either NULL (assume static) or w*h*2 floats. */
void aa_taa(Frame *out, const Frame *cur, const Frame *prev, const float *mv,
            float feedback, float clamp_col);

#endif /* WU_WU_AA_H */
