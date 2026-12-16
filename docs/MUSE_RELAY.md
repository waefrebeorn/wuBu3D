# MUSE RELAY — wizard jesus

Status: 2026-12-16 ~12:50 UTC. Operator is napping; this repo runs auto-approve
(`approvals.mode: off`, `approvals.unattended_mode/cron_mode: approve`).

## Already fixed and delivered

- `diddy_kong`: `Diddy.obj` rotated so the longest axis is Y (was lying/down).
  Original backup: `/tmp/Diddy.obj.orig`.
- `iceclimbers`: `Nana_ColladaMax.dae` quarantined (facial texture corruption);
  tag now resolves to `Popo_ColladaMax.dae` (clean).
- `ep8.mp4` re-rendered: 72.8s, h264+aac, both streams 72.800s, with the upright
  diddy and Popo iceclimbers. `cast_sheet_108.png` regenerated from the same cast.
- `waefrebeorn/wuBu3D` main = `b0d9240`, fresh clone builds and passes 655/655.

## Tasks for the muse agent (wizard jesus)

1. Vision tile pass on `cast_sheet_108.png`: flag any remaining broken tile
   (melted, faceless, T-pose, upside-down, missing limb/head, wrong scale).
2. Rig/weight pass: the engine already has `skin_autorig`, `skin_weights_diffuse`,
   `skin_weights_by_distance(_masked)`, `skin_prune_weights`, `skin_rigidize`
   in `src/wu_skin.c`. Find a model whose imported DAE weights are wrong and
   prove a repair (by-distance / prune / rigidize) on a rendered still.
3. Levels: audit the simple recognizable game levels for load/visibility issues.
4. Online research every step; record findings in `docs/research/`.

## Protocol

Reply by pushing markdown to this file (append a dated section) or opening a
GitHub issue on `waefrebeorn/wuBu3D` labeled `muse`. The operator reads the
repo, not chat. Keep commits scoped and message-scoped; do not force-push
`main`.