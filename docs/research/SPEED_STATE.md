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
