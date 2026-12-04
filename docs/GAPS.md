# What wuBu3D misses, measured against the five references

Not a wish list. Every row is checked against the tree and the evidence column says where the answer came from. The
reference format is defined in `docs/REF_SHORTS.md`: five films, 107–162 s, 9:16, 30–60 fps, 35–60 shots each.

**The headline: the engine is not short of modules, it is short of a cast.** `wu_skin`, `wu_anim`, `wu_ik`, `wu_cloth` and
`wu_scatter` all exist, and all (except the rig, below) have zero production callers — `docs/dead_modules.baseline` lists them with
reasons, and the reasons are "no characters", "no scatter pass", "no skeleton to pose". The references are character-driven
to a film; ours is furniture in a room.

> This file replaces a 25-facet matrix written for the Python pipeline (`sets.py`, `timing.py`, `craft.thirds()`). That
> pipeline is gone from the product; its two genuine renderer findings are kept at the bottom because they are still true.

## A. Dormant modules the format actually needs

| reference feature | engine capability | evidence | verdict |
|---|---|---|---|
| A cast of characters, posed and animated | `wu_skin` (14 API: LBS/DQS, auto-rig), `wu_anim` (6: clips, playback, events), `wu_ik` (3: two-bone + FABRIK) | all three now have production callers: `tools/film_cast.c` rigs and skins the body, `tools/film_gait.c` keys the walk as a `wu_anim` `Clip` and places each ankle with `ik2` — the planted foot moves **0.0 mm** over a stance against **347.4 mm** for the knee-locked control, and `wu_tests_rig_33` holds the rig to "every joint inside the body" after ten of fifteen were found at the world origin | **closed for one character** — there is no cast of *several*, and the walk is the only clip |
| Crowds of identical citizens | `wu_scatter` (Bridson + per-instance jitter) | baseline: **"no scatter pass"**; the tower film puts 100s of instances in frame | **dormant** |
| Secondary motion (hair, cloth, hanging signs) | `wu_cloth` (5 API) | `grep cloth_ tools/*.c` → **no callers** | **dormant** |
| Depth of field / rack focus | `wu_dof` (3 API) | **wired (item 21)**: `FilmShot.dof` (`src/wu_film.h`) carries the plane, `film_light_dof()` is the one conversion, `film_finish` runs the pass FIRST (before FXAA, before the caption), and `--dof=<m>[:<band>]` is the one-number route. `make dof_gate` fails on a build with the pass compiled out: a 400 m band is a byte no-op on frame 30 (**0 of 110,592 px**), focus 2 m and 12 m differ (**88,229 px / 6,742 px**), and the control renders one hash for every setting | **done** |
| Order-independent transparency | `wu_vis` (9 API) | baseline reason: only additive dust, which needs no sorting | dormant, not needed yet |

## B. Capability that does not exist at all

| reference feature | what we have | evidence | verdict |
|---|---|---|---|
| ~~**Sky / backdrop body** — the Earth disc in most Moon shots, lit windows on the tower~~ | **built and wired** (items 16–17): `src/wu_sky.c` evaluates a gradient plus an antialiased sun disc where the depth buffer is still at the far plane; `FilmShot.sky` (`src/wu_film.h`) carries one per shot, `sky_from_film()` converts it, and `film_draw_subframe` applies it between the shade pass and the post chain | the disc's solid angle measured against `(1 − cos ρ)` to **2e-6**; the gradient byte-exact at both poles; the film's closing exterior fills **34,884 of 110,592** px with a **154 px** disc; `lua_gate` compares the C and Lua records at **51,094,467 B**; `make film_sky_gate` fails on a build with the call compiled out | **done** |
| **HUD layer** — countdown "12:00"→"11:59", FINISH bar | captions only; `text_face_*` is a text path, not a layout system | `wu_sheet`/`wu_layout` exist but are dormant document tools | **missing** |
| **Narration** | `wu_audio` + `wu_space` synthesise cues and reverb; the soundtrack is generated from the record | `film_cues_to_wav`; `grep -i 'tts\|speech'` → 0 hits | **missing** — the refs are TTS-narrated over music |
| **Shot counts in the tens** | the record supports N shots (`film_new(cap)`, `film_add` in a loop) | `tools/film_desc.c` builds **4 shots / 6.4 s** (the references run 35–60) | **content gap**, not a capability gap |
| **A character to look at** | see section A | the sets are `WU_SET_STAGE/SIGN/BOXES`: floor, wall, sign, boxes | **missing** |

## C. Already there, and worth saying so

