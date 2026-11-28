# legacy/ — retired C subsystems, and what to port out of them

`src/` used to collect every C file this project ever produced: the engine's monolith next to three
generations of renderers, a rigging pipeline, an EXR writer, a cloth solver. That is the double coding the
module tree exists to prevent — a helper like `box_blur` living in `fx.c` *and* in `wu_dof.c` is two answers
to one question, and the next person patches whichever one they find first.

So the 33 files below were moved here. Nothing in this directory is compiled, linked, or shipped as source
for the engine. `src/` now contains exactly the engine's 19 modules plus `wuapi.c`, the Lua/.NET host ABI.

| file | lines | disposition |
|---|---|---|
| `wuburaster.c` | 741 | **covered** — `wu_raster` (perspective-correct raster, G-buffer) |
| `wubu3d_tmp.c` | 619 | **retired** — scratch merge of an earlier pass, superseded by the module tree |
| `render2.c` | 559 | **port queue** — batch of engine improvements; check each gap against `wu_shade`/`wu_raster` before porting |
| `sim3.c` | 529 | **port queue** — motion, geometry, baking |
| `rig.c` | 387 | **PARTLY PORTED** — its distance-weight idea became `skin_weights_by_distance`. Still here: `wubu_skin` (triangle-adjacency weights), `skin_topk`, `smooth_weights`, `fabrik` (n-bone chain), `autorig` (15-joint skeleton). |
| `render3.c` | 376 | **port queue** — antialiasing, lens, surfaces |
| `shade.c` | 371 | **covered** — `wu_shade` (shading, shadow lookup, deferred pass) |
| `wubumesh.c` | 365 | **port queue** — mesh tools (the engine's `mk_*` are primitives, not tools) |
| `wubuskin.c` | 330 | **PARTLY PORTED** — `wb_bone_matrix`, `wb_lbs` and the dual-quaternion path are now `src/wu_skin.c`. Still here: `wb_heat` (heat-diffusion weights). |
| `visbuf.c` | 252 | **port queue** — visibility-buffer rasterisation, shade only what is visible |
| `wubudenoise.c` | 236 | **port queue** — denoiser |
| `fx.c` | 222 | **PORTED** → `src/wu_post.c` (tonemap, bloom, lens, linearise/encode, rays, subframe accumulation) + the shared `src/wu_blur.c`. Its `rays` marched under 2 px per shot because the step divided by frame size; fixed in the port. File deleted here per the rule. |
| `exr.c` | 206 | **port queue** — OpenEXR output with passes |
| `model3.c` | 203 | **covered** — `wu_mesh` primitives (`mk_sphere/capsule/cone/torus/lathe`) |
| `wubuobj.c` | 182 | **port queue** — OBJ IO |
| `navmesh.c` | 179 | **port queue** — A* on an inflated grid |
| `shadow.c` | 157 | **covered** — `wu_shadow` + `ShadowMap` |
| `emit.c` | 155 | **port queue** — emitters and colour ramps |
| `particles.c` | 147 | **port queue** — VFX particles |
| `wubuzbuf.c` | 144 | **port queue** — z-buffer utilities |
| `scatter.c` | 143 | **port queue** — procedural placement |
| `wubuik.c` | 139 | **port queue** — IK utilities |
| `wuburig.c` | 138 | **port queue** — rigging |
| `oit.c` | 125 | **port queue** — weighted blended OIT |
| `grab.c` | 123 | **port queue** — object interaction |
| `probe_states.c` | 119 | **keep as tool** — adversarial state probe; the engine suite absorbed its role |
| `lut.c` | 114 | **PORTED** → `src/wu_lut.c` (trilinear lattice, `.cube` read/write, 7 assertions). File deleted here per the rule. |
| `procedural.c` | 109 | **port queue** — tileable materials |
| `cloth.c` | 91 | **port queue** — verlet cloth |
| `occl.c` | 47 | **port queue** — software occlusion culling |
| `probe_dof.c` | 102 | **superseded** — its assertions are in the suite; kept for the DEPTH/CoC diagnostics |
| `probe_cam.c` | 23 | **superseded** — folded into the suite as "camera: looking straight down" |
| `probe_fog.c` | 14 | **superseded** — folded into the suite as "fog: exp table initialises on first use" |

## The rule this establishes

1. **`src/` is the engine.** One module, one header, one concern. No file here may re-implement something
   `src/` already does.
2. **Porting means rewriting into a module**, not copying a file back. The engine's interfaces are the
   module headers; a port that keeps its own private copy of `box_blur` has not been ported.
3. **`legacy/` is a library of ideas, not a build target.** A file leaves this directory only by being
   rewritten into `src/` and deleted here, so the tree can never hold two answers to one question again.
