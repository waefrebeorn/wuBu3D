# Operator log — 2026-12-16 (keeps the relay clean for the muse agent)

## mtoon weight repair — good==0 -> bind fallback

`model_harvest/src/wu_model.c` (delivery workspace, not the wubu3d engine repo):
after the vertex loop, an instance with `inst_good == 0` resets its repaired vertices to
bind (`sp=base`, `sn=base normal`, `sw_n=0`, fix_dist -> fix_bind) instead of leaving
by-distance weights. Partial corruption (some good vertices) keeps the by-distance repair.

Rebuilt (`make -C model_harvest`) and re-scanned all 118 chosen tags with
`MTOON_SKIN_FIX_REPORT=1 ./bin/mtoon --info-tag`:

- by_distance>0 models dropped from 6 to 2:
  - kirby 13098 total / good 2566 / by_distance 10532 — PARTIAL (20% good, rest zero-weight
    vertices repaired by distance; not covered by good==0). Needs a decision: corrupt vs
    legitimately unskinned accessory vertices.
  - jigglypuff 12204 / good 12190 / by_distance 14 / invalid 14 — partial corruption, intended.
- ganondorf, protoman, raiden_mk, zidane now bind-fallback (0 by_distance).
- 112 other tags unchanged (good=total, 0 repairs).
- Build OK; one pre-existing snprintf warning in the DAE parser.

## make wizard_test

`wubu3d/Makefile` gains `wizard_test`: builds `build/cast_test` from the muse's
`tools/wizard/cast_test.c` + `wu_obj.c` and runs the 143-model contact sheet, failing on
any non-zero fail. `make wizard_test` PASSes (143 ok, 0 fail). The ingest is built by make,
not a remembered gcc line.

## Vision

The 108-tile tile pass is blocked by the 402 usage quota until 23:37 UTC (not a file
problem). diddy_kong's OBJ is Y-tallest (standing); iceclimbers resolves to
Popo_ColladaMax.dae at file/selection level. No broken-tag list was invented; re-run
after 23:37.

## Scan v3 2026-12-16 ~13:35 UTC — zero-valid -> bind, invalid -> by-distance

Per-vertex rule in `wu_model.c`: if every entry is valid but the weights sum to zero,
hold bind (legitimate unskinned vertex); if any entry is invalid (NaN/negative/OOB),
repair by distance. Rebuilt and re-scanned all 118 tags:

- by_distance>0: **only jigglypuff (14)** — its 14 invalid entries, intended partial repair.
- bind_fallback>0: kirby 10532, ganondorf 6590, protoman 5526, raiden_mk 10658, zidane 590
  (zero-weight vertices now bound, not invented by distance).
- 112 clean tags unchanged (good=total, 0 repairs).
- Build OK; pre-existing snprintf warning in the DAE parser.

## Research 2026-12-16 ~13:40 UTC — COLLADA/three.js on zero and invalid weights

Web research (Khronos COLLADA 1.5/1.4.1, three.js Skinning wiki, glTF #1213) confirmed the
rule now implemented:

- COLLADA: a vertex is weighted to one or more joints, sum = 1; "if a weight is 0, the
  influence can be omitted"; a joint index of **-1 refers to the bind shape**; weights
  should be normalized before use.
- three.js `normalizeSkinWeights`: sums by magnitude, refuses negative weights, a vertex
  with no weight goes to its first bone, zero weights put it at the origin (so the -1/bind
  fallback is the spec-aligned choice, not an origin collapse).
- glTF #1213: a zero-weight vertex is debated; the robust fixes are re-skin/rebuild or a
  bind fallback, not inventing influences.

Conclusion: zero-valid → bind (spec -1), invalid/negative/OOB → by-distance repair, and
normalize/validate sums. No by-distance invention for legitimate zeros.

## Level research 2026-12-16 ~13:45 UTC — collision proxy + spawn markers

Web research (Coney project formats, primase DESIGN, redbound level-format, xi-zone-editor,
Killing Floor .rom research) converged on the same skeleton the muse's `wu_level.h` uses:

- Static render mesh kept separate from a **collision proxy** (mesh/hull), so collision
  need not be the rendered geometry; markers/spawners/triggers are a separate table with
  transforms (`spawn NAME at= x,y,z heading=`, `D_start`, `volume`, `trigger`).
- Real engines export BSP/static meshes to OBJ and keep `*_COL`/collision objects distinct
  (redbound `*_COL`, Killing Floor BSP→OBJ, xi-zone collision proxies and spawn marker).
- Implication for the simple recognizable levels: OBJ ground/walls + a separate collision
  proxy + a handful of spawn markers is the right minimal schema; the muse's
  `wu_level.h` (level OBJ + spawn markers + ground height) matches it.

Next: operator to cross-check the delivery's simple levels against this schema (collision
proxy present, spawners resolvable) once the muse's level loader lands.

## Wizard gate + /tmp pressure 2026-12-16 ~13:50 UTC

- Added `make wizard_all` (wubu3d/Makefile): builds and runs `tools/wizard/test_all`
  (level/DAE/PNG/timeline/particles/gait/graphics). The monitor builds the engine but not
  tools/wizard, so this gates the muse's suite by name. **PASS 8 groups.**
- The first `wizard_all` failure (`wu_level_load(...)==0 && nspawns==1`) was NOT code:
  root `/` was 100% full (7.8G/7.8G) and `/tmp/wiz_lvl.obj` was written 0 bytes. Purged
  regenerable `/tmp/*.y4m` sheet/ep8 intermediates (kept the active re-render's files);
  `/tmp` now 4.3G free, and `make wizard_all` passes. Re-run after any /tmp pressure.