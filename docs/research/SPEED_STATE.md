# Speed state — measured 2026-12-08, after check24 (62 PASS, rc=0)

`film2 --from=0 --to=9`, WU_PROF, four consecutive runs:

| run | total | set | shade | finish | post |
|-----|-------|-----|-------|--------|------|
| 1   | 244 ms | 86  | 61   | 33   | 49  |
| 2   | 565 ms | 198 | 159 | 78   | 113 |
| 3   | 598 ms | 216 | 165 | 82   | 107 |
| 4   | 664 ms | 257 | 174 | 76   | 128 |

**Median ~581 ms/frame (~1.7 fps at 540x960).** The first run is ~2.4x
faster: cold CPU frequency, cold page cache for the binary and its data,
and possibly another agent session on the shared box (the publish script
documents two sessions on this worktree). Single-run profiles are
unusable — always repeat and take the median.

## Where it goes (median run)

- set ~200 ms (35%)
- shade ~165 ms (29%)
- post ~110 ms (19%)
- finish ~78 ms (14%)
- actor ~10 ms

Inside the set phase, `film_build_set`'s own PROFBS split is much cheaper
than the phase total: ground 2-14 ms, rest+street 7-58 ms. So the set
phase is NOT mostly the set build — it includes the stage's other set work
(props, shadow maps, whatever else the stage labels "set"). That needs the
stage's finer labels before cutting anything there.

## Clean non-PROF numbers (the build that matters)

`./film2` without WU_PROF (the profiling build's own timers add overhead):
10 frames 0-9 in 4.92 s (492 ms/frame); 10 frames 200-209 in 3.13 s
(313 ms/frame). So the true rate is **~2-3 fps at 540x960**, shot-dependent,
not the 1.7 fps the PROF build implied and not the 162 ms of the first
warm run. A single range is still one sample — ranges and repeats are
what the table above is for.

## Earlier "162 ms" was a cache/warm artefact

The first profile in this session reported set 60 / shade 44 / post 30 /
finish 20 (~162 ms). That was a warm run. Do not use it as the baseline;
the honest number is ~581 ms median with a 244-664 ms spread.

## Already built (verified in code, do not redo)

- Bloom quarter-res: src/wu_post.c:112 (S=4, max-pool threshold,
  radius/S, 2 blur iterations, bilinear upsample).
- Fog exp table: src/wu_shade.c g_exp_lut/exp_neg_core/fast_exp_neg,
  wired at :461-474 with a cold-path guard (WU_FOG_INLINE).
- sRGB decode LUT, tiling, f16 normals, hive block mesh.

## Ranked next (measurement first, then cut)

1. Get the stage's set-phase sub-labels (props/shadows vs build) so the
   200 ms is attributed instead of guessed.
2. If shadow maps are the set cost: they are per-frame and per-light; a
   static shadow map cached per camera is the same shape of win as the
   set pre-render.
3. Post (~110 ms): bloom is already quarter-res; lens/grain/CA per-pixel
   over 518k px; the sRGB LUT is a table so it should be cheap — measure
   with WU_NO_* flags again on a cold run, not a warm one.
4. Finish (~78 ms): likely the DOF composite; check its tap count.

Rule for this file: every number carries the run conditions (frames,
repetitions, median, machine state). A single profile run is not a
measurement.


## 2026-12-08: the set rebuild is the cost, and it runs 3x per frame

`WU_PROF=1 ./film2 --from=0 --to=9` prints the film_build_set sub-timers as
`PROFBS ground` and `PROFBS rest+street` -- one pair per call, so six lines
per frame for three calls. Measured on a cold tree (12.8k-tet body work on
the same box was running in the background, so treat absolute numbers as an
upper bound):

  ground      2.2 - 140.0 ms   (usually 2-14, spikes to 140)
  rest+street 8.1 - 221.2 ms   (usually 15-80, spikes to 221)

Call sites in the tree (each is a full set build -- floor strips + street
lane + backdrop + props, then the cast if a mesh is passed):
  - tools/toon_camera.c:563  main set, cast = NULL, A's anchor
  - tools/film_draw.c:45     builds the set with a cast mesh and a position shift

That is consistent with a per-actor rebuild, but the measurement does NOT
support it: hiding an actor (WU_HIDE_ACTOR=1 / =2) leaves the PROFBS line
count unchanged (74 lines for the sampled range in all three cases). So the
calls are not one per drawn actor -- they are more likely one per shadow
caster or per set layer. Do not build the "set once, draw the actor into it"
plan on this premise; the call count per frame has to be attributed before
any refactor, or a correct optimisation will simply move the same work to
the same place.

The 140/221 ms spikes are worth isolating separately -- they are not the
typical cost and they decide whether the win is a 2x or a 10x.

Next measurement before touching code: label each of the six calls (call
index + the cast pointer it was handed) so the per-frame set is attributed
by evidence, not by call-site reading. Only then is a refactor scoped.

## Research basis for the fix (2026-12-08)

The pattern is the dirty flag, not a clever rebuild: the static set is
primary data, its derived geometry is cached, and the cache is invalidated
only when the primary data changes. Two sources:

- Game Programming Patterns, "Dirty Flag": world transforms are derived
  once and reused; the flag is set by the primary data and cleared when the
  derived data is consumed. "A move of anything else must not dirty it."
- A UE-style VSM pipeline study (github.com/vibegameengine/...ue-pipeline-
  study-and-plan): two physical depth copies, a static layer and a dynamic
  layer; the static layer re-renders only when staticGeoVersion, the light,
  or the snapped cascade origin moves a whole texel. Its explicit
  property is the one this fix needs: **a camera move invalidates
  nothing.** Cascade origins are snapped to the shadow-texel grid so
  translation neither shimmers nor dirties the layer.

Applied to this codebase the split is already visible in the profiler's
own labels: `rest+street` is the world-space street lane + backdrop (camera
independent), while `ground` is the floor strip set that is anchored on the
actual eye (the comment in film_build_set says so: the strips start 0.6 m
ahead of THIS shot's camera because wu_tex rejects triangles crossing the
eye plane). So the cacheable part is the expensive part, and the
camera-dependent part is the cheap one -- but the 140/221 ms spikes could
break that, which is exactly what the next measurement must show.

Design constraint carried over: the cache key must include every primary
input to the build (set id, night, glow_gain, the extra mesh and its
position if it changes the set geometry, and the shot's local time where
the street animates). A key that omits an input silently serves a stale
frame, which would pass every luma gate and fail the picture. If the
street lane has an animation (traffic, lamps), the key must include its
time, and the win shrinks to the genuinely static subset.

## 2026-12-08 (second): the 36 builds are per-shot planning, and they are the cost

Attribution instrumented in `film_build_set` (`SETCALL f=%d n=%d extra=%p local=%.2f set=%d`,
stderr, WU_PROF only). film2 --from=5 --to=9 (5 frames, 3852 ms total, 770 ms/frame):

    frame 5: 36 builds  -- locals 0.00 / 0.63 / 1.30, each exactly 12 times, extra=(nil)
    frame 6: 1
    frame 7: 1
    frame 8: 1
    frame 9: 1

So it is not a per-frame rebuild and not a per-cast rebuild: the first frame
of a shot runs 36 full set builds (12 candidates x 3 sample times), and every
later frame builds the set once. At ~20-55 ms per build that is ~700 ms of
planning on the first frame of every shot, which is the wall-clock cost that
showed up as 770 ms/frame for that range.

extra=(nil) on all 36 means none of them carried a cast mesh -- they are the
solver's visibility/autoprobe builds (toon_solve.c:160 builds a probe set per
sample on a throwaway Frame), not the render passes. If the probe only needs
the set's geometry for raycasts/visibility, it should reuse the already-built
set mesh and vary the probe camera, instead of rebuilding the floor strips,
street lane and backdrop 36 times.

