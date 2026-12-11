# Modules the product never calls

**11 of 52 modules have no production consumer** — computed, not eyeballed (fresh run 2026-12-11):

```sh
bin/usage_audit                       # 454 public functions: 232 production, 165 tests-only, 57 never called
bin/usage_audit --gate                # gates the module list against docs/dead_modules.baseline
```

This list exists because of `wu_lut`: a complete, gated 3D LUT stage the film never invoked. That is a different defect
from missing code, and worse, because **no test fails when a finished component is simply not wired up**. An agent reading
the header sees a function that exists; nothing shows it the absence of callers.

`tools/dead_modules.py` fails if the set **grows** (new dead code) or **shrinks** (a stale exemption — a baseline that
only checks one way rots into a museum). Both directions are exercised as negative controls.

The module-level count treats every `.c` that is not a test and not the module's own file as production. Counting
`tools/` as production matters — leaving it out once reported the whole of `wu_post` and `wu_y4m` as unused, which is a
scope error that reads exactly like a finding.

## Dormant, with reasons

| module | API | what it would add | why it is dormant |
|---|---|---|---|
| `wu_brdf` | 9 | refraction, absorption, coat/sheen/hair terms | the three hot terms (GGX alpha2/D-pre, Schlick fresnel) moved into `wu_brdf.h` as header-inline for `shade_pixel` (round 16) -- the audit counts extern symbols, so the module reads dead while its header carries production shading; the remaining `.c` externs (refract, beer-lambert, clearcoat, sheen, hair) are tests-only |
| `wu_depth` | 6 | reversed-Z, depth precision, cube UV, POM | **this row used to claim "planar reflection" and it does not contain one** — the header is depth maths and parallax occlusion. Reflection would have to be written, not wired |
| ~~`wu_cloth`~~ | 5 | cloth sim (verlet, pinned constraints) | **RESOLVED** — env-staged banner in `tools/toon_props.c` (`WU_CLOTH_TEST`): pinned-top grid on two poles beside the lead, fixed 1/60 catch-up stepping from absolute film time (single-frame == in-sequence state), gust wind. `cloth_gate` verifies draw + sway + twin-render determinism. Left the dormant list when it gained a production consumer. |
| `wu_vis` | 9 | order-independent transparency | nothing is translucent except additive dust, which needs no sorting |
| ~~`wu_skin`~~ | 14 | LBS/DQS skinning, auto-rig | **RESOLVED** — `tools/film_cast.c` auto-rigs a six-box body (15 joints, one root), weights it by bone distance and skins it with `skin_lbs` every frame. It left the dormant list when it gained a production consumer, which is what `dead_modules` enforces |
| ~~`wu_anim`~~ | 6 | clips, playback, events | **RESOLVED (item 18)** — `tools/film_gait.c` keys the walk as a `Clip` (four channels, 1.2 s, looping) and samples it by absolute time; `wu_anim`'s `MAX_CH` of 4 is why the gait is one leg's curve plus the arm, with the second leg half a cycle out of phase |
| ~~`wu_ik`~~ | 3 | two-bone IK | **RESOLVED (item 18)** — `cast_leg_ik` places each ankle and solves the knee with `ik2` in the sagittal plane; the planted foot moves **0.0 mm** over its stance, against **347.4 mm** for the knee-locked control |
| `wu_nav` | 4 | navmesh paths | nothing moves under its own direction |
| `wu_sim` | 4 | boids, springs, integration | `wu_cartoon`'s spring is the one that got wired |
| `wu_grab` | 6 | grab/snap placement | a level-editing helper; needs a glass object it can refract |
| `wu_mix` | 10 | 8-track mixer voice/music/world/ambience with solo/mute/VU | film sums stems in `wu_film` with per-shot mix_db + loudness; track routing never wired |
| `wu_sheet` | 9 | contact sheets, drawn layers | captions are baked into the frame, not composited from sheets |
| ~~`wu_layout`~~ | 3 | panel/board layout | **left the list**: `arrange()` now has a production call site (measured; the baseline was stale) |
| `wu_denoise` | 2 | spatial/temporal denoise | the render is analytic, not sampled — no noise to remove until path-traced GI exists |
| `wu_proc` | 3 | procedural noise/tiling | the film's set is hand-built; textures are baked |
| ~~`wu_scatter`~~ | 2 | instanced scatter | **left the list**: `scatter_poisson` now places the woods treeline band (film_sets_woods.c, seeded world positions with keep-out clearing) — measured in frame |
| `wu_check` | 1 | assertion macro | reached through `CHECK` in test units; no production caller by design |

## Resolved, kept for reference

`wu_particles` (`--dust=`), `wu_cartoon` (`--boil=`), `wu_exr` (`--exr=`), **`wu_brdf`** (`--spec=`/`--rough=`, step 0120) —
each moved from this list by giving it something to do, which is the only wiring that counts.

## What this says

The engine is broad and the film uses a narrow slice of it. The remaining wiring work is content work: a module is not
"wired" when a call exists, it is wired when the call has something to say.

## Corrections
The previous version of this file claimed "24 of 54 modules" and "46 declared and never called" without recording how
either number was produced. The computed figures are **15 of 50** and **44**. A headline number nobody can reproduce is
worse than no number: it invites quoting, and I quoted it.