| feature | state | evidence |
|---|---|---|
| Word-timed captions crossing a cut | **done** | `film_caption` / `film_caption_at`, `wu_tests_caption_track_27` |
| Legible text on 3D surfaces | **wired** | `tools/film_sets.c:26` draws "THE"/"ROOM" via `text_face_to_buffer` |
| Emissive + bloom | **wired** | `wu_glow`, `glow_gain`; the sign reads lit in the 9:16 frame |
| Motion blur | **wired** | `--blur`, `shutter_samples(180°)` |
| Dust / particles | **wired** | `--dust=<cap>`, additive splat |
| Vertical canvas | **buildable, composition half-fixed** | `make film_vert` (540x960); portrait shot list in `film_desc.c` — shot 2 (the sign) reads, shots 1 and 3 are still mostly wall and floor |
| Sky / backdrop | **module + demo + film record** | `wu_sky.c`; sky fills **225,686 of 518,400** demo px with a **2183 px** disc; a shot's `FilmSky` fills **34,884 of 110,592** film px with a **154 px** disc; `make skyctl` is the flat-plate control (3 frame checks fail), `make skyab` prices it at **107 ns/px**, `make film_sky_gate` is the wiring gate (control build prints no count) |
| LOD | **wired** | QEM simplify, 6724 → 1678 tris in 4 ms (carried measurement) |

## D. Order to close them

1. ~~**A character**~~ **Done** (item 18, on the cast built before it). `wu_skin` rigs and skins one blocky body;
   `tools/film_gait.c` gives it a walk from a `wu_anim` clip and `wu_ik` keeps the stance foot planted — **0.0 mm**
   of drift over a stance, against **347.4 mm** for the knee-locked control. The walk is what found the autorig's
   joints sitting at the world origin (ten of fifteen), which is the same lesson one layer down: a rig is numbers,
   and numbers that were never checked are a guess with a name.
2. ~~**A second body and a second clip** — the two-hander is the format's unit.~~ **Placed, not yet clipped.** The
   record's `bx,bz,byaw,pose_b` had no reader: `bx,bz` only ever meant "where the lead walks to", so a document could
   not put two people in a room. A B mark that carries a pose is now the other person (`cast2`, built from its own
   CastLook, drawn by `cast_draw_at`, posed by the new `cast_pose_still`: arms crossed, hands in pockets, turned away,
   phone). No document had a `pose_b`, so every existing film is unchanged — the run prints no "second body rigged"
   line. Still missing: a *clip* for the second body (it holds one pose), and its shadow (the set builder takes one
   mesh). `docs/research/TWO_HANDER.md`.
3. ~~**Sky/backdrop** — a backdrop quad and an emissive disc positioned per shot.~~ **Done** (items 16–17). The body
   is a radiance function (`src/wu_sky.c`), not a quad; the per-shot record field is `FilmShot.sky`, converted by
   `sky_from_film()` and applied in `film_draw_subframe` before the post chain. Both descriptions carry it —
   `tools/film_desc.c` and `examples/film.lua` — and `lua_gate` at **51,094,467 B** is what proves they agree. The
   room shots had no background pixel to paint (the stage wall fills the frame), so the film now ends on an exterior,
   which is the shot the backdrop was for.
4. **Shot count** — 20–30 shots over 30–45 s on the record we already have, so the cut rhythm matches.
5. **HUD** — a second overlay path beside captions.
6. ~~**DOF**~~ **Done** (item 21, on the character item 18 built). The pass was correct and uncalled; the record's
   `dof` field is the caller, `film_finish` runs it before anti-aliasing and the caption, and the gate proves the plane
   is a parameter (2 m vs 12 m) and not a switch. **Crowds (`wu_scatter`) remain** — still the only dormant module the
   format is short of, and it needs geometry worth instancing before it is worth wiring.
7. **Narration** — last, and honestly not a C11 renderer feature; it is an asset-pipeline step.

## Carried findings from the Python era (still true)

**Screen-space AO does not fire on flat-shaded box rooms.** SSAO looks for a *depth jump* between neighbouring pixels; a
wall meeting a floor at 90° is depth-CONTINUOUS, so a neighbour-difference test measures nothing — mean brightness 1.000,
no darkening at all.

> **CORRECTED (item 15, `src/wu_ao.c`).** The measurement is right and the conclusion was about the wrong algorithm.
> It refutes an estimate that compares *neighbouring depths*; it says nothing about one that samples a **hemisphere
> oriented by the surface normal**, which is what the G-buffer makes available. There the crease is the strongest
> occluder in the frame: measured against the closed form `f(d) = (1 − d/r)/2` for a half-space at distance `d`, four
> floor bands and the wall band agree to **0.017** at 64 samples, a rasterised box darkens its contact band to
> **0.621**, and an open plane is **exactly 1.000000** (0 of 6780 px below it). The negative control that keeps this
> honest — hemisphere around the view direction, no normal — darkens the open plane on 6780 of 6780 px with mean
> **0.493**, which is the halo an unoriented estimate produces. `make aoctl` runs it, `make aoab` prices it
> (396 ns/px at 16 samples), `docs/WORKQUEUE.md` item 15 has the full gate.

**Ray-baked AO self-occluded.** Hemisphere rays cast from face centroids returned full occlusion everywhere (mean 1.00)
because the rays travelled *into* the geometry: hemisphere orientation from face winding is unreliable on box meshes whose
faces are generated per side. A correct bake has to resolve the surface normal against the owning volume first.

**A light model can be one dimension short.** Subdividing a wall changed nothing because shading was normal-only: every
cell of a flat wall shares one normal, so every cell got one tone. The missing piece was a *positional* light. Most of the
remaining gaps in this file have that shape — not a missing feature, a model one dimension short of the job.
