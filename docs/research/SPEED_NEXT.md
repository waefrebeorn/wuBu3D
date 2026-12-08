# Speed next — re-profile first, then fog LUT and set cache

Researched 2026-12-08 (during check22; measured profile predates several
levers). Prior profile (film2 0-29, pre-LUT): post 72-237 ms/f, shade
36-233, set 87-328. The sRGB decode LUT landed since, and bloom is
already quarter-res (see below), so the old "bloom dominates post" reading
is stale. Re-measure on the current tree before cutting anything.

## Already built (do not redo — verified in code 2026-12-08)

- Bloom: `src/wu_post.c:112` `bloom()` is S=4 quarter-res with a
  max-pool threshold, radius/S, two blur iterations, bilinear upsample.
- Fog exp: `src/wu_shade.c` has `g_exp_lut` (257 entries) + `exp_neg_core`
  /`fast_exp_neg`, and the shade path already routes height/depth fog
  through them (`shade.c:461-474`); there is even a cold-path test
  (`shade_fog_inline`, WU_FOG_INLINE) so a build that dropped the table
  is caught. The old "fog calls expf per pixel" reading was stale.
- sRGB decode LUT, tiling, f16 normals, hive blocks all landed earlier.

So the re-profile is the whole job at this point: the measured split is
from before several of these landed.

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

## MEASURED 2026-12-09 -- what the probe actually costs

Grounding for the "is the 36-build/first-frame-per-shot cost cacheable geometry or
unavoidable render?" question. Two instruments, both gate-free and additive.

**1. A set build is fill-bound, not per-quad.** `classroom_probe --bench` (new mode) times
`film_build_set` alone (no `shade_pass` -- the probe never shades, it measures visibility) at
full and quarter resolution:

    720x405  21.30 ms/build, 328 quads  ->  0.0649 ms/quad
    180x101   1.38 ms/build, 328 quads  ->  0.00422 ms/quad
    time ratio 15.39 for a 16x pixel reduction

A per-quad cost would be flat across resolution; a per-pixel cost tracks pixels. It tracks
pixels (16x pixels -> 15.4x faster). So the ~3,600 quads a film2 set builds are not the
expensive part by count -- the near-field large quads (floor strips, backdrop) are, because
raster fill dominates. **Caching built geometry does not help; the probe is rendering.**

The 0.16 ms/quad on the film2 ground section (81 quads, 13.1 ms) is the same effect at
larger near-field quads -- those are the fill-bound ones, and they are the ones that must stay
for correct occlusion of the actors.

**2. The reframe exhaustive refine is correct; top-N is not a speedup.** `toon_solve.c` tries
the authored angle at full res first and clears immediately for most shots; when it does not
clear, it coarse-ranks the rest at half res then refines at full res. Measurements on the
shots that actually autofix (film2 2 shots, why 1 shot):

    WU_COARSE_Q=1 (quarter instead of half coarse)  -> 1.01x, picks identical
    WU_RF_TOP=2 (refine top-2 instead of all)        -> picks identical on the autofix shots
                                                        BUT 3.5x SLOWER overall (film2 0-119:
                                                        32.5 s exhaustive vs 116 s top-2)

The top-2 regression is the mechanism, not noise: a shot that would be cleared by angle #3 at
full res now fails all refined angles and falls into the standing-room mark-walk, which is
more work than the exhaustive refine it replaced. So the exhaustive refine stays; the 36-build
case is the price of not guessing which angle clears, and guessing wrong is worse. The knob
(WU_RF_TOP) is kept for analysis with the exhaustive default.

**Consequence for the standing goal:** the per-shot first-frame cost is unavoidable render
fill on a set that must be occluded against, at the resolution the measurement needs. The
remaining lever is not fewer builds and not cached geometry -- it is the near-field fill
itself (the 0.16 ms/quad ground quads) or accepting the first-frame cost as planning overhead.
Re-measure with `classroom_probe --bench` before chasing any further set optimization.

**3. A "hope prune" (skip the refine when no angle can clear) also fails.** The coarse pass
already scores angles 1..n-1 at half res, accurate to ~0.03, so an angle scoring below
`RF_CLEAR - 0.05` cannot clear at full res -- prune it and confirm only the best angle once.
Implemented behind `WU_RF_PRUNE=1` and rejected on evidence, not taste:

    why 0-60   prune 15.9s md5 d042df8bca56   vs exhaustive 35.1s md5 8845e2f3be31  -> different frames
    why 0-119  prune 129.6s md5 84ec0402c28e  vs exhaustive 120.1s md5 5edbd886c273 -> different AND slower

The prune changes frames (the standing-room start lands differently) and is not faster on the
longer run -- the extra walk it triggers costs more than the full-res refines it skips. Same
outcome as top-N: any refinement that skips a full-res build changes the picture without
buying time, because the fallback path is the expensive one. The exhaustive refine is kept as
shipped. Pattern recorded: for this solver, correctness of the pick is worth more than the
full-res builds, and the cheaper paths all route into the standing-room walk.
