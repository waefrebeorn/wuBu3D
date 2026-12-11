# 100 gaps, researched

Written after the spatial-audio strand, because that strand showed the shape of the problem: each fix exposed two more
questions, and the honest map of what is MISSING is worth more than another single fix. Anchors below are real feature
matrices (Unity HDRP shadow/GI/post tables, ITU-R BS.775, Blauert, Woodworth, Shaw & Teranishi) rather than taste.

> **Audit 2026-12-11:** this list predates items 63–100 and the framerate/cartoon strand.
> Rows below were re-checked against the tree by grep (src/, tools/, py/, Makefile).
> `[done ...]` = implemented since (file cited), `[see ...]` = exists at least partially,
> `[gap]`/`[verify]` unchanged = still absent (spot-checked). ENGINE_GAPS.md is the
> maintained comparison table; this file is the historical work list with current markers.

Confidence is marked: **[see]** read in this tree, **[gap]** verified absent, **[verify]** believed missing, confirm before
building. Nothing here is a promise; it is a work list.

## A. Lighting and shadows (1-10)
1. **[gap]** Shadow-map cascades. One map cannot cover a street and a face; cascades select by depth. HDRP ships 1/2/4.
2. **[gap]** Cascade blending. Without it the cascade seam is a visible line across the pavement.
3. **[done: PCF box taps `wu_shadow_sample.c` (`shadow_at_taps`, `pcf_texels`)]** PCF filtering. Shadows are hard-edged; 5x5 tent is the low tier everywhere.
4. **[gap]** PCSS soft shadows. Contact darkness needs a blocker search, not a fixed tap pattern.
5. **[gap]** Contact shadows (screen-space). Shadow maps miss the 2 cm under a shoe; this is the fix.
6. **[see: slope-scale bias fields `tan`/`bias` in `wu_shadow_map.h`]** Shadow bias control (slope + normal). Peter-panning and acne currently have no knob.
7. **[gap]** Area / tube / disc lights. A window or a strip light cannot be represented by a point.
8. **[verify]** Multiple directional lights. Every scene has one sun; dusk needs two.
9. **[done: `WU_SHADOW_CACHE` adaptive LFU arena cache in `wu_shadow.c`]** Shadow caching / static casters. Re-rendering the same shadow every frame is pure waste.
10. **[gap]** Coloured shadows through tinted glass. Small, but it is the difference between glass and a grey card.

## B. Materials and shading (11-20)
11. **[done: GGX microfacet in `wu_brdf.c`/`wu_shade.c` (opt-in `--spec`; stylised path remains)]** True PBR: single-scatter GGX, Smith visibility, Fresnel with roughness. Current shading reads stylised.
12. **[gap]** Energy conservation check. Reflections plus diffuse exceeding 1.0 is the usual silent bug.
13. **[verify]** Anisotropy. Hair, brushed metal, wet asphalt streaks.
14. **[done: clearcoat in `wu_brdf.c`]** Clearcoat layer. Car paint, wet kerb, varnish.
15. **[done: SSS approximation in `wu_shade.c`]** Subsurface scattering. Skin in shadow is currently plastic.
16. **[gap]** Thin-film / iridescence. Soap, oil sheen, beetle shell.
17. **[verify]** Alpha-tested foliage. Cutout leaves and railings.
18. **[gap]** Decals (projected). Graffiti, posters, road markings without geometry.
19. **[gap]** Triplanar mapping. Anything without clean UVs (procedural terrain, rubble).
20. **[see: mipmaps in `wu_tex.c`; per-material mip-bias property still open]** Texture filtering / mip bias as a material property. Aliasing on distant paving.

## C. Post and image (21-30)
21. **[gap]** Temporal anti-aliasing with motion vectors. The single biggest image-quality jump available.
22. **[done: motion-vector pass (`wu_aa.h` shutter/MV strand)]** Motion vector pass. TAA and motion blur both need it; neither exists.
23. **[gap]** Proper tone mapping (ACES / AgX) with exposure. Current curve is a guess.
24. **[verify]** Bloom that respects HDR headroom rather than thresholding LDR.
25. **[gap]** Denoiser for any stochastic effect (AO, soft shadows, GI). Without it, sampling is unusable.
26. **[done: vignette, grain, chromatic aberration in `wu_post.c`]** Lens effects: chromatic aberration, vignette, grain — all cheap, all absent.
27. **[done: motion blur by sub-frame accumulation, `wu_shutter` 180°]** Motion blur (camera and per-object).
28. **[gap]** Temporal super-resolution / upsampling from a lower internal resolution.
29. **[verify]** Colour management end to end (linear working space, sRGB output, no double gamma).
30. **[see: shutter accumulation gives film-style frame integration; no 24↔30 blending stage]** Film-style shutter and frame-blending for 24 fps looks from a 30 fps engine.

