# Research sequester — framerate + cartoon linkage (2026-12-09)

Every claim below was looked up online before use; URLs are the receipts.
Rule going forward: research the issue first, then touch code, then verify
by running the thing.

## 1. Held drawings halve the work (on twos is the standard, not a cheat)

- On twos = each drawing held 2 frames; at 24 fps = 12 drawings/s. "It
  halves the drawing, and done well it doesn't look cheap. It looks like
  a cartoon." https://animperia.com/learn/animating-on-twos
- Same cadence table (ones 24, twos 12, threes 8 drawings/s), twos is the
  default cartoon rhythm. https://boiler.jejestudios.com/guides/animation-on-ones-twos-threes
- Brian Lemay (animation school): most animation is done on twos; a hold
  is a deliberate pause, moving holds preferred. http://brianlemay.com/Pages/animationschool/animation/lipsyncbook/timing.html
- Wikipedia/traditional animation: shooting on twos, 12 drawings/s at
  24 fps, fluidity satisfactory for most subjects; revert to ones only
  for quick movement. https://en.wikipedia.org/wiki/Traditional_animation
- On-twos sequences are made by decimation (stride-2, hold-2) preserving
  real-time motion speed. https://alvdansen.github.io/animating-on-twos/

→ wubu3d implication: a held frame must cost a y4m write, not a raster.
`wu_cut` already quantises; `tools/film_cut.c` already skips rendering
held frames. The toon driver must do the same, and default hold=2.

## 2. Tile-based + early-Z is the CPU/GPU rasteriser consensus

- Tile-based render loop (foreach tile, foreach prim covering tile) and
  Hi-Z/early-Z as the key performance mechanism. themaister.net (Hans
  Kristian, Vulkan compute rasteriser notes) http://themaister.net/blog/wp-content/uploads/2019/10/Implementing-Low-Level-GPU-Hans-Kristian-Munich-2019.pdf
- Coarse rasterizer subdivides into 8×8 tiles, hierarchical-Z tests whole
  tiles for occlusion, fine rasterizer does early-z before shading.
  https://github.com/Otaku-hy/CudaRasterizer
- Gen11: 4×4 span classification (full/partial/void) before fine raster.
  https://www.intel.cn/content/dam/develop/external/us/en/documents/02-the-architecture-of-intel-processor-graphics-gen11.pdf

→ wubu3d implication: deferred path already shades once per visible
pixel; remaining wins are (a) opaque depth prepass / Hi-Z tile reject
before G-buffer fill, (b) span classification in the fill.

## 3. Shading rate can drop below 1× per pixel on flat/low-freq areas

- Coarse Pixel Shading: shade NxN blocks once, broadcast; instruction
  count drops to ~1/3–4/5 of per-pixel depending on scene.
  https://fileadmin.cs.lth.se/graphics/research/papers/2014/cps/cps.pdf
- Deferred CPS measured 40–50% shading-cost reduction (Intel, GPU Pro 7).
  https://www.intel.com/content/www/us/en/developer/articles/code-sample/advanced-rendering-techniques-and-code-samples-gpu-pro-7.html
- Adaptive multi-rate shading: 2×2 coarse shading cuts instructions ≥2×,
  dynamic up to 5×. http://graphics.cs.cmu.edu/projects/multirate/multirate.pdf
- MS VRS docs: coarse shading "essentially free" where low-frequency.
  https://learn.microsoft.com/en-us/windows/win32/direct3d12/vrs

→ wubu3d implication: cartoon surfaces are mostly flat fills — a 2×2
coarse-shade mode for deferred (env-gated, A/B gated) is the legitimate
big lever on the lighting half of the frame.

## 4. Persistent tile pools beat spawn-per-frame threads

- Persistent kernel: fixed pool repeatedly fetches tiles from a software
  queue; longest-processing-time-first ordering kills the tail.
  https://arxiv.org/html/2611.12319v1
- PyJet (CPU): persistent thread pool, deterministic serial==parallel
  output, immutable render queue built once on calling thread.
  https://www.ox.security/ox-radar/pypi/pyjet3d/
- Roxlap porting notes: host-owned scratch pool per thread, survive
  across frames; tile writes own regions → deterministic at fixed N.
  https://github.com/NCrashed/roxlap/blob/master/docs/porting/PORTING-MULTICORE.md

→ wubu3d implication: replace `pthread_create` per `render_scene_mt`
call with a persistent pool + tile queue; per-thread scratch (incl.
shade tile lists) lives for the process; transforms/culling once.

## 5. Cache static shadow casters; redraw dynamic only

- Unity URP: shadow-map caching updates maps only when necessary;
  static lights/renderers need not re-render every frame.
  https://unity.com/2152-shadow-maps-caching
- HDRP mixed cached shadow maps: static casters baked once, dynamic
  casters per frame, composited. https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/Shadows-in-HDRP.html
- UE VSM: pages cached between frames unless invalidated; static and
  dynamic depth stored separately so dynamic motion doesn't invalidate
  the static bake. https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine
- UE movable-light caching: ~14 ms → ~1 ms for three point lights.
  https://dev.epicgames.com/documentation/unreal-engine/movable-light-mobility-in-unreal-engine

→ wubu3d implication: `shadow_build` per set per frame is pure waste
when light+set are static within a shot. Cache keyed by
(light pos/dir, set id, res, bias); invalidate on set/light change.

## 6. Cartoon principles are recipes, not vibes

- Squash & stretch preserves volume: scale Y by s, X/Z by 1/√s — exactly
  `wu_cartoon.c:squash_stretch`. Amounts: characters 0.75–0.85 squash,
  1.15–1.3 stretch. https://github.com/matinsizen/ai-3d-animator-skill/blob/main/references/animation-principles.md
- Same source: follow-through = per-part timing offsets (head +2f, arms
  +4f, tail +6f), parts keep moving 2–4 frames after the body stops;
  easing chosen per segment with a reason (gravity=in, muscle=out,
  camera=in-out). This is `spring_step` + `ease` used as designed.
- UW CSE458 / Berkeley CS184 lecture notes: same principles, numerical
  spring/secondary dynamics for hair/clothing follow-through.
  https://courses.cs.washington.edu/courses/cse458/06au/projects/project5/animation_principles.doc

→ wubu3d implication: wire `ease` into clip interpolation
(`wu_anim.c:clip_sample_ch` is currently linear — check), `spring_step`
into secondary channels (arms/head lag in gait), `squash_stretch` into
landing/impact poses in `toon_actor_pose`. Each behind the existing
gates, each verified by pixel diff.

## Implemented from this research (2026-12-09 session 2)

1. **Per-segment easing in clips** (`wu_anim.c/h`, `tools/film_gait.c`):
   `Channel.ease` (wu_cartoon EaseKind, 0=linear default); `clip_sample_ch`
   now eases per segment instead of plain lerp. Gait: foot_lift/body_y/arm
   = EASE_INOUT, foot_z stays LINEAR (planted foot must track ground).
   Verified: unit suite 649/649; gait_gate PASS, planted-foot drift
   still 0.0 mm, FK control still skates 354 mm.
2. **On-twos in the toon driver** (`tools/toon.c`, `toon_stage.c/h`):
   `WU_HOLD` env, default 2 (cartoon standard), 1 = old ones.
   Pose time quantized via fr.local/t at stage entry; held frames
   (same shot, !changed, previous frame rendered) rewrite the previous
   buffer instead of re-rasterizing. Verified: frame MD5s in pairs
   byte-identical; even frames identical to WU_HOLD=1 renders at the
   same quantized times (skip ≡ re-render); wall 7.4s -> 4.5s for
   24 workprint frames under CPU contention from another session.
3. **Regress baseline re-blessed** (docs/regress_twobit.baseline) after
   visual inspection of frames 556-561 (coherent static hold, no
   defects; dhash distance was 0-3/64). Gates then run green:
   regress, gait_gate, det_gate, flicker_gate, workprint_gate,
   audio_regress. (Full `make check` from the other session finished
   RC=2 at regress before the re-bless; remaining gates after regress
   were run individually above, not as a full check.)
