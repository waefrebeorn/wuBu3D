# Migration: no `legacy/` folder

The standing order is that the tree has one organisation and no parallel copies. `legacy/` was a holding pen,
and holding pens leak: two files had already been rebuilt into `src/` while the pen still shipped them. This
is the plan to empty it, with each file's destination named up front.

**Rule:** a file leaves `legacy/` only by being **rewritten into a module under `src/`** (or, when it is a
duplicate of something `src/` already does, deleted with the reason recorded). Copying a file into `src/` and
leaving the original is what created the problem.

## Done

| was | became | evidence |
|---|---|---|
| `legacy/lut.c` | `src/wu_lut.c` | 7 assertions: identity no-op, R/B swap proves axis order, `.cube` round trip |
| `legacy/fx.c` | `src/wu_post.c` + `src/wu_blur.c` | tonemap/bloom/lens/rays/accumulation; rays marched <2 px, fixed |
| `legacy/model3.c` | `src/wu_mesh.c` (`mesh_weld`, `mesh_normals`) | weld snaps a split seam (z 0.00010 -> 0.00000), normals unit + winding-correct |
| `legacy/wubuskin.c` (part) | `src/wu_skin.c` (`skin_bone_matrix`, `skin_lbs`, `skin_dqs`) | candy-wrapper: LBS 0.000 vs DQS 1.000 |
| `legacy/rig.c` (part) | `src/wu_skin.c` (`skin_weights_by_distance`) | nearest-bone weight 1.000, row normalised |
| `legacy/wubuik.c` / `ik2` | `src/wu_ik.h` (re-exported by `wu_cartoon.h`) | existing two-bone assertions still pass |
| `legacy/probe_*.c` | `tests/probes/` | diagnostics, not engine; they build against `src/` headers |
| `legacy/wubu3d_tmp.c` | deleted | scratch merge of an earlier pass, nothing unique |

## Remaining 25 files, and where each one goes