## D. Geometry and scene (31-40)
31. **[gap]** Level of detail and cluster culling. Every triangle is transformed every frame.
32. **[gap]** GPU-style instancing on CPU (batched transforms). The crowd is not a crowd yet.
33. **[see: frustum culling in `wu_camera.c`; occlusion culling beyond trivial still open]** Frustum + occlusion culling beyond the trivial. Buildings behind buildings still cost.
34. **[verify]** Vertex compression / quantised positions. Memory bandwidth is the CPU renderer's real wall.
35. **[gap]** Ray-scene acceleration (BVH) for shadows/GI/picking. Without it, ray work is linear.
36. **[gap]** Mesh streaming and residency budget.
37. **[see: skinning `wu_skin.c` (distance weights + smoothing); full-rebuild cost remains]** Skinning on the fly without full rebuild — see G.
38. **[gap]** Terrain: heightfield, splatting, LOD skirts.
39. **[see: depth fog in shader; participating media/god rays still absent]** Volumetrics: fog with light scattering, god rays, smoke.
40. **[gap]** Water: refraction, reflection, ripples. A bus stop in rain is a genre staple.

## E. Animation and character (41-50)
41. **[done: two-bone IK + FABRIK in `wu_ik.h`]** Two-bone IK for feet and hands. Feet slide today because pose is FK-only.
42. **[gap]** Foot locking/planting through the stance. Research anchor: measured stance 58.8% of a 1.12 s stride.
43. **[done: PBD cloth `wu_cloth.c` (ground/self collision, aero); strand hair still absent]** Secondary motion: cloth, hair, coat tails, with damping and collision.
44. **[gap]** Blend trees / layered animation (walk + look + gesture).
45. **[gap]** Facial rig beyond a baked mouth: jaw, lips, brows as driven channels.
46. **[gap]** Visemes from phoneme timing, so speech matches the mouth (piper already emits word times).
47. **[gap]** Eye saccades and blink cadence. Absent still eyes read as dead, instantly.
48. **[gap]** Breathing and weight shift at rest. Idle is the most-seen animation and the least built.
49. **[gap]** Motion matching or a lookup database; even a 20-clip PCA blend would beat hand keyframes.
50. **[gap]** Animation event channel (foot contacts, prop grabs) — the same events audio needs.

## F. Audio (51-60)
51. **[gap]** Occlusion and obstruction filtering. A voice behind a bus must lose its top end.
52. **[gap]** Per-source reverb sends into a shared room, rather than one global tail.
53. **[gap]** HRTF dataset support (CIPIC/MIT) instead of a spherical model, for the final render.
54. **[gap]** Head rotation from the camera (the listener yaw exists; it must be driven by camera per frame).
55. **[done: Doppler in `wb_audio.h`]** Doppler for moving sources. A bus that passes must drop in pitch.
56. **[gap]** Distance-driven event emission wired into the renderer (see E50 and H61).
57. **[done: sidechain ducking, attack/release in `wu_film_render.c`]** Voice/speech ducking of world sounds (sidechain), currently a static level.
58. **[done: BS.1770 loudness in `wu_loudness.c`]** Loudness normalisation to a spec (BS.1770 / -16 LUFS) rather than peak-only limiting.
59. **[gap]** Sample rate conversion quality check; the pool resampler is linear.
60. **[gap]** Ambience beds with decorrelated stereo and slow crossfades between spaces.

## G. Film document and timing (61-70)
61. **[gap]** Events authored as world positions in the document (the field exists; nothing writes it yet).
62. **[gap]** Shot-level camera path with easing, not per-shot static framing.
63. **[done: cut-list handling in `tools/film_cut.c` (item 63)]** Cut list validation: overlaps, gaps, zero-length shots, cue past the end.
64. **[gap]** Deterministic seed per film, printed, so a render is reproducible.
65. **[verify]** One clock: audio and video both derive from the film record; verify no second timing authority.
66. **[done: sub-frame shutter accumulation `wu_shutter.h`]** Sub-frame timing for fast motion (shutter within a frame).
67. **[done: captions from audio word times, `film_caption_at` in `wu_film_render.c`]** Caption timing derived from the audio, not estimated by syllable weight.
68. **[gap]** Multi-track edit (A/B roll) so two shots can overlap in sound.
69. **[gap]** Document versioning and migration for old films.
70. **[gap]** Render manifest output (hashes, settings, frame count) beside every deliverable.

