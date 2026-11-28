/* wu_ramp — the tone ramp: turning a continuous light term into bands you can see the edges of.

A physically-based renderer answers "how much light" with a continuous function. A drawn frame answers it with a
small number of flat tones separated by a hard line, and those tones are not darker versions of one colour: the
shadow side of a face is cooler and less saturated, the lit side warmer. That is the whole reason cel shading reads
as authored rather than as a dim render.

So the ramp is not "quantise the shaded value". Quantising after the fact gives grey bands with the wrong hue,
because the hue shift has to happen to the *albedo* before energy is scaled. This module owns that: tone in, banded
tint out.

Why not reuse `wu_particles`' `FxStop` ramp? Same shape, different question. A particle ramp is indexed by age and
returns a premultiplied RGBA; this one is indexed by a normalised light term and returns a multiplier on albedo,
plus the edge-coverage rule that stops a band boundary from stair-stepping. Sharing the sampler would mean either
particles carrying band-edge logic they do not need, or shading carrying a particle header. Two samplers of five
lines each is the cheaper mistake to make.

Two rules this module is built around:

  * An identity ramp must be a true pass-through. One band at tint 1.0 returns the albedo bit for bit, so switching
    banding on and off is a controlled change: identity proves the plumbing, not the effect.
  * Band edges are anti-aliased from the *screen-space derivative of the tone*, not from geometry samples. A band
    edge runs through the middle of a triangle, so MSAA never sees it — the width has to come from the shading
    function. `ramp_edge` takes that derivative as `dw`, and with `dw = 0` it degenerates to a hard step, which is
    what a flat surface should have.

This does not conserve energy, deliberately: a second band at tint 0.4 removes light the BRDF said was there. That
is the point of stylisation and it is why the tint is a colour, not a scalar.
*/
#ifndef WU_WU_RAMP_H
#define WU_WU_RAMP_H

#include <math.h>

#define WU_RAMP_MAX 8

/* One flat tone. `at` is where the band starts on the 0..1 tone axis; band 0 always starts at 0.
   `tint` multiplies albedo and is an artist colour: 0.55,0.60,0.78 is a cool shadow, 1.12,1.02,0.86 a warm light. */
typedef struct { float at; float tint[3]; } RampBand;

/* A value, not a handle: eight bands and a softness, so it lives on the stack next to the material it belongs to.
   Nothing to allocate, nothing to own, no lifetime to get wrong — unlike `WuCut`, where the shot list grows. */
typedef struct { RampBand b[WU_RAMP_MAX]; int n; float soft; } ToneRamp;

/* Identity: one band, tint 1,1,1. Every value passes through unchanged; the control for a banding change. */
void  ramp_identity(ToneRamp *r);

/* Append a band. `at` is clamped to (last, 1] so the array stays sorted; returns 0 when full or unordered. */
int   ramp_add(ToneRamp *r, float at, float tr, float tg, float tb);

/* Half-lambert wrap of N.L into 0..1. k = 0 keeps the hard terminator at N.L = 0; k = 1 is the classic
   half-lambert t = (ndl + 1) / 2 that puts the terminator at 180 degrees, which is what makes a sphere read
   softly instead of creasing at the light's edge. One formula for both: t = clamp((ndl + k) / (1 + k)). */
float ramp_wrap(float ndl, float k);

/* Which flat band contains this tone. Clamps t; always a valid index for n >= 1, never -1. */
int   ramp_band_at(const ToneRamp *r, float t);

/* Coverage of the edge at `at`: 0 below, 1 above, exactly 0.5 at the threshold whatever the width.
   `soft` is the band's authored softness, `dw` the caller's half screen-space derivative of the tone.
   With soft + dw < 1e-6 this is a hard step — the correct answer for a flat surface. */
float ramp_edge(float t, float at, float soft, float dw);

/* The shading call: multiply albedo by the banded tint at tone t, widening the boundary by dw.
   Bands are blended in order, so overlapping edges degrade to a smooth ramp instead of inverting. */
void  ramp_shade(const ToneRamp *r, float t, float dw, const float alb[3], float out[3]);

#endif /* WU_WU_RAMP_H */