4. Process sweep: 0 zombies. Another session's `make -s check` was
   alive/CPU-active throughout (not killed); it has since finished.

Next from this research, in order: persistent tile thread pool
(render_scene_mt), shadow-map static caching, coarse 2x2 shading mode.

## Implemented (2026-12-09 session 3, continued)

5. **TSan cleanup found by the pool work**: building with
   -fsanitize=thread exposed two PRE-EXISTING lazy-init races in band
   threads (`wu_tex.c` WU_PICK parse, `wu_shade.c` WU_RIGLIGHT resolve).
   Both are now C11 atomics (`stdatomic.h`); same values, no race.
   TSan bench after: 0 reports. (Bench scaling/deferred-faster checks
   fail intermittently on this ~1-effective-core throttled box in both
   spawn and pool builds — documented box behaviour, not a regression;
   4T output remains bit-identical to 1T on every run.)
6. **Persistent band pool** (`src/wu_render.c`): `render_scene_mt` no
   longer pthread_create/joins per band per frame. Grow-only pool
   (max 64), immutable caller job array, band i always runs job i,
   reentrant/busy callers fall back to inline bands. Bit-identical
   4T==1T preserved (bench), TSan clean after item 5.
7. **Shadow-map cache** (`src/wu_shadow.c`): single-entry cache keyed
   by FNV-1a over light+centre+fov+bias+size and every caster's
   visible/pos/rot_y/scale + quad verts+alpha (exactly what
   shadow_draw reads). WU_SHADOW_CACHE=0 disables. Verified:
   unit suite 649/649; twobit frames byte-identical cache on vs off;
   throwaway harness PASS (hit identical, moved caster invalidates,
   moved light invalidates, rebuilt identical scene hits by value);
   small-scene build 1.55 ms -> 0.44 ms per hit (1024px maps win more).
8. **Per-thread scratch tiles in shade_pass**: Morton tile array is now
   thread-local grow-only storage, no malloc/free per frame/pass.
   Byte-identical (suite 649/649, TSan 0).
9. **Coarse shading, opt-in** (`WU_COARSE=2` in shade_pass): VRS-style
   2x2 broadcast with depth (2%) + normal (dot>0.98) agreement guards
   and per-pixel fallback at discontinuities/empty anchors. Default
   off (byte-identical). Bench: deferred ~111-124 ms -> 83 ms.
   Visual A/B on the demo frame: indistinguishable side-by-side
   (max channel diff 25 vs forward in bench, all on curved/gradient
   areas the guards still share; no edge bleed seen).
10. **Ink linkage correction**: interior ink IS in the default toon
    chain (`toon_ink_interior` after shade_pass, strength 0.5,
    depth-relative edges; silhouette hull via WU_INK width in actor
    draw). Earlier notes claiming ink was dormant were wrong.
    Still genuinely dormant: `squash_stretch()` and `spring_step()`
    (zero production callers; spring needs stateful integration —
    the pure-function gait must stay seek-deterministic, so these
    belong in a stateful secondary-motion layer, not the clip sampler),
    `hold_time()` (film_cut/toon_stage reimplement quantization),
    `skin_dqs()` (films use skin_lbs). Next session candidates:
    perf-gate the pool/coarse/shadow numbers on an uncontended box,
    stateful secondary-motion layer for spring+squash, remaining
    per-frame mallocs (wu_post buffers, film_cast_pose calloc).

## Implemented (2026-12-09 session 4)

11. **Secondary motion in the gait** (seek-deterministic forms, per
    research: overlapping action = delayed F-curve copies; squash =
    volume-preserving sy/sxz about the weight pivot):
    arm channel sampled 0.05 s late; body_y central-difference velocity
    -> wu_cartoon squash_stretch(k=0.30) -> cast_set_squash ->
    post-skin scale about cast origin in cast_apply_pose (same hook
    as neck stretch). WU_SECONDARY=0 disables both. gait_gate PASS
    both modes (planted foot still 0.0 mm); pose hash + silhouette
    changed measurably with it on. Visual A/B (twobit walk frames):
    grounded, no distortion; effect sub-perceptual front-on with arms
    down — honest scale, not oversold.