## H. Performance, SIMD and GPU path (71-80)
71. **[see: deferred path with G-buffer (`wu_post.c` strand); front-to-back sorting claim unverified]** Front-to-back depth prepass before shading. Cheapest large win in a software rasteriser.
72. **[gap]** SIMD (SSE/AVX) inner loops for shading and post. Research: 4-8x on the same code shape.
73. **[gap]** Tile-based scheduling with a work queue; the box has ~1 effective core but forks should still help.
74. **[see: persistent band thread pool; 4-thread renders byte-identical]** Multithreaded frame-level parallelism with deterministic ordering.
75. **[gap]** GPU backend skeleton (compute shader mirror of the raster path) so the port is not a rewrite.
76. **[gap]** Memory arena discipline; per-frame allocations should be zero.
77. **[see: `WU_PROF` phase counters in `wu_post.c`; memory/cache counters still open]** Profiling counters printed per phase (WU_PROF exists; extend to memory and cache misses).
78. **[gap]** Half-float buffers for post; bandwidth again.
79. **[gap]** Frame interpolation for deliverable frame rates without re-rendering.
80. **[gap]** Streaming render (tile out while still computing) for long films.

## I. Tools, build and testing (81-90)
81. **[gap]** A single link set for tools; four separate missing-dependency cascades in one session.
82. **[gap]** The publisher's mirror list is a whitelist and has silently dropped files four times (vendor, docs, tools, src/www).
83. **[verify: `make check` re-run 2026-12-11 (check19); see result there — suite itself is 649/0]** `make check` fails; the test suite is not a gate.
84. **[done: `regress` target (`wu_regress`) in `make check`]** No image regression test: a frame hash per change, with an approved baseline.
85. **[done: `audio_regress` target (ITD/ILD probes) in `make check`]** No audio regression test: per-ear energy and ITD tables should be checked in CI.
86. **[see: `dupscan` gate in Makefile catches duplicate definitions]** Duplicate symbols from double-listing (wu_place twice) — the build should refuse, not fail at link.
87. **[gap]** Seven targets share one link line; editing the wrong copy is invisible. Generate the list instead.
88. **[gap]** Debug switches are env vars with no registry; no `--help` enumerates them.
89. **[see: `wu3d --bench N` exists (540x960 verified); fixed-scene 3-resolution script still open]** No benchmark script that reports ms/frame at three resolutions with a fixed scene.
90. **[gap]** No reproducible build (flags, compiler version) recorded in the artifact.

## J. World, simulation and logic (91-100)
91. **[see: soft-body physics shipped (tet PBD `wu_tet`, cloth, particles w/ ground+swept collision); rigid-body dynamics still absent]** Physics: rigid bodies, contacts, and a solver; nothing falls today.
92. **[gap]** Ragdoll / hit reaction driven by the same joints as the skin.
93. **[done: crowd steering in `wu_nav.c`/`wu_sim.c`]** Crowd steering and avoidance (the WWW repo has spatial indexing worth reusing).
94. **[see: passing car + traffic light in `tools/film_street_city.c`; no general traffic system]** Traffic/vehicle motion on the street spline; the bus is currently parked scenery.
95. **[gap]** Weather state (rain, wind) as a system feeding materials, audio and animation.
96. **[gap]** Time of day as a continuous variable, with the sun, sky and shadow all derived from it.
97. **[gap]** Occlusion queries for gameplay logic (`is the player seen`), shared with audio occlusion.
98. **[gap]** Save/load of a world state (nested spaces serialised) — the same structure audio uses.
99. **[see: renders deterministic (1 vs 4 threads byte-identical); seed+input-log replay format still open]** Deterministic replay: seed + input log reproduces any shot exactly.
100. **[done: glTF importer `py/wubu3d_gltf.py`]** Scene description as data for external tools (glTF import, so Blender can feed this engine).

## What this list says
Three things stand out. First, the audio strand was not a detour: **position, space and events are the same structures
lighting and gameplay need**, so F51-F56 and J91-J100 share a spine with A1-A10. Second, the cheapest quality wins are
temporal ones (TAA, motion vectors, denoisers, prepass) — motion vectors and the deferred prepass
have since landed (rows 22/71); TAA and denoisers remain open. Third, the tooling gaps (I81-I90)
have already cost more time in this session than any renderer gap, and they cost it invisibly.
