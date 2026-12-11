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
| Crowds of identical citizens | `wu_scatter` (Bridson + per-instance jitter) | **wired for set dressing**: `scatter_poisson` places the woods treeline band (seeded world positions, keep-out clearing, verified in frame); crowd *figures* still come from film_street_crowd ranks | **partially closed** — scatter pass exists; instanced crowd geometry does not |
| Secondary motion (hair, cloth, hanging signs) | `wu_cloth` (5 API) | `grep cloth_ tools/*.c` → **no callers** | **dormant** |
| Depth of field / rack focus | `wu_dof` (3 API) | **wired (item 21)**: `FilmShot.dof` (`src/wu_film.h`) carries the plane, `film_light_dof()` is the one conversion, `film_finish` runs the pass FIRST (before FXAA, before the caption), and `--dof=<m>[:<band>]` is the one-number route. `make dof_gate` fails on a build with the pass compiled out: a 400 m band is a byte no-op on frame 30 (**0 of 110,592 px**), focus 2 m and 12 m differ (**88,229 px / 6,742 px**), and the control renders one hash for every setting | **done** |
| Order-independent transparency | `wu_vis` (9 API) | baseline reason: only additive dust, which needs no sorting | dormant, not needed yet |

## B. Capability that does not exist at all

| reference feature | what we have | evidence | verdict |
|---|---|---|---|
| ~~**Sky / backdrop body** — the Earth disc in most Moon shots, lit windows on the tower~~ | **built and wired** (items 16–17): `src/wu_sky.c` evaluates a gradient plus an antialiased sun disc where the depth buffer is still at the far plane; `FilmShot.sky` (`src/wu_film.h`) carries one per shot, `sky_from_film()` converts it, and `film_draw_subframe` applies it between the shade pass and the post chain | the disc's solid angle measured against `(1 − cos ρ)` to **2e-6**; the gradient byte-exact at both poles; the film's closing exterior fills **34,884 of 110,592** px with a **154 px** disc; `lua_gate` compares the C and Lua records at **51,094,467 B**; `make film_sky_gate` fails on a build with the call compiled out | **done** |
| **HUD layer** — countdown "12:00"→"11:59", FINISH bar | captions only; `text_face_*` is a text path, not a layout system | `wu_sheet`/`wu_layout` exist but are dormant document tools | **missing** → **BUILT 2026-12-07**: `toon_hud_bar` (toon_hud.c) — top-centre plate with elapsed mm:ss over a FINISH progress bar, driven by shot fields `hud_on/hud_t0/hud_span` + film time and composited post-tonemap with the other HUD primitives (tag/panel/score/glitch). Vertical-stack layout (the text painter centres every line, so side-by-side timer+label cannot be placed). `hud_gate`: plate 5492 dark px, fill grows between t=2.5s and 5.0s, timer diff detected; still reads 00:04 at 1/3 fill |
| **Narration** | `wu_audio` + `wu_space` synthesise cues and reverb; the soundtrack is generated from the record | `film_cues_to_wav`; `grep -i 'tts\|speech'` → 0 hits | **missing** — the refs are TTS-narrated over music — **asset pipeline built 2026-12-07**: `tools/voice_check.py` (edge-tts per line, trimmed, laid out with written gaps) → `vo/<film>_voice.wav` + proportional `_words.txt` + `_seconds.txt`; `filmc_build.sh` passes them to filmc (measured envelope + word track) and the renderer consumes both (env-driven mouth/talker envelopes, word-timed captions). All ten filmc films voiced; the renderer side was never the gap — the pipeline step was |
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
   line. **Closed 2026-12-07**: B now gets A's gait machinery (`toon_actor_gait_phase/rate/drop`, phase-seeded
   0.53 vs A's 0.37 so two-shot feet do not lockstep; proven live via WU_FORCE_POSE_B=4, drop 0.030 m) and its
   own contact-shadow pool (guarded on pose_b > 0, the solver's two-shot test; verified in frame, no stray
   blob in one-shots). Probe mirrors both (subject_gate film2 PASS worst 0.040). `docs/research/TWO_HANDER.md`.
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
   is a parameter (2 m vs 12 m) and not a switch. **Crowds (`wu_scatter`)** — wired for the woods treeline band
   (seeded world placement, keep-out clearing); instanced crowd geometry beyond the six-box citizens remains open.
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

## E. Found by reading the code and looking at frames (2026-12-05)

Everything below was observed, not assumed. Verified-by-eye items name the file that proves them; media for the same frames
is on the Hugging Face dataset (`docs/MEDIA.md`).

### Closed

| gap | mechanical cause | fix | evidence |
|---|---|---|---|
| **Lens was a literal** | `filmc_emit.c` wrote `40.0f` into the fov slot of *every* shot of every film, so focal length was not authorable and framing could only change by walking the camera | `fov` parsed per shot into `ShotPlan.fov`, carried on `Shot.fov`, emitted in place of the literal | one frame at fov 75 vs 28: the wide shows the street, the sign and both men; the long shows bodies with the heads cropped out — `fov_compare.png` |
| **A man could not walk** | `mark` was written to both ends of the lerp, so `pa = ax + (bx-ax)·u` was constant in all 16 shots | `to [x,z]` (already parsed, never authored) gives the end keyframe; `toon_cast_place` lerps it | 4-frame strip of beat 2: the lead crosses to the waiting man — `arrival_beat.png` |
| **A man could not stay** | the 1.10 m separation clamp re-anchored B to A, so the stranger was dragged along | an authored `b` mark outranks the clamp (`toon_lens.h`) | 4-frame strip of beat 7: the lead leaves frame, the stranger is alone in frame 4 — `boarding_beat.png` |
| **No close-up was possible** | `size` never exceeded 0.40 in the document, i.e. no shot ever asked for one | authored 0.78 on the "inch" line | first legible face: brows, eyes, mouth, cap — `closeup_size_078.png` |
| **Torso twice as wide as authored** | `mk_torso` takes half-extents, called with a full width | `v3(0.925·hd, tst, 0.5·hd)` | nine historical arm offsets were tuned against that wrong plane; they now converge |
| **Hair one half-head low** | `build_hair` carried its own `hh = 0.15` against a skull built with `hh = 0.30` | `top = hcy + hh`, passed in from the skull's own call | cap on the crown, no bare skull (`HEAD_EXTENTS.md`) |
| **Face 13 cm low** | `build_face` derived its own head centre (1.63) instead of the real 1.76 | takes `hcy` | features line up with the skull |
| **`make twobit` did not exist** | the binary was linked by hand in an earlier session and never named in the Makefile, so engine changes to `film_finish.c`/`film_draw.c`/cast were invisible until someone remembered the link line | a `twobit` target, same link line as `film2` | `make twobit` relinks; `WU_NO_PLATE=1` vs default now produce different bytes |
| **The bus was unreachable** | `bus_mode` existed only under `#ifdef TOON_HAS_BUS`, `filmc` parsed no `bus` key, and the builder carried its own position (`-6.50,-4.60`), so switching it on changed nothing on camera | `props[]` parses in `filmc.c`; `bus_mode` + `bus_x`/`bus_z` are the first document-chosen fields, last in the record; `film_set_bus_place` feeds the builder; the `#ifdef` is gone | frame 600 of "The bus came" now contains a vehicle the document placed (`bus_at_the_kerb.png`); it still reads as a slab, which is the model, not the plumbing |
| **Caption had no background** | captions were bare white type with a 5 px outline — legible on pavement, a smudge on sky | a rounded dark pill behind the word (`cap_pill`, `toon_titles.c`), `WU_NO_PLATE=1` restores bare type | frame 200 with and without: the word reads on the same background in both, and the pill is the shape @Rebel_Roblox uses — `pill_compare.png` |
| **Voice silently dropped by the build** | the `%.h` rule ran `filmc doc out.h` with no `--words/--voice`, so every rebuild produced a flat 0.550 envelope | `tools/filmc_build.sh` + `vo/<film>_{words,voice,seconds}` sidecars | `envprobe: N=1555`, timeline walks 0.000 → 0.705 |

### Open

| gap | where | why it matters | test that closes it |
|---|---|---|---|
| **The bus is unreachable** | (stale — see Closed row) | — | **closed**: `bus_mode` in canonical `toon_shot.h`, `#ifdef` gone, kerb frame verified (Closed table) |
| **Two definitions of the same shot struct** | (stale) | — | **closed**: canonical `toon_shot.h` + conversion at build; film10 builds in make check |
| **`film10` does not build** | (stale) | — | **closed**: make check green includes film10 build + gates |
| **A head cannot turn within a shot** | (stale) | — | **closed**: `ayaw1` head-turn interpolation in loop + probe (hold 0.34, smoothstep 0.30) |
| **The camera only ever frames the lead** | no subject key in the record | a close-up of the *other* man is not authorable; every "close-up" is a two-shot | `subj: "a" | "b"` and a frame containing one face — **built 2026-12-07**: `head_b` shot field (canonical tail append; emitter rows omit it = 0), head solve takes B's mark/yaw when set; proof parody F1 (B's orange face fills frame, A1 control fails the band); vis_gate exempts A readings on declared head_b shots (synthetic control both ways) |
| **Crowd bodies are the leads** | background figures built from `film_cast_body.c` | in 6 of 9 board frames the leads cannot be told from the crowd | distinct low-detail crowd body — **verified built 2026-12-07**: `npc_at`/`npc_seated` in film_street_crowd.c draw six-box citizens with face plates via `film_street_box_quads`, never the cast mesh; height variation, walk swing and contact blobs included. The row was stale (written before the crowd build) |
| **One set per film** | `twobit.json` is `set: 5` on all 16 shots | the references visit 9–10 places in one film; the cut between places is their energy | three sets in one film, one cut between each — **built 2026-12-07**: `films/threesets.json` (9 beats cycling CITY/WOODS/CLASSROOM, `make threesets`), one frame per set eyeballed (both figures placed sanely in all three; woods beat retuned twice — camera-in-trunk caught by eye) |
| **`make check` is red** | (stale) | — | **closed 2026-12-07**: full serial `make check` rc=0 (46m50s) |
| **Only twobit has vo sidecars** | `vo/` holds twobit only | every other film still renders with a flat envelope and no word track | sidecars per film, `envprobe` non-flat — **closed 2026-12-07**: edge-tts voice + proportional word timings generated for all ten filmc films (why first, then nine/notforme/streetlight/theclosed/thegreen/thelamphill/themark/threesets batch); headers regenerated via filmgen carry real envelopes (TOON_ENV_N 1346–5201), script/det/subject gates pass |
| **Mouth is an envelope, not phonemes** | `film_draw.c` opens the jaw on the voice envelope | references move the mouth per phoneme; `rhubarb-lip-sync` + `TLET/VRET` viseme maps are the known route | a letter→viseme table driving shapes from the word track — **closed 2026-12-07**: `film_viseme_at` (toon_env.c, Preston Blair classes from word-track letters, vowel-weighted, blended into next letter) drives mouth_jaw/round/wide on the talking actor, envelope-gated in the draw; pixel-proven (forced jaw 1.0 vs 0.05 = 803px mouth-only diff, eyeballed open vs closed). `talker` now parses from documents (`films/threesets.json` authors 1 on woods beats, 2 on classroom beats; header slots verified, envtalk live in renders). Other films still author 0 (narrator) — a writing choice, no longer a missing mechanism |
| **Eyes and hair are small/thin against the reference** | `film_cast_body.c` skull features | the reference look is a big readable silhouette with large eyes and a solid hair volume, not smaller detail | a frame compared side by side with `twelve_reference_thumbnails.png` — **verified closed 2026-12-07**: A1 ECU measured (eyes 8.4% of frame, each ~1/3 head width; hair solid 37% block) and eyeballed: big-silhouette read achieved; eyes were enlarged in two measured passes after this row was written (0.19→0.26 hh, then 0.185 hh eyeline fix in build_face comments) |

## F. Measured this session (closed, with the evidence that closed them)

Each row is a fault whose cause was found by printing a number or by looking at a frame, not by reasoning about the code.

| Fault | What it actually was | How it was closed |
|---|---|---|
| Nothing an author wrote could change composition | the lens was the literal `40.0f` in `filmc_emit.c`, in every shot of every film | `fov` parsed per shot, carried on `Shot`, emitted in place of the literal; 75° and 28° at the same frame are different pictures |
| A close-up was impossible | `dist_for_size` solves from a 2.57 m body **and floors the distance at 2.0 m**; at 2 m a 40° lens covers 1.46 m, so a 0.30 m skull can never exceed 20% of frame | `frame: "head"`: distance solved from the skull, 0.42 m floor; first close-up in the project's history at 0.9 m |
| ...and then the close-up framed empty pavement | the solve aimed at the shot's **mark**, not at the placed actor | solved after `toon_cast_place`, from `pa` |
| ...and then a wide came back instead | the reframe guard fires because a head fills the frame and the body does not | guard skipped when `head_frame` |
| ...and then the override vanished | the size ladder re-aims at 0.30–0.65 of frame **after** the shot prologue | solve applied at the last camera writer |
| The mouth floated on the collar | anchored to a head centred at 1.53 (`1.36 + 0.30 − 0.132`); the cast builds one at 1.76, a number `build_face` prints every run | anchored to 1.76 − 0.44 head |
| Blinks were never visible | the lid sat at **−z**, behind the skull, where the head hid it at any size; the mouth's matrix printed z 2.370 and the lid's 2.054 | moved to +z; shutter 10% over the sclera (0.072 × 0.044 vs 0.065 × 0.039) |
| The crowd followed the camera | ranks were built from `cam->eye`/`fwd`/`right` — a billboard with extra steps | world-space basis, rows along X, ranks along −Z |
| A prop's place lived in the builder | `film_street_bus` carried `v3(-6.50, 1.42, -4.60)` and `bus_mode` was behind an unsatisfied `#ifdef` | `props[]` in the document, `film_set_bus_place`, `#ifdef` removed |
| The jaw never opens on a spoken line | `envA` is **a flat 0.550** for a whole shot — `TOON_ENV` is one value per line, not an amplitude curve | measured with `WU_ENV_DEBUG`; the emitter's envelope writer is the remaining work |

### The rule that came out of it

**Make it enormous before moving it.** Eight renders went into relocating an eyelid that had no geometry in the frame at all; the probe that ended it was one line multiplying its transform by six. An invisible feature is not misplaced — it is absent, and position, size and height cannot change a frame that contains nothing. Print the matrix, print the value, then look.

**A constant that should vary is invisible in a still.** The flat envelope and the billboard crowd have the same signature: they look correct in one frame and are wrong in time or in space. Only a per-frame print or a second angle exposes them.

## G. Every link sent, gaps refired (2026-12-07)

Census: the message store holds **345 user messages carrying x.com/status links, 199 distinct
status IDs** (harvest: `messages` where role=user, regex `x\.com/<handle>/status/<id>` over
`/opt/data/state.db`). Metadata fetched for **151/199** at sweep time: **119 videos** (98 vertical,
21 landscape; median duration 105 s) and 32 photo/text posts. The other **48 could not be fetched**
(deleted posts or rate limit at harvest; the serial retry recovered none — the @stellan628605 cluster
is most of them). Deep-measured this session, with contact sheets read by eye: @Rebel_Roblox
`2129195771086230009`, @Rebel_Roblox `2129408545238196687`, @qilua02 `2129423037871370666`,
@philosophymeme0 `2129552422926197010`, @BlazeAddons `2129652707992502642`. Everything else is
metadata-classified by lane below; lane gaps are fired once, with the deep-measured links as evidence.

### Open — new this sweep

