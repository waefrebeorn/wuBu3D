# Character pipeline: the honest split

WuBu3D is a CPU renderer and film pipeline first. It is not a DCC and it does not have an
character-asset pipeline yet. The rig/skin/IK *building blocks* are real and measured; the
*ingest → retarget → skin → animate → render* path for an imported game character is not
built. This file is the map, not a claim.

## What is real (checked in the tree)

- **`src/wu_skin.c`** — `skin_autorig` lays out a fixed 15-joint R15 biped (torso, head,
  arms, legs) from the mesh silhouette at fixed height fractions. It is a blocky-biped
  template, not a general skeleton fit: it expects roughly R15 proportions and a readable
  silhouette. LBS/DQS, diffuse/topk weights, swing-twist and FK/IK blend live here too.
- **`src/wu_ik.c`** — `ik2` (2-bone analytic), `ik_fabrik` (n-bone chain), `ik_reachable`.
  Bone lengths are preserved; the return value is the tip error so a caller can assert
  reachability instead of assuming it.
- **`src/wu_mesh_io.c`** — `mesh_load_obj` / `mesh_save_obj`: `v`/`vn`/`vt`, polygons,
  all four index forms, negative indices. Sample meshes in `assets/`.
- **`tools/film_cast.c`** — the film characters are procedural six-box bodies, autorig'd
  and skinned in code. They are not imported assets.

## What is missing for "import a game character and animate it"

- No FBX/glTF importer. OBJ carries no skeleton, weights or animation; most game archives
  hand over FBX/glTF with a rig and clips. OBJ is a mesh-only path today.
- No retargeting or foreign-skeleton import. All film casts share one named joint template
  by construction; there is no code that maps a game bone names to the engine's joints.
- No mocap/clip playback for imported characters.
- No end-to-end render path that takes an imported skinned mesh as an asset and cuts it
  into a film. The film builds its cast procedurally.

Licensing: game rips are study-only. Nothing from a commercial archive goes into this
repo; assets come from the user, locally, and stay out of git.

## Target pipeline, one stage per gate

1. **Contract** — JSON asset: joints (position, parent, rest/pose), mesh, weights (≤4
   influences), clips (times, joint rotations/translations). Versioned.
2. **Ingest** — adapter for the archive format; normalize units, scale, axis, handedness;
   sanitize absolute texture paths; roundtrip load→save→load identical; weights sum to 1.
3. **Retarget** — foreign bone names → engine joints (or a generic skeleton), with a
   measured joint-error on a known pair; FK/IK blend at the shoulder/hip.
4. **Skin** — bind pose, weights, validate sum/pinch/stretch; render rest and a 90° bend;
   no candy-wrapper, no tearing.
5. **Animate** — clip playback, per-frame retarget, IK for hands/feet to targets
   (hold a prop, plant a foot), deterministic frame-for-frame.
6. **Render/lookdev** — toon material, camera, shot edit, audio; judged by looking at
   frames, with a diff gate against a blessed baseline.
7. **Deliver** — encode spec + manifest of gates, same run.

## First code task (does not need the archive)

The asset contract plus an OBJ+JSON importer: load `assets/octa.obj`, autorig it, weight
it, pose it with IK, then roundtrip save/load. Gate: mesh identical after roundtrip,
weights sum to 1, autorig reproduces the same joints, IK tip error is measured. That
proves the ingest/skin/animate seam without depending on a game archive.

## Blocker for the archive adapter

One sample model from the archive and its format (FBX/glTF/OBJ+?), plus a decision on
look: game-accurate or cartoon interpretation. The adapter cannot be written blind —
the import contract depends on what the archive actually contains.