| file | lines | destination | what actually needs ingesting |
|---|---|---|---|
| `wuburaster.c` | 741 | **PORTED** → its McGuire OIT falloff became `wu_vis::oit_weight`, now the ONE weight `oit_add` uses (the engine had a linear ramp that went to zero at a fixed depth). Rasteriser, shadow map and the demo `main` were superseded by `wu_raster`/`wu_shadow`/`wu_main` | near 62.5 vs far 0.2, clamps 0.0100/3000, alpha 0 → 0 |
| `render2.c` | 559 | **PARTLY PORTED** → `wu_post` (`post_srgb_encode/decode`, now the ONE transfer used by `post_encode`/`post_linearise`) and `wu_camera` (`cam_frustum_planes`, `cam_frustum_aabb`). Still here: `raster_tl`, `near_clip`, `depth_sort`, `bilerp`, `mip_build`, `mip_level`, `ggx`, `fresnel`, `emissive`, `tbn`, `shadow_pcf`, `dither_u8`, `grain`, `lens2`, `reinhard`, `catmull`, `ease`, `slerp`, `two_bone_ik`, `mv_warp` — most are duplicates of `wu_raster`/`wu_shade`/`wu_anim`/`wu_ik` and will be deleted on sight rather than ported | sRGB 0.5→0.7354, round trip exact, toe 0.0999 vs 0.1233; frustum 1/0/1/0 |
| `sim3.c` | 529 | **PARTLY PORTED** → `src/wu_sim.c` (integrate, plane contact, spring, boids). Still here: `spline`, `polyline_length`, `impostor`, `atlas_pack`, `decal_project`, `irradiance`, `morph`, `splat_cov`, `gltf_material`, `channel_sample`, `auto_tangent`, `rgbe_encode`, `vt_tile`, `boxmap`, `ridged` — the payoff half (interchange/baking) waits for an importer that would use it | step v −4.900/y 7.550, contact vy 1.500, spring energy 2.500→10.000 (4×), boid steer 2.000, empty flock 0 |
| `rig.c` | 387 | **PORTED** → `wu_skin` (`skin_weights_by_distance`, `skin_adjacency_quads`, `skin_smooth`, `skin_topk`, `skin_autorig`) and `wu_ik` (`ik2`, `fabrik`) | 15 joints; head 0.786 > torso 0.456 > foot 0.046; hands ±0.160; hips inboard; parent chain intact; flat mesh refused |
| `render3.c` | 376 | **PORTED — all 22 functions.** `wu_brdf`: refract, beer_lambert, ior_to_f0, clearcoat, sheen. `wu_aa`: msaa_coverage, fxaa, taa. `wu_depth`: reversed_z, depth_resolution, cube_uv, planar_reflect, pom, displace. `wu_post`: auto_exposure, sharpen, outline, soft_particle, contact_shadow, lens_flare, caustic. `unlit` is an identity function — the engine has the flag. | fxaa seam 0→63→191→255, outline 116 px, depth 0.2980 at 1000, flare ghost 30→75 |
| `shade.c` | 371 | **PORTED** → `wu_shade` (`shade_wrap`, `shade_sss_tint`, `shade_fog_amount`), `Quad.alpha`/`Frame.alpha_ref` (alpha cut), `wu_raster` (cull). `wubu_nmap` **dropped**: it binds a normal map through globals and needs a texture pipeline the engine does not have; recoverable from history | wrap 0 == lambert, peak stays 1.0, −0.3 → 0.1333; fog 0.632@10, 0.950@30, altitude 0.053 |
| `wubumesh.c` | 365 | **PORTED** → `wu_mesh` (`mesh_transform`, `mesh_bounds`, `mesh_weld`, `mesh_normals`, `mesh_simplify` QEM) | 576 tris → 300 faces, bounds moved 0.000/0.034, cube corners exact |
| `wubuskin.c` | 330 | **PORTED** → `wu_skin` (`skin_bone_matrix`, `skin_lbs`, `skin_dqs`, `skin_weights_diffuse`). The sparse heat SOLVE was not copied: explicit diffusion reaches the same field for a quad soup without a linear solver, and is named for what it does. |
| `visbuf.c` | 252 | **PORTED** → `src/wu_vis.c::vis_raster` | id+depth per pixel, nearest triangle wins (id 3, z 2.00) |
| `wubudenoise.c` | 236 | **PORTED** → `src/wu_denoise.c` | noise variance 342.2 → 4.4 at sigma 40, edge contrast 100%, constant frame unchanged |
| `exr.c` | 206 | **PORTED** → `src/wu_exr.c` | HALF round trip worst 2.36e-04, Z pass 0.00e+00, ffprobe reads it as `8x4 gbrpf16le` |
| `wubuobj.c` | 182 | **PORTED** → `src/wu_mesh.c::mesh_load_obj/save_obj` | round trip keeps the count and the corners (0.00e+00); a 4-gon stays one quad |
| `navmesh.c` | 179 | **PORTED** → `src/wu_nav.c` | 20-cell diagonal route, wall detour 22 cells, inflation closes a 1-cell gap and keeps a 3-cell one |
| `shadow.c` | 157 | **PORTED** → `wu_shadow` (`shadow_build` covers `look_at` + `wubu_shadowmap`, `shadow_sample` covers `wubu_shadow_test`, `shadow_planar` covers `wubu_shadow_floor`) | floor 66 → 10 under the silhouette, away pixel unchanged, empty mesh draws 0 |
| `emit.c` | 155 | **PORTED** → `src/wu_particles.c` | ramp over life: birth rgba(1.00 1.00 0.80 1.00), mid a 0.80, death a 0.000 |
| `particles.c` | 147 | **PORTED** → `src/wu_particles.c` | 200/s for 0.25 s emits 50; seeded determinism; splat 4,096 px, 0 px behind a wall |
| `wubuzbuf.c` | 144 | **DUPLICATE + one dropped function** — `wb_clear` is `frame_clear`, `wb_draw_tris` is `shade_tri`. `wb_decal_cyl` (cylindrical decal projection) needs a texture pipeline the engine does not have; dropped rather than ported as dead code, recoverable from git history. |
| `scatter.c` | 143 | **PORTED** → `src/wu_scatter.c` | 185 points at r=0.5, closest pair 0.5002, clearing empty |
| `wuburig.c` | 138 | **PORTED** → `wu_skin` (`skin_swing_twist`, `skin_twist_distribute`, `skin_fkik_blend`) | twist 90/0 split exact, 180 over 3 joints → 60/60/60, weighted 30/60/90, FK/IK endpoints + unit |q| |
| `oit.c` | 125 | **PORTED** → `src/wu_vis.c::oit_*` | two half-alpha fragments blend to rgb(121,0,115) |
| `grab.c` | 123 | **PORTED** → `src/wu_grab.c` (grip inverse, attach, place-on-surface, reach target, snap, rigidity) | hand*grip round trip **1.19e-07**, placement lands on 0.2500, snap preserves on-grid |
| `procedural.c` | 109 | **PORTED** → `src/wu_proc.c` | fbm 0..1 and deterministic, voronoi F1 ≤ 0.93, flat height → (128,128,255) |
| `cloth.c` | 91 | **PORTED** → `src/wu_cloth.c` | 4x4 sheet drops to y −1.137 under gravity, structural stretch 0.2%, fully pinned sheet drifts 0.00e+00 |
| `occl.c` | 47 | **PORTED** → `src/wu_vis.c::vis_cull` | a box behind a full wall culls; empty buffer never culls |
| `probe_states.c` | 119 | `tests/probes/` | already a probe; move with the rest |

## Order of work

1. **Merge, don't multiply.** `wu_vis` absorbs `visbuf`, `oit` and `occl` — three files, one module, one
   header. `wu_skin` absorbs the rest of `rig.c`/`wubuskin.c`/`wuburig.c`. `wu_mesh` absorbs `wubumesh`
   and `wubuobj`.
2. **New modules only where the domain is genuinely new** — `wu_exr`, `wu_nav`, `wu_emit`, `wu_particles`,
   `wu_scatter`, `wu_procedural`, `wu_cloth`.
3. **Delete on completion, same commit.** The file leaves `legacy/` the moment its last unique function is
   in a module with an assertion behind it, so the folder can only shrink.
4. **The publish script mirrors `legacy/`** (it deletes before copying), so a ported file cannot linger on
   GitHub the way `lut.c` and `fx.c` did.
