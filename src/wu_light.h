/* wu_light — the rig: what lights a scene, and the presets that make a scene lightable without arithmetic.

Until now every caller filled `f->lights[]` / `f->lint[]` by hand, and the first hand-written rig in this tree came out
black because the arrays were never set at all. Even the rig that followed cost three render iterations: the shader
divides by `(1 + d²)`, so a key that reads correctly at 4 m is invisible at 10 m, and intensity had to be tuned per
camera. That is not art direction, it is unit conversion by trial.

So the module owns two things:

  * **A light set with colour.** Position, intensity, colour. `rig_apply()` writes it into a Frame, clamped to the
    eight lights the shader has.
  * **Presets that are distance-invariant.** `rig_three_point()` is given a subject and a working distance and
    pre-multiplies the falloff — `intensity = strength · (1 + dist²)` — so moving the camera back and the rig with it
    changes the framing and NOT the exposure. There is a test that places the same rig at 4 m and 12 m and requires the
    lit value to agree within 1 %.

Deliberately absent: shadows (the shadow map is a pass, not a light), spot cones, area lights, and any notion of a
light's "size". Those are renderer features; this module answers "which lights, how bright, what colour".
*/
#ifndef WU_WU_LIGHT_H
#define WU_WU_LIGHT_H

#include "wu_math.h"

typedef struct Frame Frame;

#define RIG_MAX 8                 /* the shader's fixed array; rig_apply clamps rather than failing */

typedef struct WuRig WuRig;

WuRig *rig_new(int cap);
void   rig_free(WuRig *r);
/* Returns the light's index, or -1 when the rig is full or the colour/intensity is degenerate. */
int    rig_add(WuRig *r, V3 pos, float intensity, V3 colour);
int    rig_count(const WuRig *r);
/* Copy the rig into a frame: positions, intensities, colours. Returns how many were written (<= RIG_MAX). */
int    rig_apply(const WuRig *r, Frame *f);

/* A three-point rig around `subject` at `dist` metres.
   `strength` is the KEY light's own contribution on a white surface facing it. The total on that surface is about
   1.48 × strength once ambient (0.22), fill and rim are counted — measured, not assumed: a strength of 1.0 reads
   1.477. The falloff is pre-multiplied, so the same strength holds at any distance.
   Key from front-left and above, fill from front-right and low at a third of the key, rim from behind at 1.5×. */
void   rig_three_point(WuRig *r, V3 subject, float dist, float strength,
                       V3 key_col, V3 fill_col, V3 rim_col);

/* The estimated lit value this rig produces at a surface with normal `nrm` at `at` — the number `strength` claims to
   be. Exposed so a caller (and a test) can check the claim without rendering a frame. */
float  rig_lit_value(const WuRig *r, V3 at, V3 nrm);

#endif /* WU_WU_LIGHT_H */
