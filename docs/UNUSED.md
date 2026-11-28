# Modules the product never calls

**24 of 54 modules have no production consumer.** They are implemented, they are gated by the test suite, and nothing
in the shipped path — `wu_main.c`, `tools/film_cut.c` or any other tool — ever calls them.

This list exists because of `wu_lut`: a complete, gated 3D LUT stage that the film never invoked. That is a different
defect from missing code, and worse, because **no test fails when a finished component is simply not wired up**.

Regenerate with:

```sh
python3 tools/usage_audit.py          # per-function, with the tests-only and never-called lists
```

The module-level version used below counts calls from every `.c` that is not a test and not the module's own file.
Counting `tools/` as production matters — leaving it out once reported the whole of `wu_post` and `wu_y4m` as unused,
which is a scope error that reads exactly like a finding.

## Wired now, for reference

`wu_aa`, `wu_audio`, `wu_camera`, `wu_cut`, `wu_dsp`, `wu_film`, `wu_frame`, `wu_glow`, `wu_grade`, `wu_light`, `wu_lut`,
`wu_mesh`, `wu_post`, `wu_raster`, `wu_render`, `wu_scene`, `wu_shade`, `wu_shadow`, `wu_space`, `wu_tex`, `wu_text`,
`wu_y4m`, plus the data-only `wu_font_anton`, and the infrastructure `wu_math`, `wu_num`, `wu_check`, `wu_shadow_map`.

## No production consumer

| module | API | what it would add to a film | why it is not wired |
|---|---|---|---|
| `wu_particles` | 6 | dust, snow, embers in a light beam | **now used**: `film_cut --dust=<cap>` runs a room-dust pass (and the module gained a spawn volume to make it possible) |
| `wu_cartoon` | 6 | **boil, squash/stretch, ease, hold** — the Stellan hand-drawn read | **now used**: `film_cut --boil=` drives `boil_offset` as a camera jitter |
| `wu_vis` | 9 | order-independent transparency | the film has no transparent geometry |
| `wu_skin` | 14 | LBS/DQS skinning, auto-rig | no characters yet |
| `wu_brdf` | 8 | hair, sheen, clearcoat, subsurface lobes | the shader is flat-lit; the film has no materials that need them |
| `wu_sheet` | 9 | contact sheets, drawn layers | a review tool, not a render path |
| `wu_depth` | 6 | planar reflection, POM, displaced depth | nothing in the film is reflective |
| `wu_logic` | 9 | state machines, timers, rules | scenes are static; no interactive layer |
| `wu_anim` | 6 | clips, playback, events | the film cuts between static scenes |
| `wu_cloth` | 5 | cloth sim | no cloth in the film |
| `wu_sim` | 4 | boids, springs, integration | unused; `wu_cartoon`'s spring is the one wired |
| `wu_nav` | 4 | navmesh paths | no agents |
| `wu_ik` | 3 | two-bone IK | no characters |
| `wu_grab` | 6 | grab/snap placement | a level-editing helper |
| `wu_exr` | 4 | multi-pass EXR out (beauty + Z + normals) | **now used**: `film_cut --exr=<frame>` exports beauty + Z + normals |
| `wu_scatter` | 2 | instanced scatter | no scatter pass |
| `wu_proc` | 3 | procedural noise/tiling | textures are baked |
| `wu_denoise` | 2 | spatial/temporal denoise | the film relies on AA and grain |
| `wu_layout` | 3 | panel/board layout | a document tool, not a render path |

## What this says

The engine is broad and the film uses a narrow slice of it. Two consequences worth acting on, in order:

1. ~~**`wu_exr` is the cheapest real win.**~~ **Done**, and it paid for itself immediately: wiring the export exposed a
   G-buffer defect that no test could see (see `docs/STEPLOG.md`, step 0102).
2. **`wu_particles` is the most visible win.** One dust pass in the light beam changes how a shot reads more than any
   other unused module, and the film's establishing shot is an empty room — literally the shot that needs dust.

Both are content changes as much as code changes: wiring a module properly means giving it something to do, which costs
render time on a box with about one effective core.
