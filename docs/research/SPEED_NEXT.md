# Speed next — re-profile first, then fog LUT and set cache

Researched 2026-12-08 (during check22; measured profile predates several
levers). Prior profile (film2 0-29, pre-LUT): post 72-237 ms/f, shade
36-233, set 87-328. The sRGB decode LUT landed since, and bloom is
already quarter-res (see below), so the old "bloom dominates post" reading
is stale. Re-measure on the current tree before cutting anything.

## Lever 1 (superseded): quarter-res bloom is ALREADY built

src/wu_post.c:112 `bloom()` is S=4 with a max-pool threshold, radius/S,
two blur iterations, bilinear upsample. Note the mismatch worth checking
when profiling: `post_defaults` (line 97) carries threshold 0.0,
strength 0.0, radius 8, while the stage passes its own bloom params, so
the effective bloom is the stage's. The old WU_NO_BLOOM numbers
(48-149 ms post) predate the S=4 change; re-measure rather than trust
them. No work queued here.

## Lever 2: fog exp via the existing exp LUT

`shade_fog_amount` (src/wu_shade.c) calls expf twice per shaded pixel
(height falloff + depth) while `g_exp_lut` already exists for another
path. Route fog through a clamped-range table: exp(-x) for x in [0, 16]
in 4096 entries + linear interp (max rel err ~1e-4), saturating outside.
Expected sub-1-LSB pixel deltas; gate on regress + dhash 0/64 and the
shade phase in WU_PROF before/after.

## Lever 3 (biggest remaining suspect): per-frame set build

film_build_set (tools/film_sets.c) draws the ground as 4 compass strips x
9 columns x 9 exponential depths (~324 tex_quads) plus room walls, the
ceiling strip, rug/pictures/beams/door/counter/pot/plate, for EVERY
frame of a shot even when the camera is bit-identical. The set depends on
the eye, not the frame index.

Design: key the build on the eye; when the eye is bit-identical, reuse
the previous frame's accumulated set contribution instead of re-drawing
it. The right primitive is a pre-rendered set image + depth composited
before the actors (a set-only pass through the same lights), which is a
larger change (deferred G-buffer merge). Start with the cheap version:

- locked camera (eye and target bit-identical to the previous frame):
  render the set once into an offscreen frame, copy its pixels + depth,
  then run the actor/deferred pass over it;
- moving camera: keep the live per-frame build.

The copy is exact, so the gate is: locked-off shots byte-identical to
today (per-frame md5 on a static-shot film), plus the usual
det/regress/subject/flags gates, plus vision on one locked wide and one
moving shot. This only pays for static or slowly-static shots; measure
the split before promising a number.

## Sequencing

Re-profile (WU_PROF film2 0-29) on the current tree -> lever 2 (fog LUT,
contained) -> measure the set/static split -> lever 3 if it holds.
Each land: gate + publish, no baseline regenerated to make a red gate green.