Caveat before optimising: the 36 builds are in the probe's own Frame, so
they may also be the only place some sets exist (if the render path builds
per draw). The measurement to take next is the wall time of the 36 vs the 1
and whether the probe frame's set can be built once and re-probed with a
different camera. That changes the design more than the earlier "cache the
static set" idea, and the dirty-flag research note still applies to the
render-path builds.

Also corrected in this file: the earlier 3x-per-frame inference was an
argument-counting artefact. The PROFBS lines pair ground/rest+street, and the
call count per frame had to be measured with the frame number, not inferred.

## Next step (planned, not yet built)

Split `film_build_set` into a world-space static part (street lane, backdrop,
props -- camera independent) and the camera-anchored ground strips (the part
`wu_tex` forces to be per-camera because it rejects triangles crossing the
eye plane). Cache the static part in a small struct keyed on
(shot, u, night, glow_gain, extra-mesh identity); the probe's 12 candidates
per sample then hit the cache 11/12 and only rebuild the ground, which is the
2-14 ms part instead of the 50 ms part.

Why here and not the render path: the render path already builds the set once
per frame with the real camera; it is the 36-build shot planning that is
expensive, and it is the only place with 12 cameras sharing one set geometry.

Risk control: `det_gate` + `regress` are exact-hash gates. If the split is
wrong the hashes change and that is a real regression, not something to
re-bless. The cache must be keyed on every primary input or it will serve a
stale set, which would pass luma gates and fail the picture -- so the key
includes the animate-inputs (street time if the lane animates) before any
optimisation lands.

## Open question before any optimisation

film_build_set builds its geometry inline per call (mk_box/mk_rbox for the
floor strips and backdrop, into the shot's node graph), then draws it into
the frame. Whether the 36-build cost is mesh construction or rasterisation
into the probe frame is NOT yet separated, and the answer changes the fix:

- If mesh construction dominates: cache the built geometry per
  (shot, u, night, glow, extra) and re-draw per candidate -- large win.
- If rasterisation dominates: each candidate genuinely needs its own render,
  and the win is a depth-only probe pass (toon_vis_measure needs the depth
  and normal buffers, not post/shade) or fewer candidates.

The next instrument is a finer timer inside film_build_set around the mesh
build vs the draw, not a refactor. Do not split the function on the current
evidence: the sub-timers we have (ground / rest+street) cannot tell those
two apart.
