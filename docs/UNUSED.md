# Modules the product never calls

**15 of 50 modules have no production consumer** — computed, not eyeballed:

```sh
python3 tools/usage_audit.py          # 353 public functions: 142 production, 167 tests-only, 44 never called
python3 tools/dead_modules.py         # gates the module list against docs/dead_modules.baseline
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
| `wu_depth` | 6 | reversed-Z, depth precision, cube UV, POM | **this row used to claim "planar reflection" and it does not contain one** — the header is depth maths and parallax occlusion. Reflection would have to be written, not wired |
| `wu_cloth` | 5 | cloth sim | a hanging panel would give the shot motion; not wired |
| `wu_vis` | 9 | order-independent transparency | nothing is translucent except additive dust, which needs no sorting |
| ~~`wu_skin`~~ | 14 | LBS/DQS skinning, auto-rig | **RESOLVED** — `tools/film_cast.c` auto-rigs a six-box body (15 joints, one root), weights it by bone distance and skins it with `skin_lbs` every frame. It left the dormant list when it gained a production consumer, which is what `dead_modules` enforces |
| `wu_anim` | 6 | clips, playback, events | no skeleton to pose |
| `wu_ik` | 3 | two-bone IK | no characters |
| `wu_nav` | 4 | navmesh paths | nothing moves under its own direction |
| `wu_sim` | 4 | boids, springs, integration | `wu_cartoon`'s spring is the one that got wired |
| `wu_grab` | 6 | grab/snap placement | a level-editing helper; needs a glass object it can refract |
| `wu_sheet` | 9 | contact sheets, drawn layers | captions are baked into the frame, not composited from sheets |
| `wu_layout` | 3 | panel/board layout | a document tool, not a render path |
| `wu_denoise` | 2 | spatial/temporal denoise | the render is analytic, not sampled — no noise to remove until path-traced GI exists |
| `wu_proc` | 3 | procedural noise/tiling | the film's set is hand-built; textures are baked |
| `wu_scatter` | 2 | instanced scatter | no scatter pass |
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
