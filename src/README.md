# src/ — the engine, one module per file

The engine used to be a single 2,774-line `wu3d.c`. It is now 18 modules. Every module has exactly one
header, and a header declares only that module's types and the functions it exports — no god header, no
module reaching into another module's internals.

| module | owns | notes |
|---|---|---|
| `wu_math.h` | `V3`, `M4`, `v3/vadd/…`, `to8`, `PI`, `TAU` | header-only, `static inline`, no TU |
| `wu_check.h` | the `CHECK` macro, `g_pass`/`g_fail` | header-only, counters defined in `wu_tests.c` |
| `wu_mesh` | `Quad`, `Mesh`, `mesh_*`, `quad_make`, `mk_box/sphere/capsule/cone/torus/lathe` | primitives |
| `wu_scene` | `Node`, `Scene`, `node_new/add/detach/update/free/find`, `scene_update` | scene graph |
| `wu_layout` | `measure`, `arrange`, `Panel`, `Desired` | the `.WET` measure/arrange model |
| `wu_anim` | `Channel`, `Clip`, `Animator`, `clip_*`, `anim_*` | keyframe sampling, events |
| `wu_cartoon` | `ease`, `hold_time`, `squash_stretch`, `spring_step`, `ik2`, `boil_offset` | the on-twos vocabulary |
| `wu_logic` | `Rule`, `Timer`, `Engine`, `StateMachine`, `eng_*`, `sm_transition` | game rules and the fixed-step tick |
| `wu_camera` | `Cam`, `cam_make/view/project`, `clip_near_poly` | projection + near-plane clipper |
| `wu_shadow_map` | `ShadowMap` | the shadow pass's own state — light matrix, depth map, PCF — so `Frame` doesn't carry it |
| `wu_frame` | `Frame`, `frame_alloc/release/clear`, `band_y0/band_y1` | the pixel contract: colour, depth, size, band, lights |
| `wu_shade` | `shade_pixel`, `shadow_at`, `shade_pass`, the `exp` LUT | lighting, one evaluation per pixel |
| `wu_raster` | `shade_tri_x`, `shade_tri`, `raster_tri` | perspective-correct raster, G-buffer writer |
| `wu_shadow` | `shadow_raster_tri`, `shadow_draw`, `shadow_build` | light-space depth pass |
| `wu_ink` | `ink_pass` | outline pass |
| `wu_text` | `FONT5X7`, `glyph_index`, `text_width`, `draw_text3d`, `draw_caption`, `node_face` | type and face decals |
| `wu_grade` | `Grade`, `GRADE_DAY/NIGHT/SUNSET/HORROR`, `grade_pass` | colour grading presets |
| `wu_lut` | `Lut3D`, `lut_alloc/free/identity/from_curve/apply/apply_frame/write_cube/read_cube` | 3D LUT grading: trilinear lattice, `.cube` round trip |
| `wu_denoise` | `DenoiseParams`, `denoise_frame`, `denoise_defaults` | à-trous bilateral denoiser in YCbCr, edge-stop on luma |
| `wu_exr` | `exr_write_rgb`, `exr_write_rgb_z`, `exr_write_passes`, `exr_read` | uncompressed HALF scanline EXR with Z and normal passes |
| `wu_nav` | `nav_inflate`, `nav_path`, `nav_smooth`, `nav_clear_line` | A* on a cost grid, agent inflation, string pulling |
| `wu_scatter` | `Scatter`, `Instance`, `scatter_poisson`, `scatter_stats` | Poisson-disk placement, clearings, per-instance jitter |
| `wu_proc` | `proc_fbm`, `proc_voronoi`, `proc_height_to_normal` | tileable fields and normal maps |
| `wu_particles` | `Emitter`, `ParticleSystem`, `ps_init/step/alive/color/splat`, `FxStop` | emitters, colour ramp over life, depth-tested splat |
| `wu_cloth` | `Cloth`, `cloth_init/free/pin/step/to_mesh` | verlet cloth: structural, shear and bend links, pinned points |
| `wu_vis` | `VisTri`, `vis_raster`, `vis_box_visible`, `vis_cull`, `OitBuffer`, `oit_*` | visibility buffer, occlusion culling, weighted OIT |
| `wu_skin` | `skin_bone_matrix`, `skin_lbs`, `skin_dqs`, `skin_normalize`, `skin_weights_by_distance` | linear-blend and dual-quaternion skinning, plus distance auto-weights |
| `wu_blur` | `blur_rgb8`, `blur_rgb_f32`, `*_inplace` | one separable box blur, template-instantiated for the two pixel types |
| `wu_post` | `PostParams`, `post_process`, `post_frame`, `post_aces` | tonemap, bloom, vignette/CA/grain — the comp, in a fixed order |
| `wu_dof` | `DofParams`, `dof_pass`, `dof_coc`, `dof_level_radius` | shallow focus: 3 blurred levels composited by circle of confusion |
| `wu_render` | `draw_mesh`, `draw_scene`, `draw_unlit_pass`, `render_scene_mt`, `write_ppm` | frame assembly, row-band threading |
| `wu_tests` | `test_all`, every assertion | the gate |
| `wu_main` | `main`, the demo scene | driver |

## Rules the tree enforces

- **One header per module.** A header may include only the headers its own declarations mention.
- **The module boundary is the API boundary.** A function another module calls is not `static`; a function
  only its own module calls is.
- **Stateful declarations don't live in headers.** `wu_check.h` declares `extern int g_pass, g_fail;` and
  `wu_tests.c` defines them — a `static` in a header would give every TU its own counters and the suite
  would print `0 passed` while the subtests ran.
- **Header-only modules are `static inline`**, so there is no link step and no copy in a `.c`.
- **C11 only.** No Python in the runtime; `tools/` holds build-time scripting (the splitter, the include
  pruner) and nothing else.

## What the split is worth, measured

| | monolith | split |
|---|---|---|
| full build, one core | **1.74 s** | 2.24 s (17 TUs + link) |
| rebuild after touching one module | 1.74 s | **0.10 s** (17×) |
| link | — | 0.04 s |

A clean build is *slower* split on this single-core box — more process starts, headers re-parsed 17 times.
The win is the unit of recompilation: 1.74 s → 0.10 s. On a machine with real cores `make -j` turns the
full build into the max of the modules, not the sum.

## Gates that prove the split changed nothing

1. **Same assertions**: 77 PASS lines from the split build, compared with `sort`+`comm` against the
   monolith — zero lines only-in-mono, zero only-in-split.
2. **Same pixels**: `./wu3d --no-test` output compared byte-for-byte with the monolith's PPM —
   identical, 1,555,215 bytes.
3. **Every line accounted for**: `tools/split_monolith.py --check` reports each line of the old file
   claimed by exactly one module (2,745 of 2,774; the 29 unclaimed are the file header comment).

## Regenerating

`src/` is now the source of truth. `tools/split_monolith.py` was used once, against the single TU that has
been removed from the tree; the file is recoverable with `git show <old-commit>:wu3d.c` if the split ever
needs re-deriving. Keeping both copies in the tree would be the double coding the split exists to prevent.