| gap | evidence (link) | mechanical cause | test that closes it |
|---|---|---|---|
| **No fingers — hands are mitts** | @BlazeAddons `2129652707992502642` (AutoPose 2.5 finger/grasp teaser; public 2.x docs state fingers unsupported — this is the coming feature) | the drawing hand is one rounded box inside the arm mesh (`tools/toon_actor.c`, mitt at the sleeve end); there are no digit segments and no contact solve, so a hand cannot feel a prop — it can only intersect it or float | digit segments + SDF contact-curl solver; ECU probe frames over sphere/torus/cone/box with no penetration and a grasp gate. **BUILT 2026-12-07**: `tools/toon_grasp.c` (5 digits × 2 segments in arm space, sphere/box/cone/torus SDFs, grid+bisect contact-curl solver with the two regimes measured by clearance slope), `grasp_gate` in `make check`, rail set registers signal head + bench seat. Pose-driven curl **BUILT 2026-12-07 (same day)**: `grasp` in the shot record (canonical `toon_shot.h`, reaches every film), `grasp_solve_curl_pose` blends intent→contact with a clearance-checked fallback, `WU_GRASP_POSE` env override; gate cases assert free-air intent, wrap-stop at the measured contact boundary, loose hold, and rest intent |
| **No quadruped dog** | @philosophymeme0 `2129552422926197010` — Max carries the whole film (carry, one tail wag, death) | the cast is humanoid-only (`film_cast_body.c`); there is no dog build to pose | blocky dog stills strip: stand, wag-once, lie still; one full frame at dog close-up. **BUILT 2026-12-07**: `tools/film_dog.c` (pivoted head/legs/tail in cast-box language; poses stand/walk-trot/carry-dangle/lying-fold/wag-envelope/head-pitch-lick/breathe), `dog_gate` paw-FK invariants in `make check`, five pose stills read by eye. Shot-record staging **BUILT 2026-12-07 (same day)**: `dog_pose/dog_x/dog_z/dog_yaw/dog_wag/dog_pitch/dog_phase` in `toon_shot.h`; stage places the dog by mark, carry puts it at actor A's chest (spine level, 0.52 m forward) with its torso registered as a grasp collider before the actors draw, so the carrier's fingers feel the dog; new `P_CARRY` pose + drawn-arm pitch/yaw drive fields (the drawn sleeves ride envelope sway only — cast-joint gestures like P_POINT's pitch never moved them, a pre-existing split this build exposed and routed around for carry; migrating the other poses onto the drive fields is open). Proven in film frames: stand beside the lead on the pavement, and a cradle carry with forearms under the dog |
| **Screen-within-the-set** | @qilua02 `2129423037871370666` — giant CRT in the pond showing clay render → edit timeline → waveforms → upload progress → view counts | no screen-content plane type (a quad whose texture is a per-shot UI), and the HUD layer of section B is still missing | monitor prop frame with a legible timeline UI and a push-in on it. **BUILT 2026-12-07**: `tools/film_monitor.c` (CRT body/bezel/stand meshes + four painted screen states on the wu_tex perspective quad: CLAY viewport, EDIT preview+tracks+waveform+playhead, EXPORT 62% bar, UPLOAD full bar + 1,042 views), `monitor_gate` state-buffer assertions in `make check`, pond stills read by eye with legible screen text. Shot-record staging landed 2026-12-07 (`mon_on/mon_state/mon_x/mon_z/mon_yaw/mon_tilt/mon_scale` fields + `WU_MON_TEST` staging beside the lead; scale param on monitor_draw for the pond-giant prop); HUD proper (section B) still missing |
| **Keyboard platform prop** | @qilua02 `2129423037871370666` — the goose performs on a giant keyboard | no such prop kind; props are bus/car/sign/box kinds | keyboard still with the cast standing on the spacebar. **BUILT 2026-12-07**: `tools/film_keyboard.c` (5x Cherry scale, ANSI main block rows at true unit widths, spacebar as its own mesh with press dip, KB_TOP_Y staging plane), `keyboard_gate` extents measured from the built meshes (it caught two short row arrays over-reading into their neighbours). Dog-on-spacebar still proves the platform. Shot-record staging **BUILT 2026-12-07 (same day)**: `kb_on/kb_x/kb_y/kb_z/kb_yaw/kb_tilt/kb_press` in the shot record; the lead's ground rises by KB_TOP_Y when the board is on (he stands on the keys), `WU_KB_TEST=1` stages it under him — profile still shows shoes planted on the keycap tops |
| **Underwater volume** | @qilua02 `2129423037871370666` — murky teal underwater shots, bubbles, inverted goose | no underwater fog/volume treatment in any set | one underwater still: inverted cast readable through murk. **BUILT 2026-12-07**: `film_underwater()` (film_light.c) turns the frame fog into a water column (density ~6 m visibility, height falloff off, teal murk) plus per-channel absorption in the shade pass (red dies first, researched optic; zero = bit-identical path), `uw` shot field + `WU_UW_TEST`, bubble stream off the lead's head in toon_props, `underwater_gate` (far rock loses red 77→27 and shifts teal, bubbles add pale px over dry). Stills: inverted cast readable through murk in the pond probe; whole street submerged with bubble column in a staged why frame |
| **Classroom text set** | @Rebel_Roblox `2129408545238196687` second half — chalkboard spelling list, class-rules poster, wall clock, desk rows | legible text on surfaces exists (section C) but there is no classroom set and no poster-wall dressing at shot distance | still with the rules poster readable at its authored distance. **BUILT 2026-12-07**: `WU_SET_CLASSROOM` (`film_classroom.c`) — 10 m room down −Z on published proportions, baked shell + 12 desk/chair units + windows, and three painted tiles on the board wall: chalkboard (SPELLING + word list, thick-painted), CLASS RULES poster (fully readable in close-up), clock at 9:05. `classroom_gate` ink counts in projected rects (chalk 223, ink 57, clock face 69%). Two measured traps on the way: `mk_rbox` sizes are HALF-extents (2× boxes put the board frame in front of its texture), and the tex rasteriser rejects eye-plane-crossing triangles (ceiling quad clamped ahead of the eye; up-normal so the down-facing plane doesn't read as a black void) |
| **Mouthpiece puff FX** | @qilua02 `2129423037871370666` — white smoke puffs curling from the goose's beak | additive dust exists (section C) but no particle emit hooked to an actor attachment point | frame with puffs at the beak/mouthpiece. **BUILT 2026-12-07**: `puff` shot field (+ `WU_PUFF_TEST`), deterministic sphere stream off the lead's mouth in toon_props (grow + drift + smoothstep shrink-out, density gated by the speech envelope with a 0.55 floor), `puff_gate` warm-pixel count in front of the mouth (0 dry → 6025). Profile still: small puff at the mouth, larger round puff further along the facing direction |
| **Scale-gag insert props** | @Rebel_Roblox `2129195771086230009` — height chart, pocket-sign payoff (0 → 1), calendar | sign text is code-drawn, but chart/calendar insert props do not exist as kinds | insert stills: chart beside the shrunken cast, sign payoff pair. **BUILT 2026-12-07**: `film_gag.c` chart (inch ticks, foot numbers to 72, red marker tab at the measured height), pocket sign (red-bordered card, count repainted on change; probe pair reads ": 0" / ": 1"), calendar big-day page (DECEMBER / 17 / THURSDAY). Shot fields `chart_on/gag_on/gag_n/cal_on` + `WU_CHART_TEST/WU_GAG_TEST/WU_CAL_TEST` staging beside the lead; `gag_gate` (tick ink 1060, calendar red 356, sign diff 49 px). Staged why frame: all three front-facing beside the lead, chart numbers + DECEMBER 17 legible |
| **Rig overlay QC view** | @BlazeAddons `2129652707992502642` leaves bones/controls drawn through the whole demo | no debug draw of joint positions exists for staging QC; the outline hull is silhouette only | env flag drawing joint lines on the cast in one frame. **BUILT 2026-12-07**: `WU_RIG_OVERLAY=1` in toon_props (cyan bone segments + magenta joint dots, surface-snapped along the view ray so they read x-ray style; points are weight-averaged vertex centroids per joint via new `cast_joint_centroid`, plus drawn-sleeve shoulder/elbow/hand pivots from the actual arm transform — cast arm FK points sit at the torso centreline and are useless alone). `WU_RIGDBG=1` prints joint world positions |

### Open — strengthened by this sweep (already tracked above, new evidence)

- **Crowds at impossible scale** (section A `wu_scatter` dormant + section E "crowd bodies are the leads"):
  @Rebel_Roblox `2129408545238196687` is a line of **4,000,112** — terrain-following over plains,
  canyon rope, snow and ocean, living in house-wagons with laundry, terminating at a grand gate;
  numbered chest tags are the identity system. The crowd body and the scatter pass are now measured
  against a harder target than "100s of instances". **Update 2026-12-07**: massing now carries
  per-figure height variation (0.93–1.07, hash-seeded) and a working queue mode (single file
  receding in depth — the old side-axis spread put every figure but the front rank off-frame,
  measured). `crowd_gate`: ranks 88/96 in frame at N=96, queue 57/120 at N=120, coverage
  68,589 px (ranks) / 4,594 px (queue) vs no-crowd control, repeat render byte-identical.
  Still open: terrain-following endless line and chest-tag identity (content-scale work, not
  a placement gap now).
- **HUD layer** (section B, still missing): the qilua monitor UI and the halftone like/view counter
  cards are two more instances of non-caption screen furniture the format expects.

### Carried by both caption lanes (not gaps)

- Single-word cards (@Rebel_Roblox `2129408545238196687`, bold white/black-outline, bottom-centre)
  and lowercase phrase cards (@philosophymeme0, @Rebel_Roblox `2129195771086230009`) are both already
  carried: `film_caption` word timing (`wu_tests_caption_track_27`) and the bare-type caption rule.
  The InShot watermark and dotted template rows in `2129552422926197010` are free-export defects of
  the reference, deliberately not copied.

## H. Methodology transfer: "What affects the quality of AI films?" (@Jimosax `2129794309516075152`, ~250 attempts, 2026-12-07)

Measured from the article text (not a video): six factors — effort (max; happy films 6–12
render-look-improve passes, 3–19 h), GPU (more passes; CPU-only tends to plain methods — the
direct analogue of this box's ~1 effective core), prompt (1–2 lines, broad; specifics hurt),
freedom, subject, and the maker's own review. Deltas fired as gaps:

| Finding (measured in the article) | This lane today | Gap |
|---|---|---|
| Workprint first: 960×540 with synced sound, pause for review, then 1920×1080 master | Films render full-res every iteration; gates/probes use slices | workprint-default iteration mode in the film builders (half-res + sound, master on approval). **BUILT 2026-12-07**: `WU_WORKPRINT=1` in the toon host (half raster dims, supersampling off, wav untouched — resolution-independent by the audio gate's verified property); `workprint_gate` asserts the halved y4m header dims and a byte-identical wav (measured 88→37 ms/frame at 270×480 on this box). Builders keep master defaults; the env is the iteration switch |
| Temporal defects (flashing/jitter/drift) survive per-frame review; fixed by camera-cancelled frame diff (flashing area 5% → 1.4%) | det_gate proves same-frame determinism; no cross-frame flicker measure | flicker gate: temporal residual on static-camera segments, camera-motion-cancelled. **BUILT 2026-12-07**: `wu_flicker` (integer-translation alignment by SAD search, then flashing-area % at \|Δluma\|>28) + `flicker_gate` on why frames 60–92 (inside one shot; the cut at 93 measured 35% across the boundary): clean mean 0.641%, worst pair 2.396%, limit 3.0%; selftest with alternating-frame brightness injected reads 94% (detected) |
| Liked films average ~5× the first-second frame difference of the rest; movement from frame one; one constant feature carries scene changes (no fades to black); no dead time | why/twobit open on static talking shots | first-second motion as a DESCRIPTIVE measure on new films (never a verdict per the numbers edict). **BUILT 2026-12-07**: `wu_flicker --opening` (raw changed-area, seconds 1 vs 2, always exit 0) + `docs/research/OPENING_MOTION.md`: why opens at 0.514% (locked camera, idle head, traffic only — eye-verified) vs twobit 7.921% (walk-in entrance + camera pan — eye-verified). The measure separates them ~15x and the strips agree |
| Freedom beats instruction in blind tests: 36k-word skill lost to a 1–2-line prompt; added checks lost 5/6; starter code copied into 10/10 films it was supplied in | This lane bets the opposite (skills + gates) — with deterministic-engine evidence (gates caught vis_crop, ladder, classify defects) | open experiment, not adoption: one prompt-only short vs one skill-built short, blind-compared; record honestly either way |
| Sound target ≈ −14 LUFS integrated, small peak/quiet spread; X copy spec H264 CRF 17 ≤18 Mbps, AAC 256k | encode.sh loudnorm I=−13 ✓; but three encode scripts disagree (CRF 20/21, AAC 96/160/192k) | single encode spec for dailies; keep −13/−14 loudnorm. **BUILT 2026-12-07**: `tools/encode_spec.sh` is the one delivery spec (CRF17, maxrate 18M/bufsize 36M, AAC 256k, integrated −14.7 LUFS — this lane's measured shipped target inside the article's ±1 LUFS gate, enforced by the measured two-pass master chain); encode.sh/ship_film.sh/render_film.sh source it (render_film's single-pass dynamic loudnorm replaced by the master chain), master_audio.sh output at 256k. `encode_spec_gate` in `make check` fails on any deviating literal (it failed on the pre-unification tree with all 12 divergences listed, then passed) and on a spec nobody sources. Documented exceptions: ship_examples (repo-size clips) and mono voice previews |
| Verify the GPU is really the GPU (6.4 s/frame CPU fallback vs 18 ms) | CPU renderer by design; WU_PROF phase timing exists | carried: measure the device you actually used, every run |

## I. Blocking grammar — direct-file whole-series recap (2026-12-07, user-supplied)

Measured in full (`docs/research/BLOCKING.md`): 74 s, 848×624, **915 cuts at scene>0.15**
(2,128 of 2,220 frames differ strongly from their predecessor — every frame a different
moment). Correction to the first read the same day: sampled at 1 fps it looks like one
opening; at full density it is the **entire series compressed** — concatenated saga
openings in saga order (East Blue→Alabasta→Skypiea→Enies Lobby→Marineford→Punk
Hazard→Dressrosa→Whole Cake→Wano/Gear 5), ~9.6 s per era block joined by ONE PIECE logo
bumpers and white/black flash joins, ending hard on a roaring ECU with no end card. The
grammar: scale alternates ECU↔EWS every cut; height flips low/high for power vs geography;
axis flips behind/front/profile every cut; fragment crops (eye-only, boots-only, torso-only)
are the default in ≥50% of frames, characters revealed piecewise across cuts; foreground
occlusion builds the depth layer; camera mostly static within a shot — energy is the cut
plus subject movement through the lens axis; Dutch/rolled shots are rare energy markers;
name/location cards ride on the shot ("Dalton — King of the Cherry Blossom Kingdom",
"Brulee's Mirror World", Gyaro/Macro/Tansui labels).

| Device | This lane before | Fired |
|---|---|---|
| Dutch roll | no roll in the shot record or camera basis | **BUILT**: `roll` shot field, `cam_roll_apply` applied last in the camera solve AND in the vis probes (carried on the reframe request — probe/frame agreement doctrine). Still reads ~25° system-wide; `blocking_gate` roll diff 80,164 px |
| Flash transitions | glitch exists (fx), no white/black punctuation frame at cuts | **BUILT**: `flash` shot field (+white/−black, seconds at shot head, post-fade fill). Gate: flash frame mean 255.0 |
| Foreground occluder staging | no FG placement from the shipped camera | **BUILT**: `fg_on` slab placed from the camera basis at the frame edge (two-sided draw — the cam basis is left-handed vs the slab matrix, measured: one-sided drew 0 px). Gate: 30,204 px, right 26% full height, straight edge |
| Fragment/insert shot class | vis/subject doctrine holds the whole subject ≥80% in frame; no exempt fragment class | **BUILT as a device, 2026-12-07 (parody batch 1)**: fragments are authored through inserts (`want<0`: aim solver, autofix and feet-descent all skip) and the native `head_frame` solve — A1 face ECU, A4 torso-no-head and A5 eye-band all **PASS** by eye against corpus refs, gate `parody_gate` in `make check`. The vis/subject gates still hold whole-subject doctrine for narrative shots; fragment shots declare themselves inserts. **vis_gate insert exemption verified in-tree 2026-12-07**: declared inserts (negative want in the shot table) are counted and reported, not judged against the floor, and must be declared or an accidentally-lost actor still fails — the §I "teach vis_gate a fragment class" item is closed by that mechanism |
| Location/name title cards | caption + nametag + HUD panel primitives exist; no shot-record location text | **BUILT 2026-12-07 (parody batch 3)**: `loc`/`loc_t0`/`loc_dur` fields ride the shot; `toon_hud_loccard` draws the two-line plate bottom-centre inside title-safe (bottom edge 92%), fast-in/slower-out, 3 s default hold (read-twice rule). C1 location-on-wide PARTIAL-PASS (dark plate vs ref's light ornate box), C2 name-on-ECU PASS as device (boxed vs ref's bare text). `parody_gate` plate/text bands with a no-card control (.031 vs .75–.80) |
| Era-block logo bumpers | no structural title card between blocks | **BUILT 2026-12-07 (parody batch 4)**: `bump`/`bump_t0`/`bump_dur` fields; `toon_hud_bumper` static circular vignette (R from width so it crops like the wide refs) + small title top-left in the black corner (measured placement, frames 630/668/698/700). D1 PASS vs frame 668; gate corners-dark 1.000 / title .053 / control .002. Plain type vs the gold logo lettering remains a style delta |
| Cut-rate grammar | our films run 1.5–3 s dialogue coverage with reverse-angle continuations | by design for narrative dialogue; the montage devices above are the portable part |
| Parody-frame corpus (learning framing from the recap) | the recap is 2218 series frames — a corpus of good framing | **BATCH 1 BUILT 2026-12-07** (`docs/research/PARODY_FRAMES.md`): 8 archetypes reconstructed through the film path and judged side-by-side — A1/A3/A4/A5/A6/A8 PASS, A2/A7 PARTIAL (no elevated staging surface; portrait width). `parody_gate` bands in `make check`. Backlog in the doc: rolled action, poster-in-hand, logo bumpers, location cards, corridor charge, crowd wide, underwater ECU |

## J. Loop-erasure short — @philosophymeme0 `2129813598197195120` (2026-12-07, user-supplied)

127.9 s vertical Roblox capture (1078×1920, 30 fps, InShot watermark in every frame —
the recurring editor-defect evidence). A rememberer narrates a world that is erased and
rebuilt every 2 minutes; a girl in a yellow scarf meets him every loop; the sky grows a
white crack, and a giant face reads them like text from behind the glass of the sky.

Measured grammar: locked-off shots with slow push-ins; word-by-word captions synced to
narration with ONE colour-highlighted keyword per phrase (red/blue/yellow/green/purple),
and blank caption holds on reaction frames; hard cuts between locations punctuated by
full-white erasure frames; expression morphs on held close-ups (o-mouth/grimace/smile
per line) instead of coverage cuts; torn-paper/frost irregular borders mark memory and
flashback frames against the clean present-day frame; the ending breaks the fourth wall
(a hand swiping a photo of the protagonist, caption "SWIPE. / you.").

| Device | This lane before | Fired |
|---|---|---|
| Erasure ramp (desaturate-to-white over ~2 s, blank hold, repopulate) | `flash` field writes instant white/black frames at shot heads | **open**: an `erase` ramp field — fade the whole frame to white over 1–2 s (post pass), hold blank, then the new set. The §I flash is the punctuation-frame version; this is the world-reset transition |
| Torn-paper memory border | circular bumper vignette (smooth edge) is the only frame-edge device | **open**: irregular noisy-edge pale vignette for flashback/memory shots (`mem` post pass, radius noise by angle) |
| Colour-keyword timed captions | caption systems accumulate/phrase-switch; no per-word colour highlight | **open** (strengthens the §G caption work): word-timed reveal with one coloured keyword per phrase, blank on reaction holds |
| Giant face/thumb behind the sky | fg occluder slab; scale-gag inserts | **open, low**: sky-dome giant head + thumb press read as a scale gag against the town — staging exists (fg slab, inserts), the dome-scale head does not |
| Held-CU expression morphs | looks/expressions exist per shot | by design already possible; the evidence is cut-count economy (one framing, morph per line) |

## K. Serialised town story — @slickmanthing `2129621886375981148` (2026-12-07, user-supplied)

"|post 23| in this town" — 112.3 s vertical (576×1024, **no watermark**, unlike the
InShot-edited shorts). Post 23 of a serialised bird story: choice doors (LION / EAGLE /
LITTLE BIRD, signed with icons), a little orange bird tracked across town by perch-hopping
cuts, a dusty empty house, a newspaper headline insert ("FAMILY OF FOUR KILLED IN HIGHWAY
CRASH"), tap-tap window inserts intercut with memories, a posed family photo, and an ending
where the characters recede to specks over a held clock-tower plaza — no end card, hard stop.

| Device | This lane before | Fired |
|---|---|---|
| One-word-per-second karaoke captions | phrase/accumulating caption systems | **open** (with §J): single-word timed reveal, deliberately fragmented, sometimes lyric-mismatched to image; series branding in the post text ("|post 23|") |
| Labelled choice doors | sign tiles + walk marks exist; no door-choice staging | **open**: door + icon sign tile + figure walks to it (all components exist; the composition is the device) |
| Newspaper headline insert | poster/sign/calendar tiles (`film_gag`) | by design covered — masthead + headline + photo tile is the poster pattern |
| Birds / small animals as cast | dog (quadruped) built; humanoid cast otherwise | **open, low**: hop/flap small-animal figures tracked by perch cuts |
| Recede-to-speck ending | films end on dialogue coverage | grammar note: characters shrink to specks over a held wide, hard stop, no end card |

## L. Serialised town story, part form — @0xfrosteeze `2129833573272195151` (2026-12-07, user-supplied)

"In my city nobody dies from being sick" — 179.3 s vertical (720×1280, FROSTEEZE pill
watermark top-edge every frame). A city whose cathedral angel absorbs illness into hosts:
a child follows the official from a propaganda classroom ("NO ONE SUFFERS HERE", "2 + 3 = 5")
down an elevator to sublevel −17, where the angel hangs restrained behind glass and a
counter ticks 284,619 → 284,620 ACTIVE CONDITIONS. Ends mid-sentence on a black frame —
a serialised part, like §K.

| Device | This lane before | Fired |
|---|---|---|
| Word-per-second captions | §J colour-keyword, §K karaoke | **open** (strengthened): ONE word per second, fragments across shots, sentences straddle edits; the third data point for the brand's caption grammar |
| Animated in-world screens (counter ticks on lever press; transfer diagram dotted-line grows + colour inverts; connections count explodes 214 → 226,915) | monitor/screen tiles are static; poster/sign repaint precedent exists at actor scale | **open**: screen-tile repaint as a shot state (counter increment, diagram colour swap) — same mechanism as the pocket-sign repaint, applied to monitor tiles |
| Glass containment chamber (restrained tall figure, mechanical arms/tubes, cracked glass) | glass partitions exist; no chamber-with-figure staging | **open**: glass box set + static figure + restraint arms as props |
| Sublevel descent (elevator display −8 → −17, "SUBLEVEL ACCESS", pipe corridor) | corridor/door tiles exist | by design covered as set pieces; the numbered-floor display is a tile variant |
| Rain-streak grade (teal wash + streaks on angel shots) | post passes exist (fade, vignette); no rain | **open**: streak-overlay post pass |
| Mid-sentence cut to black | films end resolved | grammar note: serialised parts end on an unfinished word over black; series branding lives in the post text, not the frame |

## M. Picture-portal story — @justblox12 `2129813699682816206` (2026-12-07, user-supplied)

"In this town something crawl out of photographs at midnight" — 170.3 s vertical
(576×1024, **no watermark**). A child packs a keepsake box labelled GRANDMA; at midnight
the framed sunflower photograph ripples and Grandma (then a tall black faceless man from
another frame) steps out onto the desk and into the room. Ends mid-sentence, hands on the
box lid, cut to black padding — the serialised-part grammar of §K/§L again.

| Device | This lane before | Fired |
|---|---|---|
| Yellow one-word karaoke captions | §J white colour-keywords, §K/§L white per-word | **open** (strengthened): same per-second single-word grammar, YELLOW bold with black outline — caption colour is per-series branding |
| Photograph emergence (concentric ripple rings in the frame, then hand/leg, then the full figure stepping out onto the furniture) | picture/poster tiles exist; figures never emerge from them | **open**: staged emergence — frame tile + figure half-out at the frame plane + ripple rings (flat ring props); the half-emerged composition is the device |
| Frame-within-frame POV (camera looks through a dark frame at a distant figure, slow zoom) | fg occluder slab exists (solid); inserts exist | **open, low**: a frame-shaped foreground mask (slab with a hole) as a POV device |
| Clock-to-midnight beats (repeated clock close-ups approaching 12:00) | classroom clock tile exists | by design covered — tile variant + insert shots |

## N. Character-vs rap battle (AI render, outside the Roblox lane) — @sam_the_tuna `2129858241131659388` (2026-12-07, user-supplied)

50.4 s vertical (720×1280, no text in post, no watermark). NOT a Roblox capture:
photoreal AI-rendered game characters face off in a ruined arena in successive pairs
(Mario/Sonic, Kratos/Doom Slayer, Pikachu/Charizard, Lara/Master Chief, Pac-Man/Ryu),
introducing themselves in a call-and-response lyric. Filed because the user supplied it;
the likeness renders are out of lane, but the structural grammar mostly is not.

| Device | This lane before | Fired |
|---|---|---|
| Pairing structure: wide two-shot face-off → alternating ECU intros (expression morphs per line) → action pose → effects-only transition → next pairing | §I blocking (two-shot, inserts, held-CU morphs §J) | by design covered — the matchup rhythm is our existing coverage grammar at higher cut density |
| Effects-only full-frame transition (portal vortex / explosion / tornado fills the frame, no characters) | `flash` field writes white/black frames at shot heads | **open, low**: a full-frame effects tile (burst/swirl texture) as the transition insert, vs the plain white frame |
| Colour-coded aura per character (red/blue/green/yellow rim energy) | rig lights carry per-light colours | by design covered at staging level (rim light colour per character); emissive aura shells are not modelled |
| Fragmented intro captions completing across cuts ("I'M MARIO I'M" / "THE PLUMBER") | §J–§M caption family | **open** (strengthened): white uppercase bold variant; sentences deliberately split mid-phrase across the cut |
| Ending on the empty arena (pairing blasted into the portal, set holds alone) | §K recede-to-speck ending | grammar note: the set-as-final-image variant — characters exit, arena holds |

## P. Angel sister / demon brother reversal — @_robloxstories 2130030082206953506 (2026-12-07, user-supplied)

"My Sister Was Born an Angel, But I Was Born a Demon 😈🪽" — 116.4 s vertical (720×1280, 30 fps,
3493 frames). No watermark in frames; bottom-centre captions white with yellow keyword highlight
throughout. Story: same-night births, Celeste (blonde ponytail, white/blue, gold halo, pale wings,
lantern) adored; narrator (black hair/hoodie/chain, black wings) blamed for the age-eight bakery fire
("THE DEMON DID IT" as he pulls the baker out), exiled to a stone tower over the wall, taught by a
grey-bun older woman that wings show what is inside. Sun Mirror ceremony in a church is set up to
reveal true wings; curtains catch fire mid-ceremony; the "demon" walks through fire carrying out
children, then Celeste herself; final captions invert the premise ("EVERYONE LOOKED AT… THE LIGHT…
HE IS… ME"). Devices worth stealing: wing-colour coding as identity (white/blue vs black; children
in pink/green/blue), babies already winged in cradles, fire as the moral lighting pivot (moonlight
exile → daylight adoration → fire danger → blinding mirror light), inserts doing narrative work
(single black wing on ground, burning white wings close-up, lantern, chained wings at the moonlit
window), crowd-of-winged-townspeople staging (square + church congregation), rear-view walk down the
aisle to the glowing mirror as the finale shot. Intake: cache/scratch/intake/robloxstories_2130030082206953506/.

## Q. Mouth-forbidden town, Part 2 — @lucy_4343 2130052402023653770 (2026-12-07, user-supplied)

"In This Town, Opening Your Mouth Is Strictly Forbidden - Part 2" — 48.9 s vertical (608×1080, 30 fps,
1467 frames). Persistent red "PART 2" pill top-centre; bottom captions white/black-outline with the
key word in caps. Serialised horror: the Listener (red fiery humanoid → wall crack → spider form →
mouth-covered tentacle limb) hunts the sound of an open mouth; dad breaks the rule to help a fallen
boy, monster turns away from both ("somehow it never GOT HIM"); townsfolk see only the monster,
protest with torches and SILENCE KEEPS US SAFE signs; dad is tied to the plaza statue so he cannot
close his mouth, mouth re-covered by the purple-fedora antagonist; cliffhanger insert: a grey limb
covered in small red mouths ("Every mouth on its BODY"). Devices: form-shifting monster across shots
(same creature, four silhouettes), taped-mouth close-up as reaction grammar, statue-punishment wide
shot (ropes around torso, crowd ring, narrator boy's back-view watching), sign-legible crowd insert,
extreme limb close-up as part-break cliffhanger, day→dusk→torch-night lighting descent. Intake:
cache/scratch/intake/lucy_4343_2130052402023653770/.

## R. Mother-statue town, post 26 — @slickmanthing 2129970221800653080 (2026-12-07, user-supplied)

"|post 26| in this town....." — 140.4 s vertical (720×1280, 30 fps, 4211 frames). Same serial universe
as §Q (lucy_4343's mouth-forbidden town, slickman's lane): a giant closed-eyed, flat-mouth Mother
statue dominates the square; asking/speaking without permission turns people to stone (grey skin,
mouths wide open); chalkboard fragments read "MOTHER SAID YOU […] TIMES TODAY" (a daily speech
allowance); a house fire upstairs triggers pleading ("Please… may I… help…") which the statue
answers "No."; the pink-pajama child demonstrates petrification; P steps anyway, a crack appears,
"years" later the stone people still stand at the corner; final daylight smile loops to the opening
"a single step". Devices: petrification as the rule's visible price (stone = open mouth), statue
face extreme close-ups as the law's reaction shots, chalkboard/plaque inserts carrying cropped rule
text, day→night lighting descent, aerial square reveal with tiny crowd, loop ending on the opening
gesture. Intake: cache/scratch/intake/slickmanthing_2129970221800653080/.

## S. Every baby born with a remote — @justblox12 2129904501561937998 (2026-12-07, user-supplied)

"Every baby born with a remote" — 107.7 s vertical (720×1280, 30 fps, 3232 frames). Word-by-word
captions; hard jump-cuts with a new face decal per cut; editing overlays (pause ||, mute speaker-X,
fast-forward >>) pop in when buttons are "pressed". Premise: every person is born holding a TV-style
remote (grey body, blue bar button, red mute button, yellow speed button); pause freezes, mute
silences, fast-forward speeds to max (demonstrated on a man, an elder on a crosswalk, a plaza crowd
of 5000). Control is transferable — mothers hold newborns' remotes, an intruder grabs the
protagonist's. Climax: father tries to mute his crying newborn, remote is BROKEN, baby cries louder;
night final shot: the baby herself is HOLDING her own glowing remote — paused cliffhanger. Devices:
player-control iconography as diegetic UI, bassinet top-downs, crowd-of-5000 wide, extreme
button-press close-up insert, power-reversal ending on the held glowing prop. Intake:
cache/scratch/intake/justblox12_2129904501561937998/.

## T. Run out of words, you die — @_robloxstories 2130055499311656972 (2026-12-07, user-supplied)

"When You Run Out of Words, You Die💀" — 159.4 s vertical (720×1280, 30 fps, 4782 frames). Yellow-
keyword captions throughout. Premise stated over a bassinet card ("A SET NUMBER") and tombstones
("YOU DIE"); no numeric counter anywhere. Mom, out of words, communicates by sticky notes (wall of
yellow notes; one kept note: "Proud of you"); Grandma warns "don't waste them"; Leo wastes his
yelling at Mom after the school play and can only write "I can't"; Mom's words shown literally
dissolving as glowing particles from her hands/face; twelve years of silence; rainy-night truck:
Mom spends her voice to save him and dies, the note in her pocket "her last words ever"; epilogue at
her snow-covered grave (BRAVE) bookending the opening cemetery. Devices: birth-card→tombstone
bookending, note-wall as a character's voice, fading/glowing handwriting insert, words-as-particles
dissolve (the one literal spend), overhead grief shots (crosswalk, graveyard), repeated closed-mouth
close-ups captioned SOUND/SILENCE. Intake: cache/scratch/intake/robloxstories_2130055499311656972/.

## U. Never stop moving — @justblox12 `2126144561282224351` (2026-12-07, user-supplied backlog)

576×1024, 155.8 s, 4671 frames. The town NEVER STOPS: every house, the
school/clock tower, a train and even a pool deck ride on trailers in a dawn-to-dusk
convoy following a GIANT SNAIL down one endless road. People live normally inside the
moving buildings (classroom bus interior, platform porches). Enforcement: camera-pole
trucks check nobody stops; the consequence shown is turning to STONE (grey texture
figure mid-stride). Founder flashback in sepia (top-hat mayor, gold medallion, throne,
glowing ascension). Karaoke single-word yellow captions, no watermark. Camera: extreme
scale contrast is the signature — snail ECU filling the frame, tiny vehicles passing
under it, high aerials of the convoy thread. Buildable here: trailer-mounted buildings
are boxes+wheels over street assets (convoy set variant); giant-creature scale shots
are scale_gag territory; petrification = grey material swap on the cast. YARDSTICK for
a moving-world set piece.

## V. Giant haystack, one golden needle — @_robloxstories `2126671692382478346` (2026-12-07, backlog)

576×1024, 115.8 s, 3473 frames. Gold-rush economics played straight: COW'S HAY SHOP sells
straw at "1 STRAW = 1 COIN" (cow head behind counter), TOOL SHOP, researched chainsaws
and dynamite (white flash insert), a LOST & FOUND stall festooned with found junk
(bicycle wheel, rubber duck), pitchfork crowd marching at sunset behind the top-hat
mayor on a hay-bale podium, and the reveal — the golden needle is Grandma's HAIRPIN
(held aloft, glowing). Day→sunset→day lighting arc inside one video; in-world signage
carries prices and rules (our text-on-surfaces covers this); crowd-with-tools = grasp
props in six-box hands. YARDSTICK for shop signage + crowd-with-props staging.

## W. Why elevators have mirrors — @roxisstory `2126622797761847477` (2026-12-07, backlog)

540×960, 73.1 s, 2193 frames. HYBRID lane style: 2D meme-head characters (big white round
heads, stick legs, frame-by-frame expression changes) composited over a 3D Art-Deco hotel
lobby (gold cage elevator, chandeliers, checkered marble). Story mechanics shown visually:
operator surveilles passengers via the side mirror; guests groom instead of complaining
(woman fixes hair, men fix ties, long-beard boredom gag vs "time feels short"); paper
inserts ($120,000 quote ECU, FRIDAY complaints box). Camera includes a progressive push-in
crop sequence on the manager (torso-only by the end). Relevance: mirror shots are planar
reflection in miniature (character + reflection side-by-side, our wu_depth candidate);
the 2D-over-3D hybrid is a style variant our ink/toon grade could approximate.

Researched 2026-12-07 (Vulkan planar-reflection tutorial, Unreal planar reflection
docs, Cichocki SIGGRAPH 2017 PPR, three.js mirror-camera/oblique writeups): the
CPU-feasible route for our deferred raster is TEXTURE-PROJECTED planar reflection —
actors-only mirrored-camera pass into a reflection Frame (basis rebuilt per axis,
never a determinant-−1 matrix: Lengyel's trap), then ground pixels sample it by
projecting their world point (from depth) through the mirrored camera. No stencil
needed; cost is one extra actor-only pass. NOT built yet: needs world-pos
reconstruction from the G-buffer depth + a mirrored-camera render path in
toon_stage. wu_depth contains no reflection (depth maths only) — must be written,
not wired.

## X. Still2Rig PSD — @shinshin86 `2116865301015089492` (2026-12-07, backlog, tech)

1920×1080 screen recording, 59.9 s. A PSD illustration → auto-rigged VTuber avatar:
landmark correction reticles (eye/face pivots confirmed by hand), three auto-generation
passes (hidden parts: lids, mouth interior, hair backs), a long slider list (eye
open/close, mouth, head angles, hair sway), number-key expressions, and a manual
layer-fix loop when auto-separation breaks the hairline. Our cast is code-built mesh, so
the transferable lesson is the PARAMETER SURFACE: per-feature sliders (lid amount, mouth
open/round/wide — we now have jaw/round/wide ✓, blink — built: lid-squash shutter,
period 3.35 s ≈ 18/min with a closed plateau (toon_actor.c blink_at); one defect found
2026-12-07: blink_phase is never seeded, so A and B blink in sync — fix queued,
hair sway — cloth item) tuned against a live preview.

## Y. 3D turntable tool — @0x_rody `2122371536115892456` (2026-12-07, backlog, tech)

1080×1350, 16.4 s. Perceived and discounted: the sheet shows ONLY a finished chibi
figurine on a turntable inside a Blender-like custom editor (timeline + audio waveform
visible) — no modelling operation is performed in the recording. No capability taken.

## Z. tiny-voca — @n4ze3m `2121799813679419515` (2026-12-07, backlog, tech)

1280×720, 28.5 s. A 4.5M-parameter / 18 MB TTS that runs 70× realtime on CPU, trained
from scratch on SYNTHETIC speech only (never a human recording), open code+weights+
dataset at tiny-voca.n4ze3m.com; the demo is the model reading its own spec sheet in two
voices. Candidate offline narrator for the voice pipeline (vs network edge-tts used
today): evaluate intelligibility/speed locally and swap or A/B. Voice lane queue item.

## AA. Failing pays — @justblox12 `2126242861243064687` (2026-12-07, backlog)

576×1024, 480.0 s, 14400 frames (the long one). Inverted incentives as a system:
GRADE PAYOUTS chart (F $1,000 / D $500 / C $100 / B $0 / A $0) pinned on the wall,
a boy deliberately answering 7×8 wrong, a $1,000,000 competition with a giant prize
check on an easel, scoreboard rule LOWEST TOTAL WINS, rounds (Spelling, Egg Drop
with parachute payload), the SCOUT tracked robot whose POV run is presented as a
SCOUT CAM HUD (REC, GATE 1-4 ✓, ARM 40°, backup shutdown timer, battery), E-STOP /
DRIVE FAULT console comedy, rescue corridor, reconciliation hug, and a coda of A+
papers pinned on the fridge next to the circled F. POV-HUD shots (robot cam) and
scoreboard/check inserts are the transferable devices; both fit our HUD + gag-insert
families.

## AB. Outside at 3:33, you freeze — @0xfrosteeze `2125954031176560659` (2026-12-07, backlog)

720×1280, 179.5 s, 5385 frames. Freeze = PETRIFICATION: whole body mottled grey
stone, pose locked mid-scream, face still painted; the outside world desaturates
grey-blue while interiors stay warm. Built into a circular tiered snow-globe town
with a wall clock; dated flashbacks (1961 pajama man in pink slippers caught at the
THRESHOLD, 1974 Santa-hat victim); survival = get inside by 3:32; a stone fragment
kept on the table as evidence. Buildable here without new systems: petrify =
per-shot grey CastLook swap + pose lock; desaturation = grade saturation per shot;
threshold staging = doorway compositions. Queued as a staging device after cloth/blink.

## AC. It's like Mario Kart — @hisytstory `2126602497485574254` (2026-12-07, backlog)

1080×1920, 95.0 s, 2848 frames. Title bait: no karts at all — a first-drive crash
story (mailbox flattened, garden gnome down, wheel in a mud hole, water geyser) in a
semi-realistic CGI sub-style. Dominant shot is the interior locked-on driver close-up
(head_frame territory ✓); inserts carry the gag beats (foot on pedal, phone on seat,
wheel in mud). Dad arrives in a pickup; kneeling inspection; pleading two-shots.

## AD. The snail (stone shoes) — @creativestorytv `2126209415661617350` (2026-12-07, backlog)

1080×1920, 315.5 s, 18926 frames. Pixar-like CGI with WOODEN-LOG people (tree-ring
heads, wood-grain bodies — a distinct cast look). Ten years dead last in cracked
concrete stone shoes; barefoot returns; father ties the laces (ECU insert) before the
masked No.12 reveal-race; gold-shoed rival Rocket; speed light-trails; scoreboard
insert (No.12 1.58 s / 1262 km/h SONIC REGIONAL RECORD); father-in-stands reaction
close-up to close; autumn leaves mark the years. Devices: light-trail speed streaks
(additive particles), masked-identity entrance, scoreboard inserts.

## AE. The tank that heals its cracks — @jizelle_patriot `2125982318125092975` (2026-12-07, backlog)

1080×1920, 68.0 s. The recurring green-T watermark (speech-bubble T, top-right every
frame) — a lane watermark variant worth noting. 2D heads over 3D town; the OBJECT is
the protagonist (tank with spiral stair + walkway as set piece); a repairman paid
50-per-crack CHALK-CIRCLES the cracks he claims; Bacillus cutaway inserts (capsule
split by crack, water in, minerals seal) plus a volcano analogy insert; drill/water-
cannon sabotage repelled; soaked-and-handcuffed final tableau. Cutaway diagram inserts
extend our gag-insert family.

## AF. The sword that couldn't cut an apple — @emilycarteas `2126959456617672835` (2026-12-07, backlog)

1080×1920, 77.8 s. Clay-style night camp → dawn training field → dark showcase void.
The lesson is shown, not told: a knight's plate has GAPS (visor eye slit ECU, chainmail
rings macro full-frame), so you pierce the gap "like a needle" with a bare-handed grip —
flash-burst impact frame, then the apple cut. Captions highlight ONE keyword in colour
(red/yellow/cyan) per line — a caption-system extension candidate (our captions are
single-colour; keyword tint is a small text-face change). Prop discipline: the apple
vanishes for the whole lesson and returns for the payoff.

## AG. Girls are always right — @ishimwedivine_ `2127637186333888684` (2026-12-07, backlog)

576×1024, 105.1 s. Reality-rewrite rule: a girl's statement manifests (pink sky wash,
classroom gravity flip — desks to the ceiling, a hallway flooded floor-deep with rubber
ducks after an explosion cloud, a desk duck growing giant on "opened", a living sky
creature climbing over the night city). Recurring markers: glowing orb in raised hand,
pink light wash, smug close-up. Devices we already own map cleanly: gravity flip = 180°
roll shot, duck flood = scatter-clutter mass placement, statement→world-change = per-shot
grade/flash transitions. Permit-office beat (kneel, nod, paperwork ECU) is pure staging.

## AH. The ancient jar that warned an empire — @gracepeter89128 `2128396856321519827` (2026-12-07, backlog)

1080×1920, 64.9 s. 2D stick heads over a rich 3D palace; Zhang Heng's seismoscope
(dragon heads hold balls over frog mouths around a bronze jar) demonstrated, mocked,
dragged out of the city on a cart at sunset (silhouette wide), keeper locked out at
the barred gate overnight, city rubble by morning. Mechanism explained with top-down
cutaway inserts (pendulum ball + radial rods) and the finale is a literal earth
CROSS-SECTION: strata layers splitting along a glowing fissure under the town.
Cutaway-diagram inserts again (cf. §AE) — our gag-insert family covers the form; the
cross-section earth shot is the one genuinely new stage picture (painted strata quad
+ emissive crack line).

## AI. 18 animation Skills for Claude — @feljoy_ix `2121787138455040333` (2026-12-07, backlog, tech)

1080×1350, 15.4 s screen recording. A bento-grid showcase ("One motion design studio")
of 18 free programmatic-animation skill repos to install into Claude: Remotion Skills,
Anime.js, Motion, Three.js, Godot, Shifty, Tween.js, LUME, Two.js, Blender, Lottie Web,
Konva, Babylon.js, Proton, Manim, Motion Canvas (+2 illegible). URLs are in the post
text (intake meta.json), not legible in tiles. Landscape reference only — our pipeline
is C11-native; the useful check is whether any skill's TECHNIQUES (Manim/Motion Canvas
timing functions, Remotion composition) are unabsorbed. No adoption planned.

## AJ. "Minecraft videos with stickman for FREE" — @averyrunsai `2128502723850985934` (2026-12-07, backlog)

720×1280, 21.7 s. Title bait again: the frames show a Minecraft-style 3D battle
animation (Alex/Steve/Villager vs a purple dragon, terraced hill army) with NO tool,
editor, UI or pricing text anywhere. Perceived and discounted as a tool demo; the
animation itself is competent voxel work (lightning power-up frames, army scaling).

## AK. Once a year, play against it — @0xfrosteeze `2126227472765112770` (2026-12-07, backlog)

576×1024, 161.3 s. Rules carved on a monument tablet (ONE the kid picks the game /
TWO it always plays fair / THREE if it loses it leaves / IF YOU LOSE IT EATS YOU —
text insert we can match with text-on-stone). "It" is a black silhouette with a white
toothy grin that later renders grey-fleshy with elongated limbs (form change under
different light). Past-games montage: spelling-BACKWARDS chalkboard, night chess,
finish-line race. This year's game: a staring contest with a mirror, creature
contorting spider-like, Santa-hat cliffhanger. Devices: rules-tablet inserts,
silhouette→flesh reveal, game-montage cut rhythm, mirror staring-match staging.

## AL. Everyone's halo shows how good they are — @0xfrosteeze `2126589838484713896` (2026-12-07, backlog)

576×1024, 152.2 s. Halos are BATTERY-POWERED (oversized AA cells in gold holders;
flicker = low battery), silver→golden swaps are bureaucratic (Town Hall balcony,
library placement), a chef's thick BLACK matte halo is the mystery, Inspection Day
is a public stage event, and the mayor's bulb-studded halo FALLS off exposing the
batteries — rechargeable twist cliffhanger. Buildable device: halo prop (emissive
torus over cast head + bloom, battery-state flicker) as a staged prop like poster_on;
halo type (plain/bulb/black) is a look parameter. Queued after cloth/blink.

## AM. At 10pm everyone drops dead — @0xfrosteeze `2128065156449980440` (2026-12-07, backlog)

720×1280, 174.0 s, 5385 frames. Bell Hollow: at 22:00 every living thing drops prone
where it stands (dog legs-up included); survivors PLAY DEAD while the CHECKER patrols —
a giant marshmallow-cube head on a pole neck with a wide smile, stooping face-to-face
to check for a twitch. Mr. Fenn's mustache twitching is the tell/cliffhanger. Hall
clock as trigger object (9:50 CU), wet cobblestone night grade, keyword-highlighted
captions (yellow tail words). Devices: prone/lying cast pose (our pose system needs a
prone), pole-neck tall figure = cast scale variant, checker stoop = head-solve framing
on the inspector, twitch micro-motion as the alive tell.

## AN. When a powered dies, the power jumps to the nearest kid — @0xfrosteeze `2128753673652085096` (2026-12-07, backlog)

720×1280, 131.5 s. Transfer grammar, shown repeatedly: glowing chest → translucent
energy rises → lightning storm strikes the nearest kid; colour-coded powers (Black =
purple lightning, Captain Sun = gold aura/sun emblem, snowflake girl = sparkles).
Billboard insert "LOOK UP. HE'S THERE.", hero poster on the attic wall, hero floating
outside the kid's window ("hello you" → awakening explosion). Devices all exist:
flash frames, glow/bloom auras, poster inserts, window-visit staging. The corrupted
version (energy tendrils from Black to rows of seated heads) is a crowd-link shot.

## AO. 3:33 freeze, Part 2 — @0xfrosteeze `2127675646981583006` (2026-12-07, backlog)

720×1280, 144.2 s. Sequel mechanics beyond Part 1's petrification: SELECTIVE IMMUNITY
(kids + conductor Silas walk/talk/ride while the town stays statue), PRETEND freeze
(held toothy-smile pose vs real — tell them apart), the TRAIN is exempt and becomes a
time vehicle (BAY VALLEY 1913 sign vs a 2015 ticket), frozen rain as suspended white
streaks, doors opening by themselves, a dropped MIA badge persisting as evidence, and
the smiling man still standing in the rain years later. Devices: held-smile frozen
pose (cast pose + face), rain-streak particles frozen mid-air (particle state by
absolute time), selective-mobility staging (some actors posed, others frozen).

## AP. The town where dying was against the law — @roxisstory `2128554674433540470` (2026-12-07, backlog)

720×1280, 63.4 s. 2D white-head stick figures over a 3D French town. The sign
("IT IS FORBIDDEN TO DIE", mayor's seal line) gets a progressive zoom-crop insert
sequence; calendar-page inserts mark WEEK 1 / WEEK 2 / END OF MONTH (Feb 2008) —
our calendar gag covers this form; the sign then appears HUGE over the Earth/France
(scale gag) and on TV news in a café; the judge ends dwarfed by ceiling-high file
piles in the archive. Motivation shown top-down: the one cemetery, completely full.
Devices largely owned; the zoom-crop sign sequence is a nice insert rhythm.

## AQ. How a haircut started a war — @roxisstory `2127141953469104473` (2026-12-07, backlog)

720×1280, 58.8 s. 2D stick figures over painterly 3D. Pure escalation ladder drawn
shot by shot: fireplace bad shave → opened letter → gallows with the letter-holder →
hat-man arrested over lice → cousin orders a humiliation haircut → snowy camp fistful
of hair/CAPTAIN shouted at the gate → second barber, client holds a REVOLT placard to
camera → burning coast/forts/ships panorama. Dissolve transitions ghost one scene
into the next (our pose crossfade is the same idea at actor scale). The escalating
shot scale (2-shot → crowd → panorama) is the reusable rhythm.

## AR. How vinegar opened the Great Pyramid — @roxisstory `2127002503124549735` (2026-12-07, backlog)

720×1280, 64.5 s. 2D stick figures in a low-poly desert/pyramid. The method is SHOWN:
fire against stone → amphorae rows → steam escaping a vertical crack (ECU) → tap. Days
pass as tally-mark groups on the wall (insert), treasure as troughs of gold and a
floor line of ingots counted "by coin", the Caliph ending kneeling over the buried
gold. Tally inserts and crack ECUs fit the gag-insert family; the method-montage
(fire/pots/jars/smoke) is a processes montage we don't yet stage.

## AS. The beekeeper who fed an entire army — @roxisstory `2127245472511520988` (2026-12-07, backlog)

720×1280, 65.0 s. One terracotta honey pot with cream zig-zag rim appears in nearly
every frame — prop-as-identity (the beekeeper otherwise reads by straw hat + apron;
actual hives/bee appear once, late). Structure: forty pots line the path (establishing
prop-line), the general demands fingertip taste-first, one-at-a-time carrying montage
(shelf visibly depleting = time passing), spooning close-ups, then the mass-collapse
finale: hundreds of prone soldiers in the torch-lit yard from aerials. The prone
crowd finale wants the prone pose queued at §AM plus crowd scatter.

## AT. Why an army ran from forty goats — @roxisstory `2127246120388895202` (2026-12-07, backlog)

720×1280, 66.0 s. Mechanism-reveal structure: goats hung belly-in in A-frame slings
DIRECTLY OVER DRUMS — kicking legs beat the drums all night with no drummer; the
reveal sequence (goat over drumhead, legs dangling onto skin) is withheld until the
payoff row. Night exhaustion montage (soldier asleep leaning on the villager, drummer
crying over his drum), sunrise wide: the whole army a tiny retreating column up the
valley road while villagers watch with the goats. Reveal-then-payoff wide is the
rhythm; the sling-over-drum rig is a one-off prop build if ever staged.

## AU. Dementia loop — @verityphonk via @elii.rbl `2130046270186385585` (2026-12-07, user-supplied)

720×1280, 80.0 s, 2401 frames. A day-loop rendered literally: the bed wide shot
bookends the video frame-for-frame (money-shot repetition as dementia metaphor), the
chalkboard progressively fills with repeated "MRS. HALL" lines across the day
(writing-lines as visual degradation), a pancake stack grows to an impossible tower
by evening (scale gag carried as a running prop), and a suit man accompanies the boy
through every scene unchanged. Caption keyword DEMENTIA is yellow-highlighted in
every line; watermark is a mid-frame @elii.rbl tag (unusually centred). Devices:
matched-framing loop bookend (our shot system can author identical cam/look pairs),
accumulating text surface fills, carried scale-gag props. No game mechanic — the
loop IS the mechanic.

## AV. Footprints everywhere — @justblox12 `2126189249158668387` (2026-12-07, backlog)

720×1280, 153 s. The rule is a persistent decal: every step spawns a shoe-print quad
(white sole outline, black tread) on whatever surface — pavement, checker tile,
carpet — alternating L/R, never fading, accumulating until rooms are covered. Story
uses: trail as evidence (followed to a key ECU on a print-covered carpet), slip
hazard (janitor falls), cleaning failure (mop burned in the furnace, prints remain).
Buildable here: deterministic trail quads behind the walking actor as a pure
function of t (stride-spaced past positions), no state. Queued as next props build.

## AW. Touch water = rust — @justblox12 `2126333003949596699` (2026-12-07, backlog)

720×1280, 121 s. Rust replaces body parts: mottled brown blocks for feet/legs, a
detached rusted arm presented as evidence, end-stage glowing bones in a metal box
in a rusted wall. Water props everywhere (buckets, mug, hose, puddles); yellow-
raincoat officials carry the buckets and remains. Buildable: rust look-swap
(petrify sibling in toon_looks: brown palette + pattern off) + bucket prop.
Queued after footprints.

## AX. Whistle comes back — @justblox12 `2126439738265714803` (2026-12-07, backlog)

720×1280, 127 s. Quarry platform story: the whistle's return is drawn as white
streak beams converging back across the sky (frame 39), and emission as one
concentric ring graphic at the mouth (frame 12). Teddy Evie falls to a ledge,
bag catches on a rusty pipe, voices escalate (shouted/squeezed-shut faces) until
the pile-up. Buildable: expanding sound-ring prop at the mouth (torus cycles,
pure function of t) — queued next props build.

## AY. Breakfast superpowers — @justblox12 `2126513012693762196` (2026-12-07, backlog)

720×1280, 155 s. Food-specific powers shown by cause-effect cuts: pancakes,
toast (fire aura + heat ray, toast slice on head as identity), hot grapefruit
(float over the pond), ice cream banned by mayoral sign insert. Powers expire
at 11:59 (full-frame digital clock insert) — sad powerless boy follows. Champion
poster insert ends it; cycle repeats. Buildable: flame-aura prop over the head
(puff-sphere tech), expiry clock is our classroom clock + insert framing,
sign/poster are gag-family inserts. Queued after whistle rings.

## AZ. NeDO announcement — the paper video, mechanics confirmed implemented — @ankahechen `2129458926328639587` (2026-12-08, user-supplied)

1920×1200, 96.4 s. "Simulation is solved." — Neural Deformable Optimizer:
trained on single-layer garments only (15 garments × 56 motions, 98 min on
one RTX 4090), generalises zero-shot to physics never trained. Sheet
inventory maps onto the `wu_cloth` mechanics implemented from the paper
(create `src/wu_cloth.{h,c}` NeDO terms + tests in `wu_tests_cloth_3`):

| Video demo | wu_cloth implementation | Status |
|---|---|---|
| Plasticity (F10–12, "no plasticity energy in training") | `plastic_yield`/`plastic_rate`: rest length grows past yield strain | BUILT + tested |
| Tearing (F13–15, "no topology change") | `tear_strain`: links break (`stiff=0`), torn cells skipped in `cloth_to_mesh` | BUILT + tested |
| Volumetric (F17, 181K tetrahedra) | `volume_keep` surface form, plus `src/wu_tet.{h,c}` proper tet body (Stable Neo-Hookean constraint pair, XPBD) | BUILT (both forms) + tested |
| Robot/ground contact (F9, F18–19) | `ground_on`/`ground_y`: penetration truncation interleaved per iteration | BUILT + tested |
| Shattering (F16, glass cup) | `shatter_on`/`shatter_strain`: torn components become rigid fragments (frozen offsets, gravity-driven centroids) | BUILT + tested (2026-12-08) |
| Stitching (F18–19, patchwork dress) | `cloth_stitch()`: cross-cloth distance constraints solved interleaved | BUILT + tested (2026-12-08) |
| Multi-layer garments (F4–8) | `contact`/`contact_thick`: uniform-grid thickness projection between cloths (hard form of the IPC barrier) | BUILT + tested (2026-12-08) |
| Robustness from random init (F23–24) | XPBD iterate-from-current verified: scrambled sheet recovers rest shape (max strain prints 0.000 after 300 steps; gate < 0.35) | VERIFIED (2026-12-08) |

All eight terms are the paper's "new physics = new energy term in the
incremental potential" recipe, as opt-in fields (0 = legacy bit-identical).
Banner staging (`WU_CLOTH_TEST`) still uses defaults. Tet bodies landed
2026-12-08 (`wu_tet` + `wu_tests_tet` + `tet_gate` + `tet_probe` vision:
solid settled cube, vol ratio 0.989). Film staging of tet props is now wired
2026-12-08 (`tools/toon_tet.c`, `make tet_film_gate` PASS: drops, settles
vol 0.994, no tunneling, present, deterministic; default off = base programme
bit-identical, proved by det_gate + regress).

**Truncation test corrected 2026-12-08.** The first ground-truncation check
added `+1.0` to every point's `y` but never reset `prev`, so the sheet started
with a spurious ~1 m/s upward velocity and EXPLODED to y~53 instead of falling.
The old weak assertion (`min y >= -1e-6`) passed vacuously because the sheet
never crossed the plane -- it flew up. The test now drops from rest
(`prev = x` after the offset) and asserts BOTH the on-case rests on the plane
(min=max=0.0000) and a `ground_off` control on the identical sheet falls through
(min -12.7851). A gate that a non-falling sheet would satisfy is not a gate.


## BA. Scream shrinks — @justblox12 `2126553960479928348` (2026-12-08, backlog)

720×1280, 105.8 s. Rule shown by cause-effect cuts: a scream shrinks its
target. Trigger made visible — white oval sound-ring from the screamer's
mouth ("Aaaaaaah") — effect cued by white puff clouds at the victim, then a
hard scale drop labelled on screen (`1/4` in a transparent bubble over the
tiny pumpkin). Chain reaction is the structure: pink-haired protagonist
screams, Kobi screams, the police officer screams "Desperately" and shrinks
himself; each scream gets its own cut + aftermath reveal (tiny yellow/blue
blocks where people/a bus were, tiny bus vs normal bus `12 CITY` contrast).
Finale: worker falls directly onto a tiny flattened victim on a plate.
Intercut home beats (electricity bill $864.19 insert, 3-tier birthday cake)
reset scale normally between scream cycles. No watermark.
Buildable now: scale-down is cast height scale over ~0.3 s (existing `sA`
machinery), puff cue is the mouth-puff sphere tech scaled up, sound-ring is
a flat torus/disc drawn at the mouth scaling out + fading, `1/4` bubble
label is a gag-insert plate. Chain staging = alternating two-shots, which
the shot system already authors.

## BB. Last male tung — @creativestorytv `2126300023528779961` (2026-12-08, backlog)

1080×1920, 159.4 s. Wooden-puppet world (log heads, carved faces, grain):
news establishes ONE male tung left on Earth, search teams door-to-door.
Protagonist disguises as an elderly woman (white curly wig + pink bow,
floral dress) — body/face unchanged, disguise is wardrobe only. Identifier
prop carries the plot: a gold wristwatch, matched on the WANTED poster
(gag insert, framed on the bar wall), spotted in close-up twice ("Nice
watch") — recognition by prop, not face. Bus gossip beats ("My cousin heard
a male tung snoring behind…"), flee through wet cobblestone night street,
then the lure: hooded purple figure shelters him ("Not the floor.
Termites."), reveals as a woman — "I made that up… I got you" — over a
rope-bound figure already on the table. No watermark. Buildable: disguise =
look-swap (wig+dress over same cast, cf. petrify/rust family), watch is a
one-off prop mesh, WANTED poster is a gag insert, lure/reveal is two-shot
staging with hood-on/hood-off pose swap.

## BC. Touch turns to brick (the crown shop) — @justblox12 `2126638357216436333` (2026-12-08, backlog)

720×1280, 140.0 s. The town's one rule is never written — shown by
enforcement: OPENING frames establish touch→brick transformation, then a
crown on a pedestal behind red rope on red carpet, hinges/locks in close-up,
and the mittens-vs-bare-hands contrast (shopkeeper's mittens vs the boy
forced to bare hands). $10000 case establishes value. Climax chain:
bare touch → pink ostrich appears → shopkeeper shrieks → iron → gold crown
→ pink crown on table, shopkeeper collapsed. Grey-cap boy's shirt reads
"eat sand SALTWATER" (same slogan family as §AV protagonist — reused
character asset across videos). No watermark. Buildable: petrify-family
look-swap for brick (brown block tint + pattern off), rope-barrier pedestal
is static set dressing, mittens = hand-cover prop swap, rule-by-staging
(no sign) matches our insert discipline — the one readable text is the
$10000 case, a prop label.

## BD. Neck Shrinking Machine — @zombieonearth_ `2125876661660889148` (2026-12-08, backlog)

1080×1920, 118.4 s. Inversion of the usual rule: long necks (10–30 m,
bending over streets, wrapping houses) are NORMAL; the normal-neck boy is
the odd one. Cure is a machine: tall factory rig "NECK SHRINKING MACHINE"
with glowing cyan tube chamber — worker's neck bends in, button pressed,
instant shrink. Commercialization shown by street ads + billboard ("GET
YOUR NORMAL NECK BACK!" with price circle) and a demonstration neck
sky-high like a flagpole. Payoff irony: after the boy gets rich, HIS neck
grows gigantic, pierces the mansion roof (cracked hole), head in the sky.
No watermark. Buildable: long neck = stretched neck column via cast scale
axis (non-uniform — needs a neck-stretch pose param, queued), machine is a
static rig prop (tube = emissive cylinder), billboard is a gag insert,
roof-pierce finale is column-through-roof staging. The ad-insert family
already exists; the missing piece is anisotropic cast scaling.

## BE. Corridors — @moldcelibate `2124575897319583949` (2026-12-08, backlog)

576×1024, 144.6 s. Roblox word-by-word horror: a huge spherical monster
(black, white skull spots, spike crown, single circular tooth-ring mouth)
hunts avatars through medieval alleys strung with laundry lines. Ritual
prop: a golden bell on a stone tower, rope-pulled twice by different
avatars ("take a turn" at the bell) — the turn/signal mechanic is shown,
never explained. Escalation by light: grey day → dusk (two monsters) →
near-black night (ladder climb, a small orange object fallen in the
corridor) → empty pre-dawn aftermath: the yellow coat abandoned on a door,
protagonist alone in a vast empty corridor ("nobody came back"). TikTok
watermark `@tskyetherock` burned in (discount: repost-sourced). Buildable:
monster = sphere body + cone teeth ring + leg spikes (one-off prop build),
bell tower is static set dressing, day→night is lighting ramp over one
alley set, abandoned-coat beat is a prop insert. The bell-as-turn-signal
beat (rope pull close-up as scene punctuation) is the transferable device.

## BF. Puppy rescue (photoreal AI — out of lane, one device) — @munnaqpj `2125729723171156305` (2026-12-08, backlog)

720×1280, 98.2 s. Photoreal AI-generated rescue melodrama (cliff puppy →
handcuffed mistakenly → reveals gang in the police car → B&W flashback →
uncuffed/honoured with salute ceremony + CTA card). NOT buildable in our
lane except one device: the B&W flashback (frames 10–13 desaturated cutaway
between colour present-day beats) — our grade path can stage a desaturated
flashback insert via the saturation env if ever needed. Otherwise filed
and discounted: photoreal AI continuity, no staging transfer.

## BG. Animal feud escalation (photoreal AI — out of lane, gag notes) — @g55628830 `2125761307953762740` (2026-12-08, backlog)

720×1280, 106.1 s. AI anthropomorphic-animal slapstick loop: orange cat
causes chaos (cucumber-car, banana-car, melon vehicle), zebra+bull
retaliate, hippo woman dragged in, cabin explodes twice (rebuilt between),
everyone ends bandaged — cat final gag on crutches with IV drip. Cat-head
house (ear roof, eye windows) is the one strong visual. Transferable
notes only: (a) injury-bandage look-swap (white wrap tint on head/arm —
petrify family, cheap if ever staged), (b) escalation-rhythm: same cabin
destroyed/rebuilt/destroyed across cuts, (c) karma-final-gag framing (sole
figure + medical prop, stare to camera). Photoreal AI continuity otherwise
discounted.

## BH. Sky-tree flag climb (photoreal AI — out of lane) — @shahzaibazhar08 `2125796901941616710` (2026-12-08, backlog)

720×1280, 75.3 s. Photoreal AI animal quest: gorilla scare launches the cat
through the sky, tiger throws him from a hut, jungle crash + golden treasure
box, then the escalation centrepiece — one impossibly tall tree, climb from
base wide-shot to broken summit, Palestinian flag planted above the clouds,
glowing angels arrive for an apotheosis close-up. No text/watermark.
Transferable staging note only: vertical escalation rhythm (each beat
physically higher than the last; summit wide → climb close → flag insert →
crowd-of-witnesses finale). Everything else photoreal-AI, discounted.

## BI. Golden owl mask illusion (photoreal AI — out of lane, one device) — @khalidoykq `2126003234707997139` (2026-12-08, backlog)

720×1280, 60.2 s. Photoreal AI fable: poor monkey finds a golden owl mask in
ruin trash; wearing it warps the world — bed gilds, palace fantasy, a
modern-room wearer conjures a golden king statue in white smoke — then
collapse, empty field, mask discarded at his feet. Device worth keeping:
prop-triggered world grade (while the mask is worn the whole frame shifts
gold) — stageable here as an env/shot grade tint keyed to a prop's presence
(mask = one-off prop mesh on the face). Rest photoreal-AI, discounted.
Watermark: small circular creator mark top-left per frame.

## BJ. Queen of Squishies (AI cartoon — out of lane) — @aesthetic_misss `2126376959970001074` (2026-12-08, backlog)

1080×1920, 127.4 s. Glossy AI 3D melodrama: translucent jelly/squishy heads
(candy-bead crown girl, droplet mother, ice-cube man, rainbow doctor).
Jealous queen pours expanding foam over rival (flashback insert), hospital
rush, blame beat ("take responsibility"), twist reveal: victim self-repairs
under the foam — stronger squishy energy. Watermarked (TrendStory.io badge).
Out of lane (AI cartoon continuity); one structural note: the twist is
staged as a mid-prop reveal (foam removal unfinished → she's repairing
herself) — reveal-by-incomplete-removal is a usable beat shape.

## BK. Three on a match (2D explainer — staging notes) — @jizelle_patriot `2126491569096397160` (2026-12-08, backlog)

1080×1920, 53.1 s. Flat 2D WWI explainer: why soldiers never lit three
cigarettes on one match (each flare raises the sniper's certainty; the
third man is shot). Round-white-face soldiers, Brodie helmets, duckboard
trench, starry night. Devices that transfer: (1) the lit match as a single
glowing prop carrying every beat (rule → queue → close-up → POV → shot →
"again" loop ending), (2) first-person rifle POV insert frames as the
consequence beat, (3) loop-ending on the rule restated. Stageable here:
night trench set (classroom/woods kit), match glow = small emissive prop +
point light, POV inserts = camera-in-prop framing. No watermark.

## BL. I Was His Present — @hisytstory `2126693094540148864` (2026-12-08, backlog)

720×1280, 84.2 s. AI 3D cartoon hunt story: narrator is literally offered as
a wrapped birthday present (gift box with polka-dot ribbon insert beat);
the friend in camo + party hat rejects it — "No… my own. Get you." — then
hunts him: projectile (dart with pink tip, motion-blur insert), fall,
tree climb, vines felt around, a net thrown down and tangled in the foliage
(the trap fails on environment), climb down, run deeper, flag down a police
officer (cliffhanger cut). No watermark (shirt logo only). Out-of-lane AI
continuity, but beats transfer: present-box insert, tree-climb escape
staging (vertical two-shot), net-vs-foliage trap failure — all stageable
with prop + set pieces we have.

## BM. Thanksgiving plus-one (doppelganger) — @justblox12 `2126798784525197705` (2026-12-08, backlog)

720×1280, 107.6 s. Roblox horror: a tall pale entity invites itself every
Thanksgiving, knows the family (notebook close-up of hands writing names),
sneaks into the kitchen and impersonates — first Uncle Ray (two identical
Rays in one frame, "same fillings"), then via Mom's apron. Detection beat:
Grandma questions him; the tell is competence ("wasn't bad at washing a
dish" — the fake is too helpful); reveal = entity in stained apron, head
tilted, glowing eyes; ends mid-sentence cliffhanger (Part 1). No watermark.
Strong transferables: (1) SAME ACTOR TWICE in frame (duplicate Ray) —
buildable today: B with A's look-swap at a second mark; (2) impostor-tell
staging (too-helpful action as the giveaway, detected by the elder);
(3) apron prop-swap as the impersonation visual. The duplicate-actor
two-shot is the queued build.

## BN. Everybody stinks (bathing banned) — @justblox12 `2126979467872817481` (2026-12-08, backlog)

720×1280, 108.7 s. Rule shown by inserts: crossed-out bathtub poster
("NO BATHS!"), closed pool, town banner "STAY STINKY, STAY S…". Liam secretly
bathes (sparkles/foam = clean code; translucent green glow = stink code);
fresh smell attracts brown mud monsters with glowing yellow eyes to the
house glass; survival = mud camouflage (ends mud-covered, smiling, holding
his stinky companion). Visual code is fully systematic: green cloud = odor,
sparkle = clean, mud = safe. No watermark. Buildable: poster/banner are
gag inserts; green stink cloud = puff-sphere tech tinted (exists, recolour);
mud look-swap = petrify family brown tint; monster eyes = emissive pair
prop. The smell-made-visible effect system is the transferable device.

## BO. Spilled tea on the deadliest samurai — @emilycarteas `2126984514052440189` (2026-12-08, backlog)

720×1280, 72.5 s. Flat 2D cartoon: nervous tea companion panics before a
feared samurai, flees across a canal bridge at night, flashback to the
master's lesson (whisking tea = sword handling; whisk close-up insert),
returns at sunset transformed — calm half-lidded expression, katana
stance — and offers tea with shaking hands over canal water (cliffhanger).
Transferables: (1) expression swap as character arc (panic face → calm
face = our `mood` field), (2) lesson-flashback insert structure,
(3) shaking-hands offer close-up as climax beat. No watermark, no in-world
text. Stageable with existing sets (woods/street) + mood swaps; no new
mechanism needed beyond a tea-bowl prop insert.

## BP. Squishies Part 2 (foam attack in full) — @unwuchu `2126905215072833569` (2026-12-08, backlog)

720×1280, 128.2 s. Direct sequel to §BJ (same cast/world): the foam attack
shown in full (bucket pour on school lawn, accomplice girl), Ice Cube boy
carry-rescue, authority confrontation, hospital rush (pink toy car crash
gag insert), near-death vigil, doctor's unfinished-foam-removal reveal
("never seen anything like it in my entire career"), sister's defeat line,
bedside cliffhanger ending on a sealed paper sack cracking with glowing
lightning (power-awakening tease). No watermark. Out-of-lane AI cartoon;
noted as series continuity with §BJ (same asset reuse across parts — the
foam attack is staged once as flashback, once in full).

## BQ. Suicide knob explainer — @jizelle_patriot `2126936800812003807` (2026-12-08, backlog)

720×1280, 49.8 s. Low-poly 3D + stick-figure explainer: the steering
"suicide knob" (glowing orange knob highlighted in close-up inserts),
one-handed proud use, older-man warning reaction cutaway, then danger demo
(truck on cliff-edge dirt track intercut with driver panic). Devices:
prop-highlight close-up (the knob literally glows as the subject),
warning-face cutaway beat, peril establishing exterior repeated between
interior reactions. No in-world text; small channel mark top-right.
Stageable note only: glowing-prop insert is our emissive-prop + camera
insert pattern; no new mechanism.

## BR. Pause time for 10 seconds — @justblox12 `2127012491033288728` (2026-12-08, backlog)

720×1280, 71.8 s. Wearable pause device: black wrist strap, glowing cyan
circular `||` button (extreme close-up opening beat). HUD top-center:
`||` + countdown + underline bar, resets to 10 on re-activation, turns RED
at 2→1 s. Frozen world shown mechanically: pedestrians stopped mid-stride
on the crosswalk, bus driver frozen mouth-open, a person thrown mid-air, a
black bar suspended. The cyan glow transfers holder-to-holder (device is
passed/re-grabbed under time pressure); rescue = reposition obstacles by
inches inside the window across two pauses; clock insert 12:01 aftermath.
No watermark. Stageable here almost verbatim: frozen crowd = held poses
(pose_at fixed t) while the hero's pose clock runs — shot-local pose times
already support this; HUD is the hud text family; wristband = small torus
prop with emissive disc (puff-sphere tech). The countdown-turns-red urgency
beat is an overlay colour swap.

## BS. One cart stops an army — @emilycarteas `2127019746004767054` (2026-12-08, backlog)

720×1280, 66.9 s. Low-poly 3D + stick-figure cast: outnumbered garrison,
inventor reveals a wooden cart bearing a perforated board — dozens of
holes, each a bamboo rocket tube, all linked by one string fuse. Overnight
haul onto the castle wall (rainy night loading beats), dawn readiness,
enemy closes in dense formation, string pulled: fuse splits/fans to every
tube, simultaneous volley, one rocket's explosion in the packed formation
halts the advance — no sword fight. Devices: invention-reveal insert
(board close-up before cart wide), fuse-fan volley (puff/particle spray
family, elongated), day→night→dawn lighting ramp over one wall location,
dense-army crowd scatter (existing crowd tech). Faint centre watermark.

## BT. Rich live in giant bunkers — @_robloxstories `2127077778755584504` (2026-12-08, backlog)

720×1280, 135.7 s. Surface disaster (plane accident/jet crash under storm
clouds) → billionaires' underground city: skyscrapers, mansion+pool, parks
under a hanging artificial sun sphere, cables converging to a glowing
reactor core (infrastructure inserts), golden-domed entrance. Poor family
queues on the dark surface; finale: run to the doors, "OPEN TO EVERYONE"
banner over the gate, boy ends at the mansion pool. No watermark.
Transferables: (1) cross-section establishing shot (surface city stacked
over bunker city in ONE frame, opening and echoing late) — stageable as a
split-level set; (2) artificial sun = emissive sphere prop (shelter-lamp
tech); (3) contrast structure surface-storm vs underground-daylight via
lighting only. The gate banner is a gag-family insert.

## BU. Why samurai swords are curved — @jizelle_patriot `2127043822261788720` (2026-12-08, backlog)

720×1280, 66.8 s. Chibi 3D explainer of differential hardening: uniform
sword shatters or bends (broken-pile insert), smith coats blade in thick
mud (spine thick, edge thin — close-up insert), forge heats, quench
(underwater blade shot, slow sink), edge hardens/spine stays tough and the
unequal cooling pulls the curve (sori) — payoff comparison vs rival's
sword next morning. Devices: process close-up inserts (mud coat, quench),
failure-before-method structure, before/after prop comparison. No
watermark, no in-world text. Stageable notes only: process inserts are our
gag-insert family; the quench-underwater shot is a camera-below-surface
framing we do not yet stage (water plane + submerged cam is the §BO-adjacent
underwater tech already built).

## BV. Tung Tung pepper house (AI brainrot — out of lane) — @bueze006 `2126331133583380986` (2026-12-08, backlog)

720×1280, 61.4 s. Surreal AI mashup: giant red pepper crocodile (fire-breath
established on a lily pond), then a house tour inside a fleshy red pepper
tunnel — the SAME hall across cuts progressively fills: empty → pink lotus
petals → white milky floor → fully furnished Chinese living room (tea table,
shelves, lanterns) while tiny Tung Tung walks it. Crocodile arrives in the
doorway backlit; tea beat; green peashooter plant swallows Tung Tung (final
gag, unresolved). Watermark "Creative DIY Brainrot" throughout. Out of lane;
one transferable staging device: progressive set-dressing escalation across
cuts to show time passing in one location (empty → scattered → furnished).

## BW. Bailed killer / town silence (2D true-crime story) — @treyscalez `2126041304421323256` (2026-12-08, backlog)

1080×1920, 102.0 s. Finished 2D cel narration (NOT a tutorial/demo despite
the post text): heavyset attacker survives 21 court appearances on bail,
burns a house, drinks at the bar next morning while the sheriff responds;
street shooting into his red truck (woman bloodied in passenger seat),
crowd forms a ring, "nobody calls" — sheriff's "Who fired?" unanswered;
epilogue card "45 years later" with the armed crowd still gathered.
Devices: release-repeat-cycle narration structure, crowd-as-chorus staging
(ring formation aerial), epilogue time-jump card. Flat thick-outline style
is adjacent to our look family. No watermark.

## BX. Black door at ten — @justblox12 `2127264743169851821` (2026-12-08, backlog)

720×1280, 110.2 s. A tall black door with a small gold knob appears inside a
child's bedroom where no door should be. Beats: knob-close-up insert
(opens on the gold circle), waiting hours in bed, a friend intercut at
school lockers, surreal orange hallway (glowing oval windows — the door's
other side?), yellow key extreme close-up, mother frozen in bed hand-to-
mouth, night street outside, child hiding peeking from a wardrobe —
cliffhanger mid-sentence. No watermark. Buildable: impossible-door prop
(black slab + gold knob sphere on a bedroom wall is one set-dressing build),
key insert = gag insert family, wardrobe hiding = existing furniture set.
The knob-first cold open (abstract gold circle for 5 s before context) is
the transferable hook device.

## BY. Glowing footprints — @_robloxstories `2127435245989572701` (2026-12-08, backlog)

720×1280, 137.7 s. Night rule: everyone's footprints glow cyan; RED
footprints signal terror/the non-human. Boy (16, midnight shift, flashlight
routine, clock insert ~11:57) follows a red trail into fog: strides get
longer, an enormous four-legged creature walks BACKWARDS leaving red prints,
boy turns completely around — the bun-girl behind him, eyes glowing red
(cliffhanger). Direct extension of our §AV footprint trail: cyan-at-rest /
red-by-state colouring + night grade is the queued variant (trail quads
exist; emissive tint + state colour are the delta). Backwards-walking
monster is a pose/rig reuse (reverse gait). No watermark.

## BZ. Sleep = aging — @justblox12 `2127522669084152097` (2026-12-08, backlog)

720×1280, 136.8 s. Rule: sleeping skips time and ages the sleeper — wake up
taller, outgrowing school furniture. Shown by fit gags: can't reach his
locker, squeezed grimacing at a classroom desk, sleeping on the floor under
FRIDAY/SUNDAY calendar inserts, Christmas ending on a living-room rug.
Lifespan montage open (baby→1987 class→fortieth). Devices: calendar inserts
as time-skip punctuation, size-misfit comedy (our cast scale machinery runs
this directly — shrink tech inverted). No watermark.

## CA. Rewind clock costs years — @justblox12 `2127636465463222483` (2026-12-08, backlog)

720×1280, 330.0 s. Wrist device rewinds the station clock (−16 MIN → 14:01
overlay); each rewind adds BIO AGE +8 (21→29→37 UI overlays, protagonist
visibly greys/beards). Station clocks everywhere (13:58→14:20 boards,
DOWNTOWN 14:00 BOARDING) make time legible in every frame; spiral glow on a
pillar is the anomaly visual. Finale callback: the flat 2D bench photo from
mid-video is held by the now-older pair on the same bench — photo prop as
time-passing proof. Devices: bio-age HUD counter (hud family), repeated
clock inserts, photo-callback finale. No watermark, no creator mark.

## CB. Aqua Haven (live underwater) — @justblox12 `2126687596768288845` (2026-12-08, backlog)

720×1280, 480.0 s. Glass biodomes + tube walkways on the seabed, artificial
sun inside the main dome, surface shown barren/flooded (late reveal frame:
ruined half-submerged towers — the reason is saved for the back half).
Crisis chain: contamination detected at Coastal Canyon → intake fan
stopped, emergency air reserve countdown (27 MIN) → map-room planning
(labeled map insert: COASTAL CANYON/RIDGE/PURIFICATION PLANT/INTAKE 2) →
sub launch overriding Ellie's objection → canyon run, rusted intake pipe,
filter clearing (water goes lighter) → fans restart, domestic calm.
Diegetic screen text throughout (LIFE SUPPORT CONTROL, SURFACE CAM 3,
EMERGENCY AIR RESERVE IN USE) — control-room inserts are our hud/screen
family; the labeled-map prop insert is the transferable device. No
watermark.

## CC. Reincarnated as a pet — @justblox12 `2127209526869049364` (2026-12-08, backlog)

720×1280, 480.0 s. Long-form grief arc: puppy adopted from Maple Animal
Shelter (box insert, shelter paper with NAME/AGE fields, notebook checklist
prop), boy deteriorates through sleepless nights under a star projector,
storm-memory trigger (desk photo of two figures under a blanket in
lightning), finds the star cap → remembers Leo → names the puppy Sunny →
calm star-watching resolution with Leo's portrait on the shelf. Devices:
paper-insert props (shelter form, checklist), photo-on-shelf callback
(memory object introduced early, pays off late), projector-light night
grade. No watermark. Stageable notes only; the pet itself is a small
quadruped build we do not yet have (queued if ever staged).

## CD. Moth as big as a house — @justblox12 `2127680085113311338` (2026-12-08, backlog)

720×1280, 100.7 s. Night town under a house-sized white moth (black-spotted
wings, glowing yellow eyes/antenna tips). Tally board insert: GONE / 312 in
red numerals. Family keeps lights on in bed; long dining table set for four
with figures at far ends (empty seats = the taken). Midnight: crowd gathers
with tripod lanterns, moth lowers its head to ground level before a small
girl (scale-contrast insert beat), everyone stands still, woman cries,
girl smiles; ends on window-light motif. Devices: disappearance counter
board (insert family), lantern-gathering crowd (existing crowd + lamp
props), head-lowering giant-prop contrast (our scale machinery stages the
size relationship). No watermark.

## CE. Traffic jam since 1987 — @justblox12 `2127765131254014368` (2026-12-08, backlog)

720×1280, 145.3 s. Bumper-to-bumper jam that never moves while people live
entire lives inside it: kid laughing on a car roof, dad standing on a car
angry, Grandma reading a newspaper in her car (headline insert CAR ON…),
sandwiches on cardboard on a roof, school bus full of waving kids, mowing
the verge, books stacked on a roof, laundry hung up over the jam. New
generation = three ducklings with scarves crossing the road freely while
cars stay stuck. Finale: engines everywhere, Mom finally drove. Devices:
static-set time montage (same world, grown/aged cast across cuts — pose +
scale changes only), newspaper insert, ducks-crossing overhead beat. No
watermark.

## CF. Rich vs the poor (surveillance hill) — @_robloxstories `2127120680009564346` (2026-12-08, backlog)

720×1280, 175.8 s. Medieval town split by a steep cobbled hill: patched
poor in a dim cottage below, cane-carrying Mister in a gold/red-carpet
mansion above. Beats: birthday cake in the cottage, boy sharpens a red-
handled knife (insert), climbs to the mansion, discovers the surveillance
wall — monitor inserts labeled LIVE COTTAGE / LIVE CAM 391 showing the
poor family's own rooms — cracked-gold-floor orb room, a padlock extreme
close-up on a gate, cliffhanger in the control room. Devices: screen-in-
frame surveillance inserts (our hud/screen family), vertical class-divide
staging (hill as set geometry), padlock close-up. No watermark.

## CG. The Chain (498 links) — @_robloxstories `2127808669962105040` (2026-12-08, backlog)

720×1280, 143.4 s. Pastoral → snowfield: contest announced at a wooden
desk, walk to the edge of the land (cloud-mountain horizon), meeting the
Shouter, then a snow arena where oversized chain rings are hauled and a
human pyramid of backs (hundreds) piles beside a giant wheel/lever
mechanism; lone figure stands before it "for them"; final count card 498.
Devices: oversized-link prop chain (torus-link props), crowd pyramid of
prone bodies (connects to the §AS prone-finale queue — same mass-prone
build), count-card finale insert. No watermark, no in-world signs.

## CH. School bus never stops — @_robloxstories `2127847280271392827` (2026-12-08, backlog)

720×1280, 110.6 s. Finn boards; driver is frozen slumped over the wheel —
seen in the rearview mirror as black blocks — bell rings uselessly,
passengers thrown/fallen prone between green seats, controls shot with no
hands on them, onlookers (Grandma, kids) watch it pass every stop; ends
stomach-in-knots at the stop sign. Devices: bus-interior aisle shots,
mirror insert (planar-reflection family — our film planar pass can stage
the mirror reveal), empty-controls close-up as the giveaway beat. Blue
bus-stop pictogram sign. No watermark.

## CI. We all drew fan art — @hisytstory `2127644362209165793` (2026-12-08, backlog)

720×1280, 105.0 s. AI 3D cartoon: orange-haired boy's classroom drawing
("HIS STORY" stick figure with sun head — paper insert) becomes fan art of
himself on classmates' phones (social-grid insert, four portraits), he
recreates his favorite with shaking hands (low hand close-up), teacher
anxiety beats, resolves by posting his own selfie/project. Devices:
phone-screen grid inserts and paper-drawing inserts — both our screen/gag
insert families with existing text rendering. Creator tag "woofdy" on the
fan-art post frame only. Teacher/dad worry triangle noted; AI-continuity
discounted, inserts transferable.

## CJ. Dancing cows (monthly OUA OUA) — @ishimwedivine_ `2127779207585415223` (2026-12-08, backlog)

720×1280, 83.1 s. First of every month every cow stands and dances except
the narrator's (sitting, half-lidded, gold bell). Comparison ladder: the
teacher's cow dances at SCHOOL, Grandpa's very old glasses-wearing cow
dances, everyone else's dances. A phone-comment UI insert jokes "Is it
loading?" (16:20 status bar, Jace comment, 47 hearts). Attempts: disco
room (ball, colored lights, headphones on the cow), the boy dances in the
whole town street for her; Grandpa's advice beat; night comfort under a
full moon ("It's okay… for a long time") → she spins with sparkles,
becomes "Best cow in town," bookends indoors on calendar page 20. Devices:
exception-character structure, comment-UI insert (screen family), disco
lighting ramp, calendar insert. No sheet watermark (in-frame comment UI
only).

## CK. Cows with painted eyes (photoreal AI — out of lane) — @cosmoseuropa `2126642634718323026` (2026-12-08, backlog)

720×1280, 72.0 s. Photoreal AI explainer of a real practice: herder paints
large eyes on cattle hindquarters (repaint every four weeks); lioness
stalks from behind at sunset, freezes at the staring painted eyes, ambush
fails; four years, no painted cow killed. No text beyond subtitles, no
watermark. Out of lane (photoreal AI); the fake-eye paint is a texture-level
gag only — noted, not queued.

## CL. Don't step on the crack — @justblox12 `2127969075569848457` (2026-12-08, backlog)

720×1280, 128.0 s. Nursery rhyme literalized: sidewalks carry glowing
PURPLE cracks; stepping drops you into a vine/root cavern under the town
with glowing mushrooms. Evidence beat: dropped cane + grey hat left at a
bakery crack ("she lost…"); firefighter backstory (fire hose, the woman
left behind, a drop). Years pass underground (trapped figures, counted
step badges 11/3/5 as on-screen counters); firefighter leads the count
back to the surface; girl waits on porch steps the whole time ("zero" →
return); ending shock reaction. Devices: emissive ground-crack decals
(footprint-trail family, purple state), underworld second-set (cavern
relight of a wood-int set), step-count HUD badges. Signs: BAKERY,
…ELEMENTARY. No watermark.

## CM. We never stop running — @_robloxstories `2127859650175336536` (2026-12-08, backlog)

720×1280, 93.1 s. Floating circular island in clouds around a central
tower; a massive segmented orange wall runs the perimeter on cables;
everyone runs the ring paths forever. Protagonist breaks off: tower base,
hilltop overlook of wall+cables to a distant peak, rejoins crowd, tries to
stop (arms spread, crowd streaming past), aerial reset = frame-1 island
wide, ends happily running abreast with companions — loop structure, no
resolution. Devices: ring-path crowd running (our crowd walk on a circle),
matched-framing loop bookend (cf. §AU), wall+cable infrastructure wide.
No watermark, no in-world signs.

## CN. Nobody leaves after dying — @ishimwedivine_ `2127852446131028306` (2026-12-08, backlog)

720×1280, 115.5 s. Dead keep routines: dad drives the boy home (98.5 radio
insert, shaking-wheel close-up), townsfolk sit in class, worker pushes a
bench of seated figures at sunset. Reveal chain: roadside memorial at a
tree (white cross, wreath, candles), boy looks from memorial to the driver's
seat in shock, his own framed photo alone on a cafeteria table, his photos
hanging on the cross, dad slumped head-down over the wheel, foggy road back
to the tree. Devices: memorial-cross insert with hanging photo plaques
(plaque family), ghost-normal staging (dead actor performing routine —
petrify-family stillness inverted: full motion, wrong context), framed-photo
on empty table absence beat. No watermark.

## CO. Principal hero (flat storytime) — @thecreativesys `2127893006216819004` (2026-12-08, backlog)

720×1280, 85.5 s. Completed flat 2D cel anecdote (thick outlines, grain,
golden-hour windows): heavyset principal talks down a 16-year-old shotgun
hostage-taker ("I want a boombox." / "Them."), officer grabs the boy from
behind; act 2 sea rescue (rope tied around waist close-up, underwater
drag-back); auditorium award, two-medals chest close-up payoff "won it.
Twice." Duration is shown by a wall-clock insert ("For 40 minutes").
Devices: clock-insert for elapsed time (exists), dialogue-caption exchange
beats, medal close-up payoff. Style note: flat-outline cel is adjacent to
our ink-pass lane. No watermark.

## CP. A mask follows everyone — @_robloxstories `2128189705053503736` (2026-12-08, backlog)

720×1280, 160.3 s. Every towns-person is silently followed by a tall
emaciated figure with a blank white oval mask (crescent eyes, U-grin) —
bus, bench, soccer, square, school. A black ribbed/clawed variant is the
active night predator. Lore delivered by newspaper insert (HOPE GAZETTE:
"BARE CHILD GETS 13 YEARS", photo of the black figure with the little
brother "the night before"); cracked-mask forehead close-up; clock insert;
finale: discarded cracked masks on dark ground, then a day procession of
people+masks receding down the road centerline. Devices: follower-figure
staging (trailing second actor per person — crowd tech), mask-face prop
(oval + crescent decal pair), newspaper insert. Sign: TOWN HALL. No
watermark.

## CQ. The Numbers house — @_robloxstories `2128211096561721528` (2026-12-08, backlog)

720×1280, 159.8 s. Orphanage where children are numbers (980 Wes, 950, 730
printed on cheeks), identical white pajamas, Mother staff in apron. Beats:
knife-hand close-up insert at night, huddle planning ("A PLAN"), dining-hall
confrontation, packing/bag on bed, birthday cake days beat, house on fire
wide, town aerial, handwritten tree sign "TOOK YOU LONG ENOUGH", ADOPTED
close-up ending. Devices: cheek-number identification (texture-level gag),
sign-on-tree insert (gag plaque family), fire-grade wide (orange lighting
+ emissive windows). No watermark.

## CR. Fall asleep, you float — @_robloxstories `2128519536626598319` (2026-12-08, backlog)

720×1280, 113.2 s. Sleeping levitates people (and the dog). Defence is a
rope system: tied from bed across the floor, up through skylight/porch to
the neighbours' poles; loose ropes spin their sleepers. Beats: mother
checking bed, rope close-up, suited man scared on converging poles, dog
floating upside-down on the kitchen ceiling (running gag), boy tying his
own rope, birthday kitchen scene, whole-neighborhood night aerial of tiny
floaters on ropes, boy pulled up screaming while the dog watches from the
bed window, final aerial of the floating suburb. Devices: anchor-rope
staging (thin line props), ceiling-upside-down pose reuse, vertical-scale
aerial insert. No watermark; HAPPY BIRTHDAY letters cropped in one frame.

## CS. Weakest assassin, broken WINDOW skill — @_robloxstories `2128536490276008075` (2026-12-08, backlog)

720×1280, 119.9 s. Academy nobody (argyle uniform, BULLY name tag, ANGIE /
HENRY tags floating over partners) unlocks WINDOW foresight. The skill is
explained purely in UI boxes: boss [SEES: +10 SEC] vs protagonist
[NEED: WHOLE FIGHT][HAVE: +1 HOUR] → +12 HOURS → [LIMIT: REACHED] +24
HOURS; clock overlays 12:00 PM → 4:00 PM mark time skips; ACADEMY RANKINGS
board (#1 VIPER…) behind training chaos; glowing footpath preview on
floorboards; cliffhanger "Cheat". Devices: floating name tags (hud family,
world-anchored), stat-compare UI inserts, rankings-board insert, clock
overlays for time skips. No watermark.

## CT. Tung tung tung sahur — @justblox12 `2128016559650287980` (2026-12-08, backlog)

720×1280, 108.4 s. Friendly giant wooden bat-man with a photoreal face and
a baseball bat walks the town by day; night patrol past the brick SCHOOL
(clock ≈12:00 insert above the sign). Beats: crosswalk intro, townsfolk
shocked as he looms, fallen yellow blob helped halfway with a bucket, low-
angle giant feet on the sidewalk, bat-assisted lift ("helping Kevin"),
bird-nest-on-head gag character, moonlit carry-the-bin wide, direct-to-
camera wave "subscribe" outro. Devices: giant-actor scale contrast
(scale machinery), midnight clock insert, nest gag prop. Hoodie text
"in this town!". No watermark.

## CU. Pirates load cheese — @no_bodytoldyou `2128120499649572967` (2026-12-08, backlog)

720×1280, 74.5 s. 2D white-head stick figures on a 3D wooden ship (the
§P/§Q style family): enemy closing, swords useless, the only ammunition is
giant cheese wheels — storeroom chest ripped open, wheels shoved into
every cannon (loading inserts), full barrage, wedges land on the enemy
sail (straw-hat skull flag, One Piece parody) but every shot misses;
protagonist ends wearing the straw hat over his "C" cap. Devices: wrong-
ammo loading montage, miss-punchline structure. Rain/night deck alternation
with day. No watermark beyond the cap insignia.

## CV. Burglar who only moved furniture — @gracepeter89128 `2128397689075421257` (2026-12-08, backlog)

720×1280, 58.4 s. Flat 2D white-head family (cf. §P/§CU): every night the
fridge, then the sofa, then the whole room move; police peephole fisheye
insert finds nothing; homeowner stakes out at 3 a.m. (headlamp cap, bat,
blanket-wrapped on the sofa) and still wakes to a rearranged room; twist:
buyer arrives holding the key, final night shot burglar settled on the
sofa beside the cat under a SOLD/FOR SALE window sign. Devices: overnight
set-dressing swap montage (cf. §BV progressive fill), peephole circular
insert framing, key close-up, window-sign insert. No watermark.

## CW. Lyric montage (killed/mother) — @Rebel_Roblox `2128178380608864296` (2026-12-08, backlog)

720×1280, 146.4 s. Song-lyric visualization in a medieval coastal Roblox
town: death montage (killed/kids/lightning strike), feast tables, lone
man's boat journey and storm trauma (repeated lightning close-ups), cyan
glow-icon motif, closing sea view. Plot is fragmentary by design (lyric
words sampled); filed as a form note only — repeated-keyword caption
rhythm over a montage of grief beats. No watermark, no legible in-world
signs.

## CX. The Long Dark — @_robloxstories `2128573232357810350` (2026-12-08, backlog)

720×1280, 106.0 s. Sun/moon town after an eclipse: daylight lasts minutes,
sun gone a year. Grey stone people stand motionless in market/street/plaza
throughout (the petrified population — our petrify look stages this
directly); sun/moon pictorial system on clock dial, bunting, rugs, framed
art. Second half narrows to a family: seated white-haired woman holding a
box in the same chair across cuts, plaid man handing the blue boy envelopes
at a kindergarten-referenced table. Devices: stone-people staging (built),
eclipse-over-tower wide, fixed-anchor seated figure across cuts. No
watermark, no legible shop signs.

## CY. Everyone has an Iron Man suit — @_robloxstories `2128600159789425017` (2026-12-08, backlog)

720×1280, 175.9 s. School where powered suits are standard kit; FINAL SUIT
EXAM today. Rule-sign insert (1. Scan ONE element / 2. ONE element per
suit / 3. No flying indoors!), cafeteria menu board (TODAY'S LUNCH…),
UPGRADE SUCCESSFUL popup, PRINCIPAL lanyard badge, MARK 0 HUD ability list
(FIRE/WATER/EARTH/LIGHTNING — UNLOCKED), earth boy lifts the whole rock
mountain and drops it on the school, rusty zero suit transforms to cosmic
purple/gold. Devices: rules-sign and menu-board inserts (gag family), HUD
ability panel (screen family), banner text. No watermark.

## CZ. Post 7: long-neck town spotlight — @slickmanthing `2128623863915303063` (2026-12-08, backlog)

720×1280, 68.8 s. Same universe as §BD (long-neck town): Wrapped-style
spotlight on one resident ("I've just got good posture" speech bubble).
Gags: neck bending through doors, bird nest on head by the clock tower,
neck U-turn under a party ceiling, father climbs a ladder up the neck,
toast bookend (bakery "Morning, son." → window "Son. Pass the toast."),
speech-bubble dialogue throughout. Screen insert: corn BLOCKED
prohibition card ("Corn is blocked. Nobody can switch it off"). Signs:
PASTEL CAF[E], [BAK]ERY, [PA]RTY, doors 7/12/12A. Series continuity with
§BD noted. No watermark.

## DA. Eraser / pencil / sharpener melodrama — @thatchaosgirl9 `2128593588900765740` (2026-12-08, backlog)

720×1280, 60.3 s. Glossy Pixar-object soap: the Pencil husband secretly
visits the Sharpener ("THE SHARPENING ROOM" neon sign) and gets physically
SHORTER each visit; Eraser wife spots sawdust evidence, follows him at
night, confronts ("SHARPENED BY ANOTHER WOMAN"), secret-reveal cliffhanger.
Devices: progressive shrink as relationship meter (scale machinery stages
this directly), evidence-prop (sawdust), neon signage. Watermark
@thatchaosgirl19 top edge. Object-casting melodrama out of lane; shrink
meter noted.

## DB. Touch the limbo bar — @justblox12 `2128630468145041895` (2026-12-08, backlog)

720×1280, 99.7 s. Twin giants (teal suits, bow ties, boater hats, striped
pole legs) hold a glowing yellow limbo bar across the whole street; touch
it and you join the endless conga line — karaoke night, bonfire, Mom eating
shrimp on a lounger inside the loop. Escape attempt reaches the TOWN
LIMITS sign and fails; next day the boy touches the bar himself; posed
finale under a green "1 BAR!" sign. Devices: giant-operator scale staging
(built), snake-path crowd line (crowd tech on a path), limits-sign insert.
No watermark.

## DC. Lose at home, mascot eats you — @justblox12 `2128721459065552947` (2026-12-08, backlog)

720×1280, 115.3 s. Giant badger mascot with a TRANSPARENT belly window:
the 1986 team lives miniaturized inside in rows (proof insert). Scoreboard
inserts (HOME 21 – 1:59 – RIVERTON 24, QTR 4), fascia DON'T LOSE IT, phone
group-chat insert, PEP RALLY poster with timer, GULP escalation (ref and
fan eaten, belly fills with new victims), countdown placard 0:06, ear
whisper twist — mascot releases everyone onto the field, scoreboard
resets 0–0, subscribe end card. Devices: contained-miniature staging
(shrunken cast inside a glass prop — shrink tech + transparent prop),
scoreboard/phone inserts (screen family). No watermark.

## DD. Ten thousand mattresses — @_robloxstories `2128850811686191364` (2026-12-08, backlog)

720×1280, 120.5 s. Princess-and-the-Pea town: a 10,000-mattress tower,
everyone exhausted (bus driver asleep at the wheel, shops empty — running
sleep gag with Z symbols). Mayor decree from a stage, mattress #1 extreme
close-up (blue, white stars, big "1"), frog mascot recurring on mattresses,
MATTRESS CHECK clipboard insert inside the stack, workers lifting, boy with
frog on shoulder reaches the canopy bed on top; years-later street, blonde
neighbor wakes worried (loop ending). Devices: numbered-prop close-up,
clipboard-checklist insert, seasonal aerial time-pass. No watermark.

## DE. Trained 1,000 years in my sleep — @_robloxstories `2128899381843697686` (2026-12-08, backlog)

720×1280, 139.9 s. Mocked academy student falls asleep into DREAM TRAINING:
SYSTEM popup (SKILL AWAKENED / THUNDER FIST), desert mentor montage with
escalating year-counter inserts (126 → 439 → 743 → 1,000 YEARS), wakes to
one-motion arena win, rival kneels, full ACADEMY RANKINGS board insert
(#1 KAI VALEMONT … #8 PIP ONWIN), GRAND FINAL VS screen — then back in bed
("it?") loop ending. Devices: escalating-counter UI inserts (hud family),
rankings board (cf. §CS), dream bookend. No watermark.

## DF. Grandpa's couch → 1966 — @justblox12 `2129174903203254362` (2026-12-08, backlog)

720×1280, 137.2 s. Nap on Grandpa's couch wakes the crown boy in 1966 with
young Grandpa (SAME green zigzag sweater links kid and elder — costume
identity across ages). Beats: couch-cushion smoke puff open, dozing lineup,
antenna radio, moving boxes (TOYS), KEEP OUT box fort sign, stick-figure TV
prop twice, songs/dancing, top-down squeaky-couch shot, sparkle-particle
edit overlay throughout, closing two-shot "sixty". Devices: same-outfit
age-link (look-swap family: identical clothes, scale/hair change), box-sign
insert, sparkle grade. No watermark.

## DG. Twisted town: farm animals — @i `2129023013337391455` (2026-12-08, backlog)

720×1280, 133.0 s. Inverted farm rule: you PLANT animals — sheep in soil
plots, a "snapdragon" dragon — water them and they grow. Hero raises the
frog Dingle through seasons (snow, sunset buckets) to a wooden DAY 100 sign
insert; it becomes a giant golden plant, then a rainbow phoenix raining
gold on the town, cosmic watering-can cutaway — final-night twist: horned
cracked demon-dragon and spider monster over his house, hero smiling
unaware. Posters: GROW!, SAVE! with rising chart; +1 popup. Devices:
day-counter sign inserts, seasonal growth montage (scale growth across
cuts — built), poster pair. No watermark.

## DH. Every memory has a price — @gracepeter89128 `2129060284908351999` (2026-12-08, backlog)

720×1280, 77.9 s. 2D white-head lane (cf. §CV): memory shops buy birthdays/
summers/years for cash; memories weighed on a HAPPINESS scale dial, jarred
in windows, entered in a ledger. Ledger insert is fully legible: YEAR
2025–2016 SOLD with prices, YEAR 2018 ★ unsold (the frog year — pin, toy,
cap motifs recur). Signs: BOUGHT & SOLD, WE BUY SUMMERS, MEMORY bought &
sold CASH TODAY. Warm-gold flashbacks vs blue-wet present grading.
Devices: tabular ledger insert (text family), lighting-graded flashback
structure, motif-prop recurrence (frog). No watermark.

## DI. Everyone is a robot, except me — @_robloxstories `2129242643347480985` (2026-12-08, backlog)

720×1280, 164.2 s. Last human hides in a patched robot suit with a bubble
helmet among LED screen-face robots (emoji expressions swap on black
faces). Beats: found/taken-in flashback, school/home camouflage failures,
teal friend's LOOK chest-plate confrontation, LIVE broadcast insert
("THE LAST HUMAN") with surveillance timecode overlays, SECURITY figure,
mother robot covers for him, golden key close-up, helmet cliffhanger +
FOLLOW FOR PART TWO end card. Devices: broadcast bug + timecode overlays
(hud family), LED-face expression states (face-decal family), chest-plate
text. No watermark.

## DJ. Wet-legs over-engineering ladder — @philosophymeme0 `2128646545025179889` (2026-12-08, backlog)

720×1280, 59.7 s. Caption-driven gag ladder in constant rain: yellow
raincoat lengthens to shoes → wraps ankles → electric wheels at the hem →
clear dome pod → engine → full yellow car → stretched office transport
with coffee bar and moving walkway. Punchline: "solved wet legs" by never
walking. Yellow colour continuity carries every morph. Devices: escalation
prop-morph across cuts, colour-continuity motif. VRChat-style render,
out of lane; structure noted only. No watermark.

## DK. Midnight playground horror — @styxscales `2129260762761965755` (2026-12-08, backlog)

720×1280, 158.1 s. The post text advertises an agent pipeline, but the video
itself is a narrated Roblox horror story: daytime town, mailman/church
beats, night backyard encounter with a looming white-haired man, playground
at 11:40 (caption + clock tower), midnight climax — black twisted
tentacle-legs wrapping the blonde boy under the shelter, final scream
close-up. Devices: clock-caption time pressure ("11:40" as a beat stamp),
top-down pavement scatter shots. Filed as story; pipeline claims in the
post text are not in the video. No watermark.

## DL. Phone-hiding IQ sketch — @agbap_s `2128285587648004273` (2026-12-08, residue)

1080×1920, 22.8 s. Night-bedroom loop gag: girl repeatedly sneaks in/out
hiding her phone while the boy feigns sleep; top-left IQ HUD escalates
−482 (red) → −159 → +267 (green) → +9126 (gold) per successful hide.
Device: escalating score HUD with colour tiers (hud family; cf. §DE
counters). Watermark @1G3IPS bottom.

## DM. Shader-PVR Dreamcast tech demo — @jiltedvalkyrie `2125819675569279427` (2026-12-08, residue)

1024×768, 157.5 s. Jules Valentine's Shader-PVR library captured on real
Dreamcast hardware: ray-traced AO (AO OFF/BAKED/LIGHTMAP split), anisotropy
approximation, perspective-correct shadow mapping, depth fade halo,
real-time planar reflections (night driving segment). Retro-tech context
for our planar pass; no story content. Credit watermark in-frame.

## DN. Fruit-school bullying serial (parts 3–5) — @clipcraft7 `2125915507870048641` (2026-12-08, residue)

720×720, 246.9 s. AI Pixar-style anthropomorphic fruit school drama:
peach/apple/white-haired girls in uniform; a mottled peeling-skin condition
transfers girl to girl (knife/flake motif, bathroom mirror beats), parents
intervene, schoolyard crowd films the shaming; ends mid-cycle (white girl
hiding in a stall). Serialized middle segment, no resolution in-frame.
Watermark @fruitpop021. Out-of-lane AI serial; cyclical-contagion structure
noted only.

## DO. Mogger at the Christmas market — @memesps2 `2128455816802148837` (2026-12-08, residue)

720×720, 83.6 s. Deliberate PS2-aesthetic AI sketch: chiseled "Damien"
deadpans German Christmas-market rules ("Mm.") — bratwurst bread-as-handle,
Reibekuchen mit Apfelmus, Glühwein €4 + €3 Pfand mug (22 years of mugs),
gingerbread heart "Für die beste Oma der Welt" — ends on sunglasses
DM-"PS2" CTA card. Device: deadpan one-word-answer explainer dialogue over
reaction close-ups. No watermark.

## DP. Auto-grasp finger demos (Blender) — @blazeaddons `2127117657723793620`, @vtuberkaibou `2127749563888865450` (2026-12-08, residue)

1920×1080, 29.8 s + 800×450, 11.5 s. AutoPose 2.5 and an unnamed Blender
grasp addon pose individual fingers to object shape: elongated banana →
wrap along curvature; cone → apex pinch; sphere → cup with thumb
opposition; flat palm contact on a table. Wireframe bounding boxes visible
around target props. Independent confirmation of our analytic cone-grasp
class (toon_grasp): per-shape curl amounts, no interpenetration, close-up
proof framing. No readable UI text. Filed as technique reference.

## DQ. Tiny TTS landscape — @ericbezzam `2122998361447976989`, @dunlichan `2123125233578361156` (2026-12-08, residue)

1920×1080 comparison + demo. Open TTS Leaderboard
(hf.co/spaces/hf-audio/open_tts_leaderboard), same-sentence smallest-first
listening: PiVo-1.4M (1.4M, WER 0.77, CPU TTFA 6.3 ms), sanoTTS-heart (2.3M,
9.8 ms), phonon-31m-en (41M, WER 0.73, UTMOS 4.45, 28.4 ms), Paradee-8M-v1.3
(best WER 0.69), Inflect-Mini-v3 (best UTMOS 4.49), tiny-voca M2 (4.5M, WER
0.73, UTMOS 4.34, 387 ms — our evaluated candidate sits mid-pack), ZONOS3-
Mini 800M baseline. SmollerTTS: 2.81M params / 11.34 MB weights, browser-CPU
inference demo. Next TTS candidates if the listen verdict reopens the
choice: PiVo-1.4M (speed) and phonon-31m-en (quality).

## DR. Bad prompt vs good prompt (Astra 6.2) — @0xCodder `2128922991576986012` (2026-12-08, residue)

1080×1156, 22.0 s. Split-screen iteration proof: left column polished Sonic
(clay→paint sculpt steps labeled: block in volumes, shape muzzle, taper
quills, paint face/body), right column the rough-prompt twin — same poses,
grey clay then lanky off-model run cycle vs chunky correct final run.
Process-comparison format only. No watermark beyond tool header.

## DS. Code-built viral Roblox (meta-tutorial) — @tryahdd `2128888374899396954` (2026-12-08, residue)

640×360, 884.7 s. Screen-recorded case study of generating Roblox Shorts
entirely by code (2231 frames built by code): identical animation scored
25× fewer likes with different packaging; v4 pivot "built around places,
not shots"; Claude critique loop fixing shocked-face spam, people flicker,
blur, 50 hidden scripts; two measured story tests (burger town, eliminate-
the-alien); lessons codified as ~75 solved problems with measured
hits/flops. Process intel only — validates the places-first code-built
pipeline; tutorial content itself not adopted.

## DT. Reflex motion-synthesis ragdoll — @botan_cr `2127262560219217929` (2026-12-08, residue)

1280×720, 101.6 s. Unity demo of the Reflex dynamic motion-synthesis
system (branded floor/blocks): procedural walk/run, injured hunched
locomotion with blood, fall/ragdoll prone+supine, balance captions
("BALANCE ON LOW FRICTION MATERIALS"), holding objects, adaptation to
uneven surfaces/stairs with carried box. Reference for gait-state
labelling; our planted-foot solver covers the flat-ground subset.

## DU. Penguin star vignette — @chetaslua `2127470136512954771` (2026-12-08, residue)

1920×804, 21.3 s. CGI mood piece: fluffy penguin chick in snow discovers a
glowing orange star (dynamic warm point light on runner), snow particles,
aurora finale wide. Technique reference only (fur/particles/emissive
lighting); no text, no UI.

## DV. Tech shorts batch — @fe_yukichi, @stefan_3d_ai, @vfxapprentice, @averyrunsai (2026-12-08, residue)

- fe_yukichi `2122489950981779504` (658×946, 12.9 s): Blender viewport
  turnaround of a chibi anime girl with bunny-ear headband (checker-sleeve
  hoodie dress, "WHOP" chest logo) — six poses, eyes open/closed flip. Not
  an animal rabbit despite the post text.
- stefan_3d_ai `2125493150517268588` (1920×1080, 24.5 s): image-to-sculpt v3
  proof sheet — snarling wolf head rebuilt in 8 stages against the 2D
  reference with op counters (op 0 → 25961/32139 brush strokes; the 32,139
  is operations, not bones). Clay-ball block-in to painted final.
- vfxapprentice `2126014782830412001` (1920×1080, 35.4 s): real-time VFX
  timing breakdown — spell intensity driven by curve-editor envelopes
  (Anticipation rise → spike → plateau → cool-off fall), timeline phase
  bars, telestration ovals. Reference for our puff/flame envelope curves.
- averyrunsai `2129156903276089487` (1920×1080, 13.7 s): voxel teaser clip
  titled AURA (black horned villain defeats white cube hero; red hero
  arrives — "Dad / Myself!") — narrative trailer, not the oversaturation
  essay its post text describes.

## DW. Metadata-classified tech residue (post-text filed) — 2026-12-08

Five items classified from post text + dimensions without frame perception
(short tech demos; none is story backlog):

- okapi_fukugyo `2122626196949311747` (1080\u00d71350, 20 s): list of 20 GitHub
  repos to make Claude a pro motion studio (Japanese post).
- assetlove `2124462395162869861` (1920\u00d71080, 22.5 s): Unity culling
  performance sale clip (Japanese).
- johannes_fetz `2127177978006118718` (320\u00d7240, metadata dur 0): Jo
  Engine v2026.8 Sega Saturn release announcement.
- happy_modeling `2127394990913630613` (680\u00d7414, metadata dur 0): Blender
  SurfaceFlow addon clip (snap mesh to surface).
- saccc_c `2128368640344924161` (1920\u00d71080, 13 s): code-to-video /
  "Vibe Video" post (Chinese).

With DV, the X-link intake ledger is fully drained (0 remaining at that point).
Four further word-per-frame Roblox links were fetched and filed after that
(§CW justblox12 bakery fire, §CX walled village, §CY clock town, §CZ Mark 0
suit exam), so the live backlog is those four less any pending sheet work.

## CW. Roblox word-per-frame: bakery fire + step counter (justblox12 `2127969075569848457`, 127.985 s) — 2026-12-08

32-frame sheet, 6x6. Suburban day -> bakery -> a fire left/dropped ->
down into a dark realm -> yellow circular step counter 11 -> 5 -> 3 ->
0 -> escape back to daylight. Rule shown, never texted: don't leave/drop
the object at the bakery. Devices: rule-breaking portal (day to dark
realm, hanging roots, purple floor mushrooms), counter as HUD ring
decrement, matched day/dusk/escape bookends. Subtitles: one word per
frame (lyric-style), no watermark.

## CX. Roblox word-per-frame: walled village + floating platform (robloxstories `2127859650175336536`, 93.112 s) — 2026-12-08

23-frame sheet, 6x4. Village behind a huge brown perimeter wall,
sprint to the tower base, crowd joins, then a bird's-eye re-establish of
a floating green circular platform in the sky. One word per frame
(whole/all/off/other's/inside/pass/cake/they/ahead/life/past/way/turning/
top/mountain/run/it/stop/the/there/loud/yesterday/hundred). Devices:
perimeter-wall establish (three-shot: aerial -> low -> angle), crowd
run-in build, aerial bookend. No watermark.

## CY. Roblox word-per-frame: clock town + envelope (robloxstories `2128573232357810350`, 105.999 s) — 2026-12-08

26-frame sheet, 6x4(5). Cozy fantasy town: sun/moon arches, clock tower,
statue, bakery; then the blue-haired boy (blue hoodie) alone on a bench,
in a chair, by pillars, in his room; then the father (plaid flannel,
glasses) at a dining table with papers, handing him an envelope.
Subtitles run the poem: "only of awake and who've day / on is minutes
That's flat in / every night gone year was sun / room beside born was
Every kindergarten / envelope every". Devices: clock-tower night
lighting, interior-to-outside lighting contrast, hands-only handover
insert (father's hands -> boy's hands on the envelope). No watermark.

## CZ. Roblox word-per-frame: Mark 0 elemental suit exam (robloxstories `2128600159789425017`, 175.868 s) — 2026-12-08

35+ frame sheet, 6x6. Summit Valley High "FINAL SUIT EXAM TODAY":
rules poster (scan ONE element, ONE element per suit, no flying
indoors), cafeteria upgrade tables, fire/water/earth suits, Earth suit
flexes near weights -> mountain collapse -> buried hero with drained
suit -> GRANDPA_LOG_001 flashback -> all four elements unlock ->
purple-and-gold cosmic suit -> boulders levitated -> group shot ->
space, holding a green planet. HUD: "MARK 0 // SYSTEMS ONLINE // PWR
100%", "UPGRADE SUCCESSFUL", corner reticles. Subtitles run a 36-word
lyric (except/school/i/final/allowed/couldn't...). Devices: suit-upgrade
HUD panels and element icons, collapse-as-scale-gag panorama, log-archive
insert, final space float. No watermark.

## DA. NeDO demo reel (the source the user linked to implement) — @0xnglif `2129962111535313288` — 2026-12-08

41-frame sheet (8 rows, 6/5/5/5/5/5/5/5), the full NeDO feature matrix in one
cut, with the training-cost banner and per-row claim banners. This is the
linked source for the §AZ implementation; it is the more complete of the two
NeDO videos (the §AZ announcement `2129458926328639587` is a 96 s cut; this
one is the feature-reel version). Banners per row:

- Training: `15 garments + 56 motions`, `48 min on one RTX 4090`, `Avg. 21k
  vertices/garment`, `Trained on garments. Tested on physics it never saw`.
- F10-12 multi-layer garment: `Generalizes to a multi-layer garment` (robot
  arm folding a blue cloth on a platform — `Training set does not include
  contact from robot`).
- F14-17 plasticity: beige sheet crumples to a ball and KEEPS the shape; blue
  cushion squished under a plate — `No plasticity energy in training at all`.
- F18-26 tearing/fracture: metallic sphere drops through a high-tension orange
  sheet and rips it; garment splits into hanging panels; glass mug shatters
  into dozens of shards — `No topology change in training at all`.
- F27-31 fluid + volumetric: water splash with surface-tension droplets; pink
  fuzzy volumetric ball squishes volumetrically — `No volumetric bodies in
  training at all; triangle meshes only`.
- F32-36 stitching: rainbow multi-layer ruffled dress runs — `No stitching
  energy in training at all`; then a magenta ribbon twists into an hourglass,
  a spiky mesh deforms, `▶ Slow Motion`.
- F38-41: Utah teapot wiggles/bounces (slow motion); `NeDO: Neural Deformable
  Optimizer` evaluation shot.

Devices if rebuilding: the teapot + fluid + glass-shatter + volumetric-ball are
the four demos with no garment equivalent — they are the F17 tet body
(`wu_tet`, 24.5K-tet props) for the teapot/volumetric ball, the shatter path
(`shatter_on`) for the mug, and the fluid is the one with no wu_cloth equivalent
(needs a particle/sphere-solver, out of the cloth scope). Slow-motion is the
frame-step/duration lever already in the renderer. No watermark.

## O. Known gate state (2026-12-07)

- `subject_gate` FIXED this sweep (was RED on the voice-regen tree): why shot 10
  solver 0.94 vs frame 0.69. Root cause was frame quantization, not camera
  derivation: the probe sampled exact u=0/0.5/1 while the loop's first drawn
  frame of the shot lands at u≈0.0156 (shot start at a fractional frame time),
  where the stand post crosses the actor. rf_worst now samples first/middle/
  last FRAME times at the film fps (rq.fps carried from the stage), matching
  cut_plan. Worst gap 0.250 → 0.010 (why), 0.040 all films. Lesson sequestered
  in cpu-renderer-engineering/references/measurement-instruments.md.
- `blocking_gate` FIXED this sweep: flash frame hardcoded at 93 broke when
  voice regen moved shot boundaries (93 became shot 0's last frame, mean 90
  vs want >250). The gate now derives shot 1's first frame from WU_SHOT_PLAN.
- `street_gate` FIXED this sweep: (1) bus counts failed (3569 px painted,
  676 repaint) because toon_camera places the bus unconditionally from
  sh->bus_x and the props probe left it 0.0 — the coach stood at x=0 behind
  the subject. Probe now sets (-6.50,-7.50) explicitly: 41976 px painted,
  26246 repainted, flank with window row visible. (2) Split-vs-unsplit byte
  identity flipped on 5 frames by FP contraction across TU boundaries
  (measured 2-229 strong px, 0 on beacons); comparisons now use a documented
  <=1000 strong-px tolerance (a real break differs by tens of thousands).
- `framing_gate` FIXED this sweep (was RED on HEAD): two stacked defects.
  (1) The gate counted inserts with grep `-1.000f },` but the emitter writes
  `-1.000f ,` — 6 inserts miscounted as silent shots (41 planned, 35 measured).
  (2) The WU_GUARD_FIXED control had gone vacuous: it cleared have_ask, so with
  the generator's analytic placement accurate, nothing re-aimed and the control
  passed with the defect "restored". The control now forces frac=0.62 with
  have_ask=1 so the measurement loop re-aims every asked shot at the guard size.
  Gate PASS (35 measured, 0 outside tolerance; control fails as required).
- `subject_gate` FIXED this sweep (PASS scoped per film: film2 35 checked,
  why 17, film10 42, toon 3 + 19 two-shot skips; 0 disagree everywhere).
  Three probe/loop divergences fixed in toon_solve.c's rf_measure: (1) yaw
  policy (loop keeps world yaw; probe turned bodies to lens unconditionally —
  film2 shot 6: 0.50 vs 0.32); (2) descent+aim correction and walk-pose/gait
  treatment replicated from solve_camera/toon_stage; (3) camera travel —
  toon_stage dollies cam+look by the walk vector*u after toon_shot_cam, the
  probe never did (why shot 13 at u=1: eyes 2.1 m apart, masks 17605 vs
  9548 px). Gate also parses SUBJECT NOT IN FRAME as a 0.0 reading, skips
  insert shots (no solver line by design), and parses the two-shot solver
  skip (printed unconditionally now; was hidden behind WU_RF_DEBUG).
  The ayaw1 head-turn interpolation is now also carried in rq and applied
  at each probe sample's u (hold 0.34, smoothstep over 0.30, as in stage).
- `vis_gate` FIXED this sweep (PASS scoped on all four films):
  descent, aim and ladder targeted the actor's STATIC start mark (sh->ax)
  while the camera travelled with his walk, so at u=1 the lens aimed behind
  him (why shot 4 frame 340: 0.21; shot 5 frame 392: SUBJECT NOT IN FRAME).
  All three now target the current lerped position (loop + probe mirrors).
  toon shot 17 was a genuine staging defect on top: w5's 0.80 close-up plus
  the split push cropped JR to the left edge (0.18 at all samples, heads out
  of frame); generator frac now 0.50 (header values hand-matched; voice cache
  empty so no regen). det/regress PASS (twobit frames unchanged).
- Fixed this sweep (all verified by their own gates): `pedantic` (const
  cam_view/cam_project + an include comment whose embedded `*/` ended it early),
  `headers` (wu_film_local.h missing `#include "wu_film.h"`), `include_check`
  (4 unused includes), `lua_gate`/`film_sky_gate` (toon_grasp.c missing from
  LUA_HOST_C link), `script_gate` (parody_script.h in another host's syntax +
  stale checker binary with no rebuild dependency).

## O2. Gate state 2026-12-08 (second-to-last sweep; check23 re-run pending)

- F17 volumetric tet body landed: `src/wu_tet.{h,c}` (Stable Neo-Hookean
  C_H/C_D constraint pair, XPBD, ground truncation interleaved, Kuhn
  6-tet lattice, mass lumping) + `wu_tests_tet` (settle-without-tunneling,
  volume ratio 0.989, stiff>soft height, squash bulge 1.032 vs 0.707 rest,
  inversion recovery 0.999) + `tet_probe` (vision: solid settled cube,
  160 boundary quads) + `tet_gate` in the check list. Suite 634/0.
- `dupcheck` (near-duplicate scanner, separate from dupscan) RED once:
  my own tet_height ~ tet_min_y (Jaccard 0.93). Fixed by merging into one
  `tet_yrange` helper, not allowlisted. `bin/dupcheck` verified rc=0,
  "0 finding(s)". Note: there is no `dupcheck` make target -- the gate
  name in the check list is `dupscan`; `make dupcheck` exits 2 with
  "No rule to make target", which is what made the first re-run look
  red. Do not re-litigate that.
- check22 (post-tet tree): 61 PASS / 1 FAIL (dupcheck), real 60m41s.
- check23 was killed by a foreground 600 s cap mid-run (pose_gate, 22 PASS) — the
  wrapper, not a gate failure; relaunched as check24.
- check24: **CHECK_RC=0, 62 PASS, real 33m42s** on the tet tree (post baseline
  re-bless). Full green, published 1d65651.
- Speed: re-measure before cutting -- bloom is already quarter-res
  (wu_post.c:112), so the old "bloom dominates post" reading is stale.
  Set phase rebuilds ~324 ground quads + room/props per frame; see
  docs/research/SPEED_NEXT.md lever 3.

## O2b. Gate state 2026-12-08 (current tree, after F17 verification)

- F17 gradients verified against the independent NeDO-Web-Sim reference
  (`energyRef.ts::evalTetStableNeoHookean`): C_H/C_D agree to 4e-7, the three
  dC_H columns to 5e-8, at rest F = I (J 0.9999998, C_D sqrt(3)), and one
  XPBD projection along dC_D reduces C_D 2.195405 -> 0.497157. Raw dC_D
  column equality is NOT claimed (my first JS pass disagreed by 0.05 from a
  flat-array layout); the direction check is what is gated.
- Scale benchmark `tools/tet_scale.c` + `tet_scale_gate`: 24,576 tets x 15
  it = 28.7 ms/step, 12.8M tet-iters/s, volume 0.9890, miny 0.0000 (settled,
  no tunneling); 3,072 tets = 3.59 ms. NeDO-strix's 6K-tets/15-it = 1.722 ms
  is a GPU number; the CPU body is prop-scale realtime, not garment scale.
  Found and documented: `damping` is a velocity multiplier -- 0.0f zeroes
  momentum (body fell 0.034 m in 1 s instead of free fall); callers pass 1.0.
- `tools/tet_grad_probe.c` (research tool) + `docs/research/NEDO_PORTS.md`
  (nedo-strix benchmarks and NeDO-Web-Sim .nedw/checkpoint provenance).
- **Fracture + vertex splitting (2026-12-09)**: brittle max-principal-strain
  fracture (tensile-only -- rotation/compression never break), sticky broken
  tets, and `tet_fracture_remesh` (crack vertices duplicated per connected
  component so fragments separate). Irregular/shared-vertex split proven in
  `wu_tests_tet` (125 -> 367 pts, 32 marked stay broken, finite); clean
  full-plane cut proven in `tools/tet_fracture_probe.c` + `tet_fracture_gate`
  (216/1296 broken, 432 -> 384 quads, maxygap 0.5, and an image check: a
  contiguous fractured-vs-intact difference band = the gap, same body elsewhere).
  Naming pass: every fracture parameter and the structural tet constants
  (TET_VERTS/TET_DIM) named; baseline re-blessed wu_tet.c 40->45,
  wu_tests_tet.c 60->74, new tools/tet_fracture_probe.c 51.
- Speed, measured not assumed: ~2-3 fps at 540x960 (10 frames 0-9 in 4.92 s,
  200-209 in 3.13 s). The 162 ms profile was a warm run; the WU_PROF build is
  itself slower. `docs/research/SPEED_STATE.md` has the run conditions.
- check24 (pre-tet_scale tree): 62 PASS, rc=0, real 33m42s. check25 is the
  full check on the current tree including the new targets/baseline; its
  verdict replaces the check24 line when it lands.
- check22 (61 PASS / dupcheck FAIL) and check23 (killed at pose_gate, 44 PASS)
  were runs overlapped with in-flight edits -- the dupcheck one predates the
  tet_yrange merge. Neither is a current-tree result.

- §AZ status verified by reading the tests, not by inference: shattering
  (`shatter_on`/`shatter_strain`, rigid fragments, rigidity err < 0.001,
  falls to y < -3), stitching (`cloth_stitch`, 4 seams, worst seam 0.2 =
  rest, lower sheet below upper), multi-layer contact (`hi.contact = &lo`,
  rests at contact_thick 0.06, min dist 0.045 vs freefall through),
  random-init (scrambled sheet recovers, max strain < 0.35 gate after 300
  steps). All four are in `wu_tests_cloth_3.c` and the suite is green, so
  the "four queued builds unbuilt" note in the previous checkpoint was
  stale -- nothing in §AZ is unbuilt. Corrected in the table.
- Precision fix applied 2026-12-08: the robustness row now carries the
  measured print (max strain 0.000 at 3-dp; gate < 0.35) instead of the
  unsupported < 0.0005. The NeDO randomized-init recovery capability is
  confirmed on the primary project page (zhoujingyu.com/nedo).

## 2026-12-11 fast-math audit (SH4ZAM / Falco shz_memcpy post)

Full record: `docs/FAST_MATH.md`. Headlines, measured on this box:
- SH4ZAM's SW back-end on x86_64 is plain C (`1.0f/sqrtf`, `memcpy`) — importing it
  buys nothing here; its SH4 back-end does not compile off SH4. glibc memcpy measured
  at the dispatch endpoint (30 GB/s @128 B, 90 GB/s @2160 B rows); prefetch-chunked
  copies within noise. No memcpy replacement, no vendored routines (upstream forbids
  cherry-picking; whole-library only, and it would fail pedantic/size gates).
- Shipped instead, in wu3d's idiom: `src/wu_fastmath.h` single-sources
  wu_rsqrt/wu_rcp (were buried in wu_raster.h while vnorm paid sqrt+div) + `vnorm_fast`;
  spec-block `1.0f/dist` divss deleted for the already-computed `inv`; sky sun-length
  computed once; bench mallocs NULL-checked. Suite 652/0 (+3 gates), regress exact.
- ASan+UBSan found test-harness mesh leaks (wu_tests_y4m_7_b) and the mesh block
  freelist reading as leaked at exit; fixed with mesh_free calls + an atexit pool
  drain in wu_mesh.c (atomic registration — first growth can race band threads).
- Still open from this audit: vnorm's silent zero-vector -> +Y fallback (contract kept
  deliberately, gate added; a counter is the follow-up); 58 never-called + 164
  tests-only functions on the dead_modules census; README/ORIENTATION stale counts
  corrected to the binary's tally.
- Disk: work-tree root purged of regenerable junk (51 MB file named `--help`, `-o`,
  toon.y4m, probe PPMs) and ~2.2 GB of gate/scratch renders from /opt/data/cache.
  /opt/data 19G -> 17G used of 25G. Remaining bulk is toolchains/state by design.
