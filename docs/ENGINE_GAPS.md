# wubu3d vs the engines: what a *video* renderer owes a frame

The comparison that matters is not "can it run a game". wubu3d makes **cartoons and VFX for video** —
finished frames, offline, few of them, and every frame has to survive being paused on. So the axes are
the ones that show up in a still: colour management, antialiasing, motion blur, DOF, light transport,
particles, simulation, and the plumbing that gets pixels out of the machine intact.

Engine features below are cited to the vendor's own documentation. Our column is measured, in this
repository, with the command that produced the number where one exists.

## Where a video renderer earns its keep

| capability | who ships it | what they say it does | wubu3d |
|---|---|---|---|
| wide-gamut / HDR colour | Blender 5.0 | "overhauled colour management pipeline that natively supports wide-gamut and HDR colour spaces", ACES 1.3 and 2.0 views ([source](https://www.blender.org/download/releases/5-0/)) | **partial.** ACES-fit tonemap and an exact sRGB LUT live in post (`wu_post`); exit encode is byte-exact. No OCIO, no scene-linear workflow |

> Column corrected 2026-12-09 against the tree (items 42-52 of RESEARCH_FRAMERATE_CARTOON): shadow maps, cloth, particles, EXR and ACES all shipped after this table was written. |
| motion blur | UE Movie Render Pipeline, Unity HDRP | subframe accumulation / velocity-based blur ([UE docs](https://dev.epicgames.com/documentation/en-us/unreal-engine/render-cinematics-in-unreal-engine), [Unity pipeline comparison](https://docs.unity3d.com/6/Documentation/Manual/render-pipelines-feature-comparison.html)) | **partial.** subframe-accumulation shutter in film_cut (`wu_shutter`, 180 deg); no velocity pass, and the toon pipeline does not accumulate |
| depth of field | UE, Unity HDRP, Cycles | physical camera DOF with aperture/focus distance | **done.** `render_shaded.dof` from the z-buffer, three-tap CoC; bg variance 57 -> 42 |
| specular / material response | all | PBR or Blinn-Phong with roughness | **partial.** GGX microfacet (opt-in `--spec`, roughness scalar); Blinn-Phong fallback path remains. No roughness/metalness maps |
| textures | all | sampled albedo/PBR from UVs | **done.** `wubu_tex`, perspective-correct UVs: detail 0.82 -> 4.30 |
| shadows | all | shadow maps with cascades, or ray-traced | **done.** one shadow map with 3x3 PCF, normal-offset sampling and an adaptive LFU arena cache (`wu_shadow`), plus planar projected contact shadows. No cascades |
| ambient occlusion | UE/Unity/Houdini | SSAO or baked AO | **partial.** ground-contact AO cones baked into the cast mesh + hemispheric ambient in shade; no screen-space AO |
| volumetrics | UE, Cycles, Houdini 21 ("sparse GPU Pyro FX solver", reaction-diffusion, [source](https://www.sidefx.com/products/whats-new-in-h21/)) | participating media, god rays, fire and smoke | **partial.** depth fog inline in the shader; no participating media |
| particles / VFX | UE Niagara, Unity VFX Graph, Houdini | GPU particle systems with curves, collisions, sprites | **partial.** CPU particles (`wu_particles`: emitters, gravity/drag/wind, colour ramps, sized disc splats with subpixel coverage; lit/additive modes), dust wired into film finish. Opt-in: motion trails, radial + depth soft edges, screen-space velocity stretch, size-over-life, ground-plane collision, burst spawn, sine turbulence wander. No textured/rotated sprites |
| cloth / soft body | Houdini Vellum, Blender, UE Chaos | position-based dynamics | **partial.** PBD cloth (`wu_cloth`), ground + self collision, per-triangle aero wind (opt-in), gated and deterministic. No body collision (see item 32 design note) |
| hair / groom | all films pipelines | strand or card hair | **none.** hair is four boxes |
| retargeting | Houdini KineFX, UE | map a captured performance onto another skeleton ([Houdini 21 "Autorig Builder", motion mixer](https://www.sidefx.com/products/whats-new-in-h21/)) | **partial.** all casts share one named joint template, so poses transfer across looks by construction (item 88). No foreign/mocap skeleton import |
| autorig | Houdini 21, Blender addons | fit a skeleton to a mesh | **done.** `src/rig.c` band analysis, mean joint error 0.031 body units |
| skinning | all | heat/voxel weights, DQS | **done.** distance weights + Laplacian smoothing, crease 0.00442 -> 0.00240 |
| scattering | UE/Unity foliage tools, Houdini | Poisson or mask-driven instancing | **done.** `src/scatter.c`, min pair == radius, exclusions honoured |
| sequencer / timeline | UE Sequencer, Unity Timeline, Houdini Solaris Shot Builder | shots, cuts, camera rigs in one timeline | **partial.** a shot list in Python with absolute times, no editor |
| render farm / resume | Movie Render Queue, Deadline | queue, chunk, resume | **partial.** chunked range renders are bitwise-exact (toon pre-roll + 2-frame overlap; film_lua outright; chunk wav identical) and `tools/farm_render.sh` drives + splices them. No queue daemon |
| output formats | all | EXR (multichannel), ProRes, and the rest | **partial.** y4m (primary), a multichannel EXR writer (`wu_exr`), h264 via ffmpeg; no ProRes |
| compositing inside the tool | Nuke, Fusion, AE | layers, mattes, grade, god rays | **partial.** `plate.py`: matte, contact shadow, plate-key relight, composite, measured edge break 0.010 |

## Ranked by what a paused frame shows

1. **Colour management.** ACES-fit tonemap + exact sRGB LUT ship in post; what remains is the
   scene-linear/OCIO workflow Blender 5 has. Honest remaining gap, shrinking.
2. **Particles.** Sized-disc splats + dust exist; opt-in trails, radial + depth soft edges, screen-space velocity stretch and ground-plane collision all ship (items 69-74, 81). Textured/rotated sprites and emitter curves remain. Still the thinnest VFX area, less thin than ranked.
3. **Motion blur in the toon pipeline.** film_cut accumulates subframes; toon films do not, so a fast
   pan in a toon film still strobes.
4. **Cloth on bodies / hair** — cloth exists but collides only with ground and itself; hair is boxes.
   The SDF body-collision design is sequestered (RESEARCH item 32).

## What we do have, that an engine would need a plugin for

- Per-pixel lighting in ~13 KB of C11 with no GPU, no shader compiler and no engine runtime: the whole
  renderer is `cc -O2` and a 9 MB binary.
- Rigging and skinning that measure themselves (`wubu_autorig` returns joints, `audit()` asserts the
  invariants), so a regression is a number, not a look.
- A shot pipeline that emits a verified mp4 and a manifest of gates in the same run.

## Not a gap, on purpose

Realtime performance, gameplay netcode, physics stability at 60 Hz, editor UX. We render minutes of
footage on a 4-core box without a GPU; an engine spends its complexity on frames it must deliver in
16 ms. Judging wubu3d by that is judging a camera by its autofocus speed.