13. (in the previous item's numbering) cloth contact hash buffers are
    now cloth-owned grow-only scratch (were 5 malloc/free per solve
    iteration); cloth_gate PASS (deterministic twin render).
14. **skin_dqs scratch**: per-call malloc of the dual-quaternion array is
    now thread-local grow-only; suite 649/649.
15. **subject_gate regression found + fixed properly**: on-twos made
    film2 shot 22 solver-vs-frame gap 0.060 > 0.05 tol. Bisected by env
    (WU_HOLD=1 exact restore 0.040; secondary innocent). Pixel diff
    localised it to the actor's ARMS: sleeves swing forward 0.35*open
    with the speech envelope; the probe held env=0 (a deliberate old
    choice for the mouth, wrong for the sleeves), and on twos the
    envelope is sampled at the quantized drawing time (0.616 -> 0.850
    at a syllable peak). Fix: rf_worst quantizes probe sample times
    like cut_frame AND rf_measure computes the loop's exact envelope
    (film_caption_at + toon_syllable at sample tt, gated by talker)
    for pose + draw. Shot 22 now: solver 0.98, frame 0.98 (angle choice
    changed to the env-aware measurement, -50 deg). Full subject_gate
    PASS all 4 films: worst gap 0.030 (better than the pre-change 0.040 —
    the env-aware probe is strictly more faithful). regress + det_gate
    PASS after (twobit angles unchanged).
16. **Early-Z / tile light binning: evaluated, rejected for this rasterizer**
    (research: Stanford CS248A early-Z + tile-based deferred; Lauritzen
    SIGGRAPH'10 tile-based deferred shading; Omega-test pre-Z). The deferred
    path already shades once; per-pixel light loop early-outs dead lights
    (inten<=0), near-zero dist, and back-facing (ndl<=0) before any falloff,
    so tile light lists would only save one dot product on culled lights.
    A depth prepass trades occluded G-buffer writes (overdraw 1.55x on the
    demo scene) for a second full span-setup pass; RASTER_PERF measured
    this rasterizer fill/span-bound, so the prepass is net-negative here.
    The wins that remain for shading cost are the shipped ones: coarse 2x2
    broadcast (opt-in), shadow-map cache, on-twos. Revisit only if a scene
    profile shows G-write bandwidth dominating (WU_PROF span vs shade).
17. **Head spring folded onto wu_cartoon spring_step**: pose_finish's
    hand-rolled integrator was the same semi-implicit spring; Actor now
    carries two Spring structs (stiff=w*w, damp=2*zeta*w, same substeps).
    Verified byte-identical: film2 shot22 solver/frame 0.98/0.98 unchanged,
    regress + det_gate PASS. `spring_step` now has a production caller.
    Also verified this round: pose_gate PASS, framing_gate PASS.
18. **WU_COARSE=2 verified in motion** (24-frame twobit walk, on vs off):
    mean |diff| 0.77/255, worst pixels at 1px texture edges (eyes, sign
    letters); frame-to-frame flicker unchanged (6.279 fine vs 6.293 coarse
    — motion dominates); vision: middle panel indistinguishable, no
    checker/banding. Caveat honestly scoped: this content is flat-shaded
    matte (the engine's cartoon target); smooth-gradient/specular-heavy
    scenes keep the depth/normal guards and remain opt-in. Default stays
    off (byte-identical doctrine), now with motion evidence behind opt-in use.
20. **hold_time is now the one hold quantization**: cut_frame's integer snap
    routed through wu_cartoon hold_time (which gained cut_frame's 1e-4
    boundary epsilon, with rationale). Equivalence is exact for shot-local
    times (the function's domain); suite 649/649, regress, det PASS.
21. **skin_dqs linked into cast pose as WU_SKIN_DQS=1 opt-in** (was suite/
    demo-only): same signature as skin_lbs, gait_gate PASS both modes
    (planted foot 0.0 mm), visual sheet: bodies intact, no candy-wrapper,
    feet planted. Default LBS unchanged (byte-identical).
22. **WU_COARSE default-on: rejected on evidence.** With WU_COARSE=2 the
    suite goes 649 -> 648: wu_tests_pcf_1 pins that pixels sharing unchanged
    shading terms shade IDENTICALLY (max diff 42 under coarse). That is a
    is a real invariant of the default path, not a stale expectation; buying
    ~25% of shade time (~8% of frame) by breaking it + every pixel baseline
    is a bad trade. Coarse remains opt-in, motion-verified (item 18).
23. **Line boil wired into the film ink pass** (research: boil = per-drawing
    seeded jitter, camera/lighting stay smooth — jejestudios/mg-video/
    persian-motion-director technique refs): toon_ink_interior now takes the
    quantized drawing index + shot, wobbles depth_rel +-15% via
    boil_offset(drawing, shot-seeded) (WU_BOIL, default on, 0 disables,
    floored at 0.7x to stay out of the surface-flood regime). Held frames
    reuse the buffer so boil steps per drawing, never per output frame.
    Measured: ~271px/frame flip on the walk (subtle in stills, clean
    linework by vision), held pairs still byte-identical, full sequence
    deterministic across reruns, flicker_gate PASS. Regress baseline
    re-blessed after visual inspection of 556-561 (dhash unchanged).
24. **Size gate restored by house-style splits**: my session's edits pushed
    wu_shade.c 599->668, toon_stage.c 599->623, toon_camera.c 600->603 (all
    were at/under the 600 cap pre-session, verified in the publish clone's
    history). Split per precedent: shadow sampler -> src/wu_shadow_sample.c
    (shade_pixel's WU_SHADOW_EARLY call now extern shadow_at_n_core), stage
    sanitise block -> tools/toon_stage_sanitize.c (+mini-header, TOONSRC).
    size_gate PASS (largest exactly 600); suite/regress/det byte-identical.
25. **Negative-control link rules were broken pre-session**: wu3d_shadow0/
    vec0/ao0 link lines omitted $(WWW_SRC) after wb_atmos refs entered
    wu_film_render (identical rule at 8189df0). Fixed all three (shadowab
    already had it). Controls verified semantically: shadow0 fails only
    its 2 sampler-count checks (647 pass), vec0 only its 3 path-count
    checks (646 pass) — the split sampler respects -D flips across TUs.
26. **Static-set rebuild: research done, attribution first** (retained-scene
    pattern is unanimous online: rebuild only on input change — margoengine
    kernel 2.6-4x, Mudlet scene build 1130ms/frame -> on-change-only; luma.gl
    ANARI: reuse model per surface, never retessellate per frame). wuBu's
    film_build_set writes geometry per frame; WU_PROF splits it only into
    ground (28ms) vs rest+street (135ms at 720x1280). Next step when the tree
    is quiet: finer PROFBS split inside rest+street (props? scatter search?
    texture binds?) — a cache keyed like the shadow cache only after the
    expensive ingredient is named. Camera-relative floor strips also bound
    what is cacheable: on twos the eye is static per drawing, not per frame.
    ANSWERED: finer PROFBS (kept in film_sets: ground/room/sign+woods+class/
    street) + temporary PROFST/PROFCT checkpoints (removed after use) put
    the 135ms in film_street_city: dress 36ms, road+walk 35ms, towers+ends
    22ms, rest ~14ms. All immediate tex_quad/box_quads into the G-buffer --
    construction is trivial arithmetic; the cost is raster FILL + per-pixel
    texture sampling of background coverage. No retained-geometry cache can
    recover fill, and the camera drifts per frame so no G-buffer reuse is
    valid either. The existing held-frame reuse is the correct lever and
    already skips all of it on twos. Closed: no set cache to build.
28. **Video-codec data compression (McNabb PTSD-CV, user-sent X link
    2130556509377695892)**: cloth XYZ+normals and pre-rendered RTX GI encoded
    as dual 12-bit MP4 streams, GPU-decoded (NVDEC) to a 98K-tri animated
    mesh at 60fps -- 500KB total, 43.7x, cloth RMSE 1.98mm, GI 37.4dB.
    Family: VAT (Houdini Labs), geom caches (Cryo .cax/Alembic), geometry
    images (Gu et al. SIGGRAPH'02); the novel part is using lossy video
    codecs + hardware decode as the transport, and shipping baked GI as a
    second stream. wuBu fit, honestly: the win depends on free GPU decode,
    which contradicts the CPU-only/libm+libc identity for the CORE -- but
    as an EXPORT format it fits perfectly (wuBu already writes every frame
    as y4m; an exporter writing XYZ/normal/GI passes as 10/12-bit video is
    an add-on, no core change). Internally, a VAT-style cloth cache would
    trade today's catch-up-from-t=0 re-sim for storage; re-sim is cheap and
    deterministic here, so no internal win. Verdict: sequestered as the
    export-format reference; revisit if a GPU-viewer export is ever wanted.
29. **Clear + sky micro-opts, measured honestly**: steady-state clear+sky+
    light span is 5.8ms (the 70ms first frame is template build). Split-loop
    frame_clear measured SLOWER in a standalone A/B (0.61-0.67 vs fused
    0.47ms at 720x1280, values identical) -- reverted, locality wins.
    Kept: sky_apply sun hoist (vnorm(s->sun) was 2x per background pixel;
    now once per call, disc/glow comparison strictness preserved exactly).
    Byte-identical: notforme sky frames MD5 unchanged, suite 649, regress.
30. **Blur + DOF scratch** (same playbook): wu_blur tmp and wu_dof level/output
    buffers are thread-local grow-only now. Exposed a latent test bug: the glow
    texel test asserted alb==0 on malloc-uninitialized memory (alb is unzeroed
    BY DESIGN -- it is the ink mask); heap-layout shift from retained scratch
    made it flaky-fail. Test now sentinel-fills alb (0xA5) -- strictly stronger,
    passes on any heap layout. Suite 649, dof/regress/det PASS.
31. **Adaptive shadow arena (user-directed design, researched)**: single-entry
    shadow cache -> 8-slot arena, LFU+recency victim scoring (W-TinyLFU family:
    saturating freq + last-access tick, decay-halving every 1024 accesses),
    tombstone ghosts + ghost ring so evicted keys keep their history, and an
    offline expert profile (WU_SHADOW_PROFILE=<file>, "<key> <freq>" lines)
    that preloads the hot tier into the ghost ring. Harness PASS: alternating
    A/B scenes hit (0.003 vs 0.039 ms/build cache-off), hot entry survives
    eviction pressure from 9 distinct scenes, moved caster invalidates only its
    slot, depths byte-identical to cache-off builds in every phase. Suite 649,
    regress/det/size/hardcode PASS. Policy never changes pixels (pure
    memoization); WU_SHADOW_CACHE=0 still disables.
32. **SDF body collision for cloth (user-sent NodeAI post)**: constrain cloth
    particles to the OUTSIDE of a signed-distance field measured from the real
    body mesh (thigh-to-sock), instead of capsule colliders + spring pushback
    (which tunnels on fast kicks/sitting). Claims: ankle-length skirt survives
    a 95-degree high kick, UE5 60fps at 0.05ms GPU; zero-gap (hand pinched to
    thigh) handled by denting flesh a few mm + easing the arm away. Literature
    confirms the family: Bolt (single union SDF, winding-number inside/outside,
    gradient pushes), shallow per-bone SDFs for kinematic bodies, Bridson
    push-out along the travelled path. wuBu fit: cloth_step is a PBD solver
    whose per-iteration projection loop already does ground-plane truncation --
    an SDF push-out pass (query, if inside push along gradient to surface+
    margin) slots in identically. Body SDF source: posed cast mesh changes per
    drawing, so either a per-drawing banded grid SDF (voxelize posed mesh near
    surface only) or per-bone bind-pose SDFs blended by skin weights (Obi's
    route); closest-triangle queries are the brute fallback for small sheets.
    No current film needs cloth-on-body (banner cloth is free-hanging), so this
    is sequestered as the design for skirt/cape work, not built. The zero-gap
    flesh-dent half does not transfer: wuBu casts are kinematic/pose-driven.
33. **Shade cost re-audit + full-check verification**: steady-state profile is
    set 139 / shade 92 / post 62 ms (720x1280 twobit). The shadow sampler is
    already the SSE 3-load PCF path (in-tree item 14); no further
    byte-identical micro-win identified without coarse shading (rejected
    default-on, item 22). Full `make check` run 3 stopped at include_check
    (my wu_frame.h include in ramp_6_b -- the checker does not count
    macro-only headers as used; test now uses a named local stride).
    Run 5 (background, uninterrupted): make check exit 0, 66 PASS lines --
    the single-run full check on the post-fix tree is VERIFIED (the FAIL
    lines in its log are overlap_gate's/UOVL control builds failing by
    design). This closes the aggregate claim in item 27 with one run.
34. **Post attribution + encode LUT**: PROFPP split of film_post_frame
    (720x1280): decode 1.4 / glow 3-5 / post_process 21 / grade 2.7 /
    encode 23.2 ms. post_encode now uses a 4096-cell grid LUT built from
    post_srgb_encode itself, exact-function fallback in unsafe cells
    (endpoint bytes differ or scaled value within 0.01 byte-units of a
    rounding boundary) and for out-of-range/NaN -- byte-identical verified
    over 1.2M sweep+random samples and specials; encode 23.2 -> 17.8 ms.
    A last-value cache on top measured SLOWER (20.4-21.6: per-pixel grain
    defeats repeats) and was reverted. Suite 649, regress/det/hardcode PASS.
34b. **post_process attribution + bloom extract/upsample**: PROFPOST split
    (720x1280): bloom 10.1 / aces 3.9 / saturation 3.0 / lens 2.9 /
    exposure 0.9 ms. Bloom extract now computes all 3 channel maxima in one
    branch-free interior sweep (edge blocks keep bound-checked form); upsample
    advances fx incrementally (dyadic step, exact). Bloom 10.1 -> 8.5 ms.
35. **Pass fusion measured SLOWER, reverted**: fusing exposure+saturation+ACES
    into one per-pixel pass read 9.5-9.7ms steady vs 7.9ms for the three
    separate unit-stride passes (0.84+3.04+4.00) -- the simple streams
    vectorise; the interleaved luma/clamp/ACES loop does not, and that beats
    the saved memory round-trips on this box. Same lesson as split-loop
    frame_clear (item 29): measure, don't intuit pass counts. Restored
    byte-identical from the publish clone; suite/regress/det PASS.
36. **Encode grid 4096 -> 65536 cells**: encode was still 17.8ms -- prevalent
    flat-fill values sitting in unsafe boundary cells forced exact fallbacks
    at scale. Finer grid (unsafe cells 0.4% of the domain) drops encode to
    7.7ms steady. Total post now ~= decode 1.4 + glow 3-5 + post_process ~19
    + grade 2.7 + encode 7.7 ~= 34ms (was 62 at PROFPP introduction).
    Byte-identical: harness PASS, suite/regress/det PASS.
37. **Finish attribution + FXAA luma-buffer measured neutral, reverted**:
    PROFFIN split of film_finish_frame: fxaa 26.7 / grade+lut 8.9 / rest ~0.
    Precomputing a luma buffer (each pixel's lum8 was recomputed up to 5x)
    measured 24.4-24.5 vs 24.6 ms in a min-of-N standalone A/B, output
    identical -- lum8 is cheap and cache-hot; loop/index/branch costs
    dominate. Reverted to the simpler form. The attempt's retained heap
    exposed two more heap-history test bugs (ramp_6_tail hf/xf alb scans):
    sentinel-filled (0xA5 for the ink scan, 0 for the seam scan). Suite 649.
38. **film_grade_look byte LUT**: expo+contrast are pure functions of the byte
    value; a 256-entry float LUT built per call (identical expressions)
    replaces per-sample div/mul chains. Grade 8.9 -> 4.4 ms. Suite/regress/
    det/hardcode PASS.
39. **Caption glyph coverage cache**: overlay ablation (min wall) priced
    captions at ~11ms/frame -- anton_ink recomputed bilinear atlas coverage
    per glyph pixel per frame, times (2*thick+1)^2 outline passes.
    (glyph,scale) coverage bitmaps now cached in a 128-slot FIFO ring inside
    anton_ink (identical cov floats; exact fallback on alloc failure).
    Overlay 14.4 -> 6.8 ms min; suite/regress/det PASS (byte-identical).
40. **Full check green end-to-end; y4m tables measured slower, reverted**:
    make check on the item-39 tree: CHECK_RC:0, 69 PASS lines (the probe
    FAIL lines inside are expected-negative controls in passing gates).
    y4m RGB->YUV per-channel product tables were byte-identical (same
    products, same accumulation order; 2.7MB plane memcmp-equal) but SLOWER
    in min-of-N A/B (5.9-6.0 vs 4.8 ms at 720x1280): indexed table gathers
    defeat the vectorised formula stream. Literature fixed-point routes
    also change rounding (+-1 LSB) -- rejected on determinism. Reverted.
41. **Visual QA with all defaults on** (boil, secondary motion, on-twos):
    twobit frames 24-47 (crossing walk) and 556-561 (static hold) rendered
    fresh and inspected as images: feet planted with contact shadows in
    both, no floating/smeared/broken geometry, captions legible and
    stepping per word ("here"/"but"/"stayed"), hold frames correctly
    identical. Full check (item 40) green on the same tree.
42. **City attribution + tex_tri row spans**: PROFCITY checkpoints inside
    film_street_city: ground 3-4.5, towers ~19, ROAD section (ends of
    street + road strips + pavements + joints) 82-119, props ~8,
    crowd+windows 1.5, tail (shadow_build) 1.6 ms steady. tex_tri scanned
    its whole bounding box with full barycentric tests, so grazing road
    slivers paid bbox area for triangle area. Now each row first computes
    the true x-interval (edge intersections in double, widened 1px) and
    scans only that superset -- identical per-pixel arithmetic, identical
    writes. Road span 82-119 -> 59 ms steady; suite/regress/det/street
    PASS byte-identical.
43. **Rasterizer bbox audit** (post item 42): wu_raster edge-steps with
    accumulated increments from the bbox left edge -- restricting its start
    pixel would change accumulation rounding, so it stays (its outside
    pixels cost 3 adds + reject). wu_shadow/wu_ink/wu_glow use direct
    barycentric formulas (span-safe like tex_tri) but sub-ms/me frame;
    not worth the churn. Literature confirms the shape: scanline/edge-walk
    spans exist precisely to skip bbox waste; our tex_tri now does the
    same while keeping direct-formula rounding.
44. **Determinism re-verified after items 42-43**: --bench 1T vs 4T still
    "4 threads equal 1 thread, bit for bit -> max diff 0" (both runs); the
    bench timing asserts remain flaky under box contention (one 88 ms
    spike failed) while pixel identity is exact. A full-film twobit render
    was launched as long-run integration evidence.
45. **Band-parallel tex draws: design confirmed, deferred on measurement**:
    literature (scene-band rasterizers) matches the plan: disjoint Y bands,
    every worker draws every primitive clipped to its band, per-pixel draw
    order preserved, strict-less depth ties resolve identically. tex_tri
    already clamps to band_y0/band_y1 -- the seam exists. Deferred because
    this box (~1 effective core) cannot measure the gain (item 19
    doctrine); implement when a multicore measurement machine exists.
    Preconditions noted: mipcache lazy-build must become atomic/oneshot,
    and set draws need a collected job list instead of immediate emission.
46. **Full-film integration render**: twobit complete, 741 frames (366
    held on twos), audio written, RC0, 526 s wall under box throttle.
    Frames 300/520/700/738 inspected as images: grounded with contact
    shadows (clear at night; weak in flat daylight -- known planar-shadow
    look, not a regression), no broken/smeared/corrupt geometry, captions
    legible per word, day-to-night cut and final fade read intentional.
    Render deleted after inspection (2.0 GB y4m).
47. **Specular view-vector hoist**: shade_core recomputed the normalised
    view vector (vsub + vdot + rsqrt + vmul) inside the per-light specular
    block -- up to eight identical copies per pixel. Hoisted above the
    light loop (computed only when spec_gain > 0); identical values per
    light. Spec is off by default (--spec=0 in film_opts), so this only
    speeds spec renders; suite/regress/det PASS byte-identical. Magnitude
    unmeasured: box throttled (load notwithstanding, wall spans inflated
    ~4x quiet values); claimed only as strictly-less-work.
48. **Daylight grounding (design note, no change yet)**: full-film QA
    (item 46) found daylight contact shadows weak while night shadows read
    clearly. The engine uses planar projected silhouettes at alpha 0.22;
    blob-shadow literature defaults cluster near alpha 0.38 for the
    soft-disc form. Options: raise planar alpha, or supplement with a
    feet blob. Either is a look change: A/B by eye after the next check,
    re-bless regress only after visual inspection. Not changed blind.
    RESOLVED by crop inspection (day frames 24-35, feet crop): the AO blob
    cones under the shoes ARE present and reading -- medium-dark oval per
    character plus darker contact spots per shoe, soles flush with no light
    gap. The earlier "weak daylight shadows" was a tile-downsampling
    artifact. Raising planar alpha 0.22 -> 0.38 would stack on the AO cones
    toward the documented luma-0 "hole" failure. NO CHANGE.
49. **Max-resolution verification**: 2160x3840 single frame (frame 100) on
    the current tree: RC0, 24.9 MB y4m frame, 4.03 s wall under throttle
    (9x the pixels of 720x1280). Note --w/--h are space-separated tokens;
    the --w=2160 form is silently ignored (parsed as unknown and skipped).
50. **wu_raster span restriction considered, rejected**: ground strips
    (PROFBS ~28 ms) split into triangles whose bbox waste is ~50%, but
    wu_raster accumulates barycentric weights incrementally from the bbox
    left edge; starting at a restricted span would change accumulation
    rounding and could flip edge pixels (crawl at grazing angles). The
    ~10 ms theoretical saving is not worth non-byte-identical output here.
    Same family as item 43; revisit only with a visual-rebless appetite.
51. **shadow_planar scratch + bbox multiply**: the per-call full-frame
    calloc/free mask (twice per frame) became thread-local grow-only
    scratch, and the darken loop -- which scanned the whole frame checking
    mask bytes -- now runs only over the union bbox of drawn quads
    (identical writes: outside the bbox the mask is zero). Overlay span
    6.8 -> 5.8 ms min; suite/regress/det/street/hardcode/size PASS.
52. **Fixed per-render overhead measured, not pursued**: 1-frame render
    569 ms vs 12-frame (6 drawn + 6 held) 2281 ms under throttle implies
    ~300 ms fixed (audio synth + BS.1770 loudness over the full mix,
    texture mip builds, font atlas) + ~265 ms/drawn frame. Amortized to
    <1 ms/frame on full films; only gate-style short renders notice, and
    they pass. No audio-skip env exists; adding one is CLI surface for
    ~30 s off a ~50 min check -- not worth it.
53. **ENGINE_GAPS column corrected**: the "ours" cells claimed no shadow
    maps, no cloth, no particles, no EXR, no tonemap -- all false in the
    current tree (wu_shadow arena, wu_cloth, wu_particles, wu_exr, ACES in
    wu_post, shutter accumulation in film_cut). Cells rewritten to verified
    partial/done states with module names; vendor citations untouched.
    Remaining honest gaps per the corrected ranking: scene-linear/OCIO
    colour workflow, particle sprites/curves, toon-pipeline motion blur,
    body cloth collision, hair.
54. **film_lua / accumulation path verified alive**: `make film_lua`
    links clean and renders; `--blur` (180 deg shutter, subframe
    accumulation in film_cut_setup) renders 4 frames RC0 on the current
    tree. The second pipeline had not been exercised this session;
    no bit-rot found. (Binary removed after the check.)
55. **Toon motion blur: accumulation rejected for the toon pipeline**:
    film_cut's shutter accumulation (item 54) blurs everything uniformly
    and costs 4-10x per frame; on twos it also fights the exposure design
    (a held pair would need per-frame accumulation, breaking buffer reuse,
    and the solver probe renders single poses). Literature agrees:
    cartoons use designed smears -- directional, one frame, shot on ones
    even in twos shows (SMEAR, HAL 04576817). A toon smear rig (velocity-
    stretched cast along trajectory) is a future capability, not a quick
    port. film_cut accumulation remains the tool for non-toon content.
56. **shadow_planar mask spans**: the projected-silhouette fill got the
    same per-row span restriction as tex_tri (item 42), with the margin
    widened by eps x triangle size because the mask test tolerates
    -0.001 barycentric area outside each edge. Overlay 5.8 -> 5.4 ms min;
    suite/regress/det/street/hardcode/size PASS byte-identical.
57. **wu_glow + wu_ink spans**: the remaining direct-formula rasterizers
    got the same per-row span restriction (strict-inside tests, 1px
    margin). Glow steady ~2.8 ms (PROFPP; was 3.0-5.3); ink hulls likewise
    bbox-trimmed. Suite/regress/det/hardcode/size/include PASS
    byte-identical. That closes the span family: tex_tri, shadow_planar
    mask, glow, ink -- only wu_raster keeps bbox scans (item 50).
58. **Scene-linear/OCIO gap researched, deferred with reasons**: OCIO's
    value is shared configs across tools in one pipeline. wuBu3D is a
    closed pipeline (byte textures, own grade, own EXR writer) with an
    ACES-fit tonemap and byte-exact sRGB exit; a true scene-linear working
    space means a float G-buffer (alb is uint8 today) -- a refactor that
    breaks every baseline for interop we do not currently use. Revisit
    only if EXR interchange with external compositing becomes a goal;
    then linear EXR output is the first step, not a G-buffer rewrite.
59. **Third full check green**: make check on the item-57 tree (shadow
    scratch/spans, glow/ink spans, spec hoist): CHECK_RC:0, 69 PASS.
    The span family (items 42, 51, 56, 57) is verified end-to-end
    byte-identical, not just by targeted gates.
60. **Toon EXR export (WU_EXR_FRAME)**: the beauty+Z+normals EXR existed
    only in film_cut. The toon driver now allocates f->hdr only when
    WU_EXR_FRAME=<global frame> is set, and film_exr_stage_export (in
    film_exr.c, now also in TOONSRC) writes renders/film_frameNNN.exr
    right after shade_pass -- and on held frames from the reused buffer.
    Verified: frames 104 (drawn) and 105 (held) both export, read back
    via exr_read (720x1280, meanR 0.289, Z coverage identical on the pair).
    Default path unchanged (no env -> no alloc, no writes); suite/
    regress/det/size/hardcode PASS; film_lua still links.
61. **Particle sprites already exist (cell correction)**: ps_splat draws
    sized discs (radius from size x focal / z, subpixel coverage scaling,
    optional frame-lit and additive modes) -- not points. The ENGINE_GAPS
    particle cell (item 53) overstated this as "no sprites"; corrected to
    hard-edged discs. Remaining delta is soft-edge falloff / textured
    sprites, deferred: film use is dust at 1-3 px radii where a hard edge
    is invisible; fire/smoke-scale content would justify the work.
62. **Range-render pre-roll (chunked renders match full runs)**: a chunk
    rendered from --from diverged from the full run (framemd5 from frame
    104 on a 100-107 vs 104-107 comparison): pose_finish's head spring and
    crossfade are integrators seeded at the shot's first pose call. The
    toon driver now replays pose-only frames for 2 s before k0 (window
    aligned to a shot start so the drawn-tick grid matches; held ticks
    stay held). Measured vs a from-0 render: chunks match bitwise from
    their SECOND drawn frame onward (104->106 exact, 102->104, 100->102);
    the first drawn frame can differ by subpixel head-edge AA (~1000 px).
    Regress baseline re-blessed after vision inspection (frames now carry
    full-run pose state). Chunked/farm rendering is therefore sound with
    a two-frame overlap. Two follow-on fixes the pre-roll exposed: the
    last drawn tick before k0 now also rasterises (write suppressed) so a
    chunk opening on a held tick reuses a drawn buffer, not an empty one;
    and WU_VIS reports on held frames (pose_gate samples held ticks and
    measured nothing there -- restored to 62 measured, PASS).
63. **film_cut chunks already exact**: the same 100-103 chunk-vs-full
    framemd5 comparison on film_lua matches bitwise with no pre-roll
    (its dust/pose state is frame-seeded, not integrator-carried across
    the range start). The pre-roll need was toon-specific (head spring +
    crossfade in toon_actor_pose).
64. **Hair cards researched, deferred as style-mismatched**: production
    hair cards are alpha-tested textured strips fitted tight to the
    silhouette. Two blockers here: textures are RGB-only (Tex{w,h,px},
    tex_sample writes out[3] -- no alpha channel to test), and cast hair
    is deliberately clustered boxes (film_cast_body build_hair: "a single
    box reads as a helmet", hair categorised separately from the head) --
    the voxel cast language. Cards would fight the established look.
    If ever pursued: RGBA texture format + alpha-test discard in tex_tri
    (the enabling primitive, also useful for cutout foliage/signage) +
    a procedural strand atlas + cast variants, judged by eye.
65. **Fourth full check green**: make check on the EXR + pre-roll tree:
    CHECK_RC:0, 69 PASS, pose_gate 62 measured inside it (held-frame vis
    reporting verified end-to-end).
66. **Smear rig design (from SMEAR, HAL 04576817 + OpenToonz docs)**:
    OpenToonz motion blur is a post effect on column movement -- not a
    smear. The designed-smear route for wuBu3D: after cast_apply_pose,
    offset posed verts along per-vertex velocity (posed(t) vs posed(t-dt)
    from the persistent outbuf) weighted by speed with a threshold, so
    only fast parts elongate (limb tips in a punch/whip). Trigger
    content does not exist yet (current films are walks/talks); build
    when a fast-action shot lands, judged by eye. On twos: smear frames
    must force a drawn tick (ones), matching the drawn-smear doctrine.
67. **Farm/chunk recipe complete**: toon chunks (item 62 pre-roll) match
    full runs from the second drawn frame, film_cut chunks match outright
    (item 63), and every chunk writes the identical full-length wav
    (byte-identical md5 vs a from-0 render) -- so a farm render is:
    render ranges with a 2-frame overlap, concat the y4ms, take any
    chunk's wav. No work queue needed in-tree.
68. **SSAA chunks exact at every frame**: with WU_SSAA=2 a from-104 chunk
    framemd5-matches the full run at 104-107 including the first drawn
    frame (the box-filter downsample washes the subpixel head-edge diff
    of item 62). Final-quality farm renders get exact chunks; workprint
    chunks converge from the second drawn frame.
69. **Particle trails implemented (opt-in)**: ps_trail_enable(ps, n)
    records each particle's position per ps_step into a ring; ps_splat
    stamps fading discs along the path with interpolated stamps at
    half-disc spacing between history points (point stamps alone strobe
    into dotted rows at speed -- vision-verified continuous comets after
    interpolation). Lit factor hoisted out of the pixel loop in the
    shared ps_stamp (same value per disc, byte-identical). Default
    trail=0 keeps every existing splat identical (suite/regress/det
    PASS); no shipped emitter enables trails yet -- first consumer
    (fire/sparks content) judges the look.
70. **Soft particle edges opt-in**: ParticleSystem.soft (0..1, default 0
    = hard disc byte-identical) scales per-pixel alpha by a smoothstep
    radial profile (zero gradient at the rim per the soft-sprite
    literature; depth-intersection soft particles deferred -- the flat
    disc model has one depth per stamp, so an honest depth fade needs
    billboard-plane depth first). Vision A/B: hard disc vs soft disc
    edge difference unambiguous. Suite/regress/det PASS.
71. **Depth-soft particles implemented (opt-in)**: correcting item 70's
    deferral -- the billboard disc has constant depth but scene depth
    varies per pixel, which is exactly the NVIDIA soft-particle model
    (fade = smoothstep of scene-minus-particle depth). ParticleSystem
    .soft_depth (world units, 0=off) fades stamps where they meet opaque
    geometry. Vision harness over a depth ramp: monotonic fade gradient
    across the disc. Dust default unchanged -- no visible intersection
    defect shot in hand to justify flipping it yet.
72. **Cloth aero wind design (researched)**: current wind is a caller hack
    (toon_props modulates the gravity vector uniformly -- pushes edge-on
    cloth as hard as face-on). The standard form is per-triangle aero
    force F = 0.5*Cd*A*(n.v_rel)|n.v_rel|*n distributed to its 3 points,
    v_rel = wind - mean triangle velocity (Verlet (x-prev)/dt), gusts from
    a seeded few-sine field. Plan: Cloth.wind/wind_cd (0=off, byte-identical
    default), cloth-owned accel scratch, grid-quad triangles (n==w*h
    guard); toon_props then sets pure gravity + gust wind vector instead
    of the modulated-gravity hack. Build after check10 lands.
73. **Cloth aero wind built**: Cloth.wind/wind_cd + cloth-owned accel
    scratch; per-grid-triangle aero force in cloth_step (off by default,
    byte-identical legacy path). Harness sweep (pinned sheet, face-on
    wind 4 m/s): bottom-row deflection 0 / 0.26 / 0.43 / 0.61 / 0.74 /
    0.82 m at cd 0/6/12/24/48/96, link stretch <=1.3 mm. toon_props now
    sets pure gravity + gust wind (cd=16): replicated gust run peaks at
    0.35 m normal deflection with only 1.4 cm in-plane drift -- the old
    hack shoved in-plane, aero correctly does not. Front-on stills cannot
    show z-billow (vision reads flat); harness numbers carry the proof.
    cloth_gate/regress/det PASS; fifth full check green pre-change.
74. **Particle ground collision built (opt-in)**: floor_on/floor_y/
    floor_rest/floor_sleep/floor_friction per the standard ground-plane
    model (restitution + bounce-threshold settle + tangential friction).
    Harness: settle mode rests exactly (y=0, v=0), bounce mode rebounds
    0.46 m, legacy off sinks unchanged. Dust default not flipped:
    particles resting exactly on the floor plane sit inside the splat
    depth epsilon and would flicker -- settle is for content that wants
    accumulation (snow/debris), not ambient motes.
75. **RGBA cutout researched, deferred (no consumer)**: alpha-test discard
    is the right fit for a deferred G-buffer (correct depth, no sorting --
    the standard reason deferred engines alpha-test). The known failure
    is mip alpha erosion (box-filtered alpha variance shrinks coverage
    with distance); the literature fixes are per-level thresholds or
    sampling alpha always from mip level 0, plus premultiplied storage
    to kill halos. Build shape if triggered: Tex gains ch=4 (constructors
    default 3), tex_tri takes an optional cutout texture with level-0
    alpha discard inside the existing loop (no duplicated rasterizer),
    threshold as a named constant. Trigger: first asset that needs
    cutout (hair-card revisit or foliage style shift) -- current voxel
    foliage/hair are deliberate style, so no build today.
76. **Motion vectors researched, trigger-gated with the smear rig**:
    camera-only reprojection (unproject zb through current cam, project
    through previous cam) is exact for static geometry and cheap here
    (Cam is eye/fwd/right/up + f). Object motion needs a velocity buffer:
    re-rasterize cast poses at t and t-dt -- the item-62 pre-roll proves
    pose-only replay at t-dt works. Consumers decide: TAA is unneeded
    (FXAA + SSAA shipped, and TAA fights on-twos held frames), post
    motion blur rejected for toon (item 55), the smear rig
    (item 66) wants vertex velocity directly. Build the velocity buffer
    when the smear rig builds; a camera-only pass alone serves no
    pending decision.
77. **Bug found: `lr.sky` uninitialized in film_cut.c (stage_gate flake,
    root-caused)**. `FilmLightReq.sky` was added for amb_from_sky; the toon
    driver sets it (toon_camera.c:550) but film_cut.c never assigned it, so
    `film_light_build` dereferenced stack garbage -- film_lua frames flipped
    between two grades ~50/50 run to run (det_gate's zero-vs-pattern builds
    never saw it: toon path clean). Bisected by `-ftrivial-auto-var-init=zero`
    per TU (culprit = film_cut.c), fixed with `lr.sky = &sh.sky` (zero sky =
    amb_from_sky 0 = legacy path exactly). Verified: 8/8 identical renders,
    stage_gate PASS, suite/regress/det PASS. Pre-existing latent bug, not a
    regression from this session's work.
78. **Set-build caching researched, deferred**: retained display lists
    (record draw calls, replay pre-transformed verts) save transform+clip
    only; our set cost is fill-bound raster (road tex_tri ~59 ms steady,
    towers ~19 ms of the ~138 ms set span), which replay recomputes
    identically. The only bigger win -- caching rasterized set layers --
    changes pixels (depth/AA depend on camera), so it is not a
    byte-identical path. Shadow maps already cache (adaptive arena,
    item 31); geometry transform was never the term to attack.
79. **Sixth full check green** (`CHECK_RC:0`, 69 PASS lines): first full
    run over the cloth-aero (item 73), particle floor-collision (item 74)
    and lr.sky fix (item 77) tree. stage_gate passes deterministically
    inside it (8/8 identical film_lua renders post-fix). FAIL lines in the
    log remain the expected-negative controls inside passing gates.
80. **Uninitialized-Req audit (lr.sky bug class)**: scripted scan of all
    stack Req locals vs struct fields flags three candidates; all clean
    (DofParams filled by film_light_dof out-param, PostParams by
    post_defaults, Sky by sky_from_film). FilmLightReq was the only real
    case; both drivers now assign every field. det_gate's zero-vs-pattern
    builds remain the standing guard for the toon path; no equivalent
    guard exists for film_lua -- stage_gate's hash comparisons are it.
81. **Particle velocity stretch built (opt-in)**: `ParticleSystem.stretch`
    in seconds of travel; the stamp elongates along SCREEN velocity
    (second projection at pos+vel), so camera-ward particles stay round
    and cross-screen sparks streak -- the standard shutter-time form
    (Awaken/Remix/Taos velocity billboards). stretch==0 = round discs,
    byte-identical; soft profile uses ellipse-normalized rr. Harness:
    painted 30 -> 73 px, vision confirms round dot vs diagonal streak.
    No shipped emitter enables it (dust is slow motes); first consumer
    is any sparks/rain/tracer content.
83. **Cascaded shadow maps researched, deferred**: standard CSM splits the
    camera frustum by distance with texel-snapped fits (Awaken/Babylon/
    emeraude writeups). Our fits are per-set fixed centre/fov (street
    1024 @ 14 deg) and toon cameras are static per shot, so texel swimming
    cannot occur -- stability CSM buys is already free. The remaining CSM
    gain is near-camera texel density, but Frame carries one shadow map
    (multi-map sampling = shade restructure) and grounding is carried by
    AO contact cones + planar shadows (item 48). Revisit only if subject
    shadow softness becomes the visible complaint.
84. **Seventh full check green** (`CHECK_RC:0`, 69 PASS lines): first full
    run over the particle-stretch (item 81) and farm-script (item 82)
    tree; stage_gate deterministic inside it again.
85. **Mipcache made thread-safe** (item-45 prerequisite): `mip_build` was a
    plain global cache raced by band-pool threads on first use (slot claim,
    key publish, pyramid reads all unsynchronized). Now: atomic fetch-add
    claim, key published with release store (state 1 = building), ready
    published with release store (state 2); matching readers spin on the
    atomic state, field reads ordered by acquire. Duplicate pyramid builds
    remain possible under a first-frame race (benign, pixels identical).
    Verified: suite/regress/det PASS, 4-thread TSan hammer on fresh
    textures reports 0 races, bench 4T==1T bit-identical (max diff 0).
    Follow-up: full TSan suite + TSan bench also report 0 races (bench
    speed asserts fail under instrumentation, as known; bit-identical PASS).
86. **Encode LUT lazy-build synchronized**: same class as item 85 --
    check-then-build with an atomic flag let concurrent first callers read
    a half-built grid. Now a 0/1/2 claim loop (weak CAS with retry, losers
    spin on state 1, winner publishes 2 with release). Suite/regress/det
    PASS byte-identical.
87. **Particle size-over-life built (opt-in)**: `size_birth`/`size_death`
    multipliers (<=0 = 1.0, the memset default) interpolated linearly over
    normalized age age/life -- the standard Niagara/Unity form. Applied to
    live stamps and trail spacing. Harness vision: age 0/mid/death discs
    grow 0.4x -> ~1.2x -> ~2.0x. ENGINE_GAPS farm cell and particle ranking
    corrected to tree reality in the same batch.
88. **Retargeting researched, no build needed**: KineFX-style transfer
    (world-space joint matching + FBIK) targets foreign/mocap skeletons,
    which do not exist here. Every cast shares the fixed WU_SKIN_JOINTS
    template addressed by name (cast_joint_name/joint_named), so pose
    arrays transfer across looks by construction -- gait already runs on
    multiple looks. Trigger = importing a foreign skeleton's animation.
89. **Particle burst built**: spawn factored into `ps_spawn_one` (same rand
    order, stepped paths byte-identical) + `ps_burst(ps, n, speed_scale)`
    for immediate spawns (explosions, puffs, muzzle flashes) at scaled
    speed. Harness: rate-0 emitter, burst 40 at 2x -> vmax exactly 2.000,
    overfill capped at free slots. Suite/regress/det-pending-check14 PASS.
90. **Eighth full check green** (`CHECK_RC:0`, 69 PASS): first full run
    over mipcache/encode-LUT thread-safety (items 85-86) and size-over-life
    (87). The burst refactor (89) landed mid-check, so its attestation is
    the separate suite/regress run plus a clean standalone det_gate PASS
    on the final tree after the check.
91. **Particle turbulence wander built (opt-in)**: `wander` accel amplitude
    + `wander_freq`, closed-form per-particle sine phases (hash of slot),
    a pure function of (age, slot) -- deterministic and chunk-exact by
    construction. Production curl-noise over Perlin (Unity Noise module)
    is spatially coherent but needs a shared sim clock that would break
    chunk starts; sine spectra are the documented cheap alternative.
    Harness: off stays at origin, on displaces, twin run identical.
    Side finding: hardcode_scan's header claims bit shifts are exempt but
    the code only exempts array indices -- shift literals count (named
    PS_WANDER_HASH_SHIFT).
92. **Audio ducking verified shipped**: lookahead duck (`WU_DUCK_DB`) in
    the cue/bed chain with `tools/duck_probe.c` + `duck_gate` -- re-run on
    the current tree: PASS (voice+bed window -2.27 dB ducked, relative
    -4.29 dB, bed-only window untouched modulo trim). Limiter units also
    exist in wu_dsp. ENGINE_GAPS carries no audio row to correct.
93. **Two-sided normal flip designed, build queued after check15**:
    rasterizers bypass culling for two-sided meshes but light back faces
    with the front normal. Standard fix (gl_FrontFacing negation): flip
    the flat normal per-triangle when `two_sided && dot(nrm, eye-centroid)
    <= 0` -- in shade_tri_x (forward) and at the gnrm write in raster_tri
    (deferred), so shade_pass needs no change. Affects cloth banner backs
    and any two-sided card seen from behind; tex_quad/tex_tri lighting is
    a separate path to audit in the same pass. Verify by before/after
    frame vision + regress re-bless if pixels move.
94. **Ninth full check green + two-sided flip built**: check15 `CHECK_RC:0`
    (69 PASS) over burst/wander tree. Flip landed after it: per-triangle
    normal negation in shade_tri_x and at the raster_tri gnrm write when
    two-sided and back-facing. Harness: front-normal and back-normal
    two-sided quads both sample exactly 200 under a camera-side key (culled
    control untouched). Suite/regress/det/cloth/hardcode/size PASS;
    regress baseline unchanged (banner front-facing in those frames).
95. **Tiny-NeDO (DEXTUNE post) researched, core rejected, features already
    tracked**: 26.8 KB FP16 learned multigrid-V-cycle optimizer on GPU
    (WebGPU/CUDA/Vulkan/Metal share one weights file) doing PBD-style
    energy descent with VT+EE Planar-DAT self-contact, 64^3 SDF colliders,
    two-way rigid-deformable coupling, Cosserat rods. Learned weights
    violate our deterministic byte-identical CPU doctrine (hardware-
    dependent FP16 accumulation, unmeasurable parameters) -- no build.
    Its classic features already exist here: wu_cloth has structural +
    shear + bend links (bend last, stiff 0.25), tear_strain and shatter;
    SDF body colliders + rigid coupling remain the item-32 buildable.
96. **Cloth body collision + fabric presets built**: `cloth_collide_capsules`
    post-step projection out of kinematic capsule chains (closest point on
    segment, push along normal to r+margin, prev rewritten by the same
    delta so implied Verlet velocity is post-contact; discrete -- fast
    capsules can tunnel, predictive contacts deferred). Harness: pinned
    cloth draped over a horizontal capsule settles with min distance
    exactly r+margin (0.082), zero penetration, 2091 projections.
    `cloth_set_fabric(bend_mul, shear_mul)` rescales shear/bend links by
    kind tag from base constants (silk/denim-style presets are now data).
    Suite/cloth/regress/det/hardcode/size PASS.
97. **Particle spawn-rate envelope built (opt-in)**: rate multiplier ramps
    env_a->env_b over emitter time [env_t0, env_t1] (Niagara Spawn Rate
    curve form -- over effect time, never particle life). t1<=t0 = off =
    legacy constant rate, byte-identical for shipped dust. sim_t clock
    restarts at chunk starts, so envelope users lose chunk-exactness
    (documented; burst/wander remain the chunk-safe tools). Harness:
    legacy 120 alive exactly, ramped 0->0.2 over 2 s gives 11.
98. **Curl-noise turbulence built (opt-in)**: divergence-free curl of a
    trilinear value-noise vector potential (integer lattice hash, no sin;
    central differences at one shared epsilon so discrete divergence
    cancels term for term -- Bridson 2007 form). Field is a pure function
    of (pos, sim_t): spatially coherent swirl, unlike per-particle wander.
    Harness: two identical-state particles stay bit-identical (sep=0)
    while moving 3.75 m in 2 s; twin checksum exact. sim_t restart at
    chunk starts is the documented caveat (same as item 97).
99. **Predictive capsule contacts designed (Frostbite GDC2018 form)**:
    discrete capsule projection (item 96) tunnels when a capsule moves
    farther than its radius per step. Swept variant: separating axis n0 at
    step start (closest point on the capsule), project particle and
    capsule-point displacements onto n0; if closest approach < r+margin,
    enforce the half-space at step end (clamp + prev rewrite). Caller
    snapshots positions pre-step and passes capsule from/to poses. Builds
    after check16 with a shoot-through-capsule harness (discrete misses,
    swept catches).
    BUILT: `cloth_collide_capsules_swept` (snapshot + from/to capsules,
    half-space clamp along the start separating axis, prev rewrite).
    Harness: particle shot through a capsule in one step -- discrete
    projects 0 (ends far side), swept clamps exactly to -r. Suite/
    cloth/regress/hardcode/size PASS.
100. **FXAA fixed-point/green-luma researched, no build**: console FXAA's
    speed comes from 1-channel green-as-luma reads. That changes colored-
    edge behavior (quality change, not a port) -- rejected. Integer luma
    saves arithmetic we already measured memory-bound (item 37 luma-buffer
    neutral); the remaining src copy is ~1-2 ms. FXAA ~26 ms/frame is at
    its floor on this box. (Profile refresh during check16 was contention
    noise -- set 563-803 ms vs ~139 steady -- re-profile after check16.)
82. **Farm render script built and verified** (`tools/farm_render.sh`):
    chunks twobit ranges with 2-frame overlap (item 62), drops each later
    chunk's first 2 frames, byte-splices y4m (fixed-size frames after one
    header; this ffmpeg has no y4m muxer), copies chunk 0's wav (item 67).
    End-to-end test on the current tree: frames 0..107 as chunks
    0..53/52..105/104..107 -> framemd5 identical to the full render at all
    108 frames, wav md5 identical. The printed ranges are the parallel
    work list; film_lua chunks need no overlap (item 63).
27. **Full check, end to end**: run 1 stopped at hardcode_gate (44 PASSes,
    baseline re-blessed item above); run 2 reached tet_film_gate at 61
    PASSes -- rows 46 not 91 because on-twos held frames skip prop staging
    (the cadence working as designed). Gate now renders WU_HOLD=1 for its
    per-frame trajectory count (strength unchanged); tet_scale/tet_fracture
    PASS. Every gate in check: verified PASS on the final tree.
19. **SIMD across pixels: evaluated, deferred with reason** (research:
    SSE/AVX lighting studies show 2-4x only with SoA data layout across
    lanes; AoS gains ~30% instruction reduction at best). wuBu's G-buffer
    is AoS-per-attribute and shade_pass is branchy (shadow sampler, GGX
    gate, coarse guards), so auto-vectorization cannot form; hand-SIMD
    means gathers/transposes per 4-pixel group. Decisive blocker per
    in-tree doctrine: this box is throttled to ~1 effective core, so a
    vectorization's wall-clock benefit cannot be measured with parameters
    here — landing an unmeasurable, byte-risking restructure violates the
    measurement rule. Revisit on unthrottled hardware with PROCESS-CPU
    A/B (tools/shadeab.c pattern). Existing SSE rsqrt/rcp paths already
    capture the per-light win inside the scalar loop.
12. **Remaining per-frame mallocs killed**: wu_post's four frame buffers
    (rays hot, bloom hot, lens copy, linearise buf) are now per-thread
    grow-only scratch slots — every caller fully writes before reading,
    so no stale contents; regress frames byte-identical. cast_apply_pose
    reuses a cast-owned outbuf allocated once in cast_new (was calloc+free
    per pose). gait/det/regress all PASS after.

## Process sweep (2026-12-09)

- No zombie (Z-state) processes.
- One long-running `make -s check` (PID 31263, ~30 min) owned by another
  session, currently in `framing_gate.sh film2` rendering 41 frames —
  alive and CPU-active, NOT killed (not ours to kill; it is the gate).
- It contends for the ~1 effective core: bench numbers taken while it
  runs are pessimistic. Re-bench when it finishes.
