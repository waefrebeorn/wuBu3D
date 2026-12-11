# wubu3d orientation — verified 2026-12-09

> Addendum (later same day): easing per clip segment, on-twos holds
> (WU_HOLD, default 2), persistent band thread pool, shadow-map cache
> (WU_SHADOW_CACHE), per-thread shade scratch, opt-in coarse shading
> (WU_COARSE=2), and two TSan race fixes landed — see
> `docs/RESEARCH_FRAMERATE_CARTOON.md` "Implemented" items 1–9.

One engine, three entry stacks, and a gap literature that no longer matches the
tree. This file is the map as measured this session (`./wu3d`, `./wu3d --bench`),
not as the older docs describe it.

## What it is

A general C11 CPU **video** renderer: `Frame.w/h` is resolution, the `WuCut`
shot list is length. No GL/Vulkan/driver — `ldd wu3d` = libm + libc only.
Offline-first: every frame must survive a pause. Realtime/interactive use is
not currently met (see Framerate) and is not what the code optimises for.

Verified this session:

- `./wu3d` → **649 passed, 0 failed**
- Bench, 540x960, 41 prims, 20 frames: forward 176 ms/f, deferred 124 ms/f
  (4 threads; 236/180 ms at 1 thread). Raster+lighting split ≈ 64+61 ms.
  Overdraw 1.55x. 4 threads byte-identical to 1.
- Tree: `src/` core = 63 `.c` + 64 `.h` (~13k lines excl. tests/font),
  plus 52 `wu_tests_*.c` fragments, `src/www/` audio (`wb_atmos` etc.),
  `tools/` = 153 C + 104 py + 70 h (the film builders live here),
  `py/` = Blender spec compiler, `wua/` Lua host, `wet/` applet host,
  `docs/` = 115 md files.

`README.md` still says "55 modules / 409 assertions" and
`docs/ENGINE_GAPS.md` / `docs/GAPS_100.md` still list shadows, cloth,
particles, LUT, EXR, DOF, skinning-DQS as **[gap]**. All exist in `src/`.
**The gap lists are themselves a gap**: audit them against `grep` before
believing any row (the LUT row was already caught this way in FILM_GAPS.md).

## The actual render linkage

```
script header (tools/*_script.h: TOON_W/H, shots, captions)
  -> tools/toon.c | tools/film_cut.c          (two competing film drivers)
  -> WuFilm/WuCut (src/wu_film.c, wu_cut.c)    ONE clock: dur/hold/cues/events
  -> film_at(t) -> FilmFrame{shot, frame(quantised), changed}
  -> sets + cast + gait + camera solve        (tools/film_sets*, film_cast*,
                                                film_gait.c, toon_*.c)
  -> render_scene_mt (src/wu_render.c)         forward, or deferred G-buffer
       threads = pthread_create per call, equal row bands
  -> shade_pass (src/wu_shade.c)               GGX-ish BRDF, shadow map taps,
                                                64px Morton tiles, malloc+sort/frame
  -> finish                                    ink / DOF / post(ACES,bloom) /
                                                LUT / SSAO / EXR / captions
  -> y4m frames + wav (src/wu_y4m.c, wu_film_render.c: cues, voice, events,
                        FDN reverb, loudness) -- audio time = picture time
```

Parallel, not joined-up, stacks:

1. **C film path** (`tools/film_cut.c`, `toon.c`, `film_*`) — the real films.
2. **Python/Blender path** (`py/wubu3d.py` + `wubu3d_spec.py`, 2.4k lines)
   — generates a Blender `scene.py` and subprocesses Blender/ffmpeg. Shares
   almost nothing with (1) except name and `ctypes` sidecars that recompile
   a tiny `.so` per import (`py/wubu3d_c11.py`, `_ik.py`, `_mesh.py`, ...),
   with box paths hardcoded (`/opt/data/...`).
3. **Lua/WET hosts** (`wua/`, `wet/`) — byte-identical film record, the
   cohesion proof, but not how features get built.

## Cartoon skills: built, tested, barely used

`src/wu_cartoon.c` is good vocabulary with near-zero production callers
(grep this session, tests excluded):

| function | production callers |
|---|---|
| `ease()` (7 curves) | **0** |
| `squash_stretch()` | **0** (hand-squash in `toon_actor.c` eyelids instead) |
| `spring_step()` (follow-through) | **0** |
| `hold_time()` | **0** — `wu_cut.c` re-implements hold quantisation inline |
| `boil_offset()` | 1 (`tools/film_camera.c`) |
| `skin_dqs()` | **0** — films use `skin_lbs` only (`film_cast_pose.c`) |
| `cloth_step()` | 1 (`toon_props.c`) |
| `ps_step()` | 1 (dust, `film_finish.c`) |
| `ink_pass()` | demo + `toon_ink.c`, not the default `wu_film_render` chain |
| `shadow_build()` | per-set hand calls in `tools/film_sets*.c`, each with its
  own hand-tuned bias/resolution/target — no rig in `FilmShot` |

Consequences: motion timing is hand-rolled per film (`film_gait.c` clip
channels, `toon_actor_pose.c` envelopes) instead of clip+ease+spring;
the main toon driver hardcodes `film_add(fl, dur, 1, &s)` — **hold=1,
on ones** — so the on-twos economy that `film_cut.c` already implements
(held frames written without rendering) never fires on the flagship film.
CARTOON_CRAFT.md's measured form (2.5-head loaf, no neck, no outlines,
60-90% framing, ~1.15 s cuts) is documented, partially reflected in
`toon_actor/toon_camera`, but not enforced by any gate a new film must pass.

## Gaps, triaged against the tree

**Closed but still documented open** (do not re-build): shadow maps+PCF,
SSAO, DOF, ACES post + bloom + lens, LUT `.cube`, EXR beauty+Z+normals,
cloth (verlet), particles, scatter/instancing, nav A*, skin LBS+DQS,
heat weights, tet fracture, shutter sub-frames, loudness, spatial audio
events, Lua/WET hosts, `vis_cull` occlusion culling.

**Still genuinely absent** (grep-verified): shadow cascades/PCSS/contact
shadows, motion-vector pass (TAA/motion-blur-from-velocity), BVH, mesh
LOD selection in the C raster path, hair/fur strands (flat-lid hair,
per README), ragdoll solver (tet+cloth exist, no joint solver), deep
compositing, node-graph comp, render resume/farm, C-core glTF import
(py/Blender path only), foot-plant/IK in gait (wu_ik exists, gait uses
channels), OCIO-grade colour management (sRGB bytes + ACES curve),
light rig authored as data (README admits `f->lights[]` is hand-filled).

**Meta-gaps costing more than any of these**: 134 docs with no index
of record; env-var zoo (`WU_*`, no registry/`--help`); one-off film
targets/binaries per short in the Makefile; `make check` scope vs the
many `*_gate` targets that are the real gates.

## Framerate: the true-CPU paradigm, and the distance to it

Budget: 24 fps = 41.7 ms/frame. Current bench (trivial 41-prim scene):
124 ms deferred at 540x960 ⇒ ~5-8 fps; at 720x1280 scale by pixels
(1.78x) ⇒ ~3-4 fps; SSAA=2 divides by 4 again. Real films are heavier.
`WU_WORKPRINT` (half-res, SS off) exists — preview is a knob already,
it is just not the fast path by default.

Ranked levers, in expected-win order for *this* code:

1. **Make holds the default render plan.** Shot hold=2 (authored style,
   `wu_cut` already quantises) + the `film_cut.c` skip-held-write path
   in *every* driver: halves render count for free and is cartoon-correct.
   Hold=3 for background action. This is the single largest CPU-paradigm
   win: don't rasterise a drawing that doesn't change.
2. **Cache everything static per shot:** shadow map (static casters),
   sky, set G-buffer plates. Rebuild only on shot/light change.
3. **Tiered budget, one codepath:** preview = workprint res + no DOF/
   bloom/SSAA + fewer PCF taps; final = full. Same `FilmShot`, different
   knobs — never a second renderer.
4. **Zero per-frame allocation:** `shade_pass` mallocs+sorts tiles every
   call; `wu_post` mallocs float buffers; `film_cast_pose` callocs per
   frame. Move scratch into `Frame`/arena, precomputed tile order.
5. **Persistent tile thread pool** replacing per-call `pthread_create`
   + equal row bands (load-imbalanced). 64px Morton tiles already order
   the shade pass; schedule tiles, not rows. (This box has ~1 effective
   core: expect little here locally, large on real multicore.)
6. **Early-z + span work in deferred:** opaque front-to-back prepass so
   shade runs once per visible pixel (bench overdraw 1.55x, real sets
   worse); flat-shaded spans for cartoon surfaces (per-span constant
   lighting, per-pixel only on gradients) — fill-bound per RASTER_PERF.md.
7. **SIMD where measured:** shadow taps and rsqrt already SSE; extend to
   the shade inner loop / post passes only behind A/B gates
   (`shadeab`/`shadowab` pattern), never on faith.
8. **Dirty-tile temporal reuse for preview:** static-camera shots only
   re-shade changed tiles; camera moves invalidate by tile projection.

Paradigm, stated plainly: deterministic, tile-deferred, CPU-only;
**time is data** (`WuCut`), a held drawing is a render avoided, static
work is cached per shot, and preview/final differ only in budget knobs
on the identical path — byte-gated at final quality.

## Status update (2026-12-09, later sessions)

Items 1-5 above are implemented and published (see
`docs/RESEARCH_FRAMERATE_CARTOON.md` items 1-22 for measurements,
verification, and honest rejections): per-segment easing, on-twos by
default (`WU_HOLD`, halves rendered frames), persistent band pool,
shadow-map cache, thread-local/grow-only scratch everywhere hot,
secondary motion (arm lag + volume-preserving squash), env-aware
solver probe, `hold_time` as the single hold quantization, DQS opt-in.
Item 6 evaluated and rejected for this fill-bound rasterizer; item 7
deferred (unmeasurable on a ~1-effective-core box). Gates re-verified
after the changes: subject (worst gap 0.030), framing, pose, overlap,
stage, titles, gait (both secondary modes), cloth, det, regress, neck,
alloc, flicker, workprint, audio — all PASS.

Second status update (2026-12-09, items 28-41 in
docs/RESEARCH_FRAMERATE_CARTOON.md): line boil in the film ink pass
(WU_BOIL); size-gate splits (wu_shadow_sample.c, toon_stage_sanitize.c);
negative-control builds link WWW_SRC; adaptive shadow-cache arena with
tombstone ghosts + WU_SHADOW_PROFILE hot-tier preload; thread-local
scratch in wu_blur/wu_dof; FR_CH in wu_frame.h; sky sun-hoist; PROFBS/
PROFST/PROFPP/PROFPOST/PROFFIN phase attribution; post_encode 65536-cell
LUT (encode 23.2->7.7ms, post total 62->~34ms); bloom extract/upsample
(10.1->8.5); film_grade_look byte LUT (8.9->4.4); anton glyph coverage
cache (overlay 14.4->6.8); three measured-and-reverted negatives
(pass fusion, FXAA luma buffer, y4m tables) and three latent
uninitialized-alb test bugs fixed by sentinels. Full make check green
end-to-end (item 40). Published head: see git log on the remote.

Third status update (2026-12-09, items 42-65 in
docs/RESEARCH_FRAMERATE_CARTOON.md): per-row span restriction closes the
bbox-waste family in tex_tri (road 82-119 -> 59 ms), shadow_planar mask,
wu_glow and wu_ink (wu_raster alone keeps bbox scans -- its incremental
accumulation makes spans non-byte-identical); ENGINE_GAPS "ours" column
corrected to tree reality; film_lua pipeline verified alive incl.
--blur shutter accumulation; toon EXR export (WU_EXR_FRAME, held-frame
correct); range-render pre-roll so chunked renders match full runs from
the second drawn frame (seed rasterisation + held-frame vis reporting;
pose_gate restored to 62 measured); scene-linear/OCIO, hair cards and
toon accumulation deferred with reasons (items 55, 58, 64). Four full
make checks green end-to-end (items 40, 59, 65 + check7). Published
head: see git log on the remote.

Fourth status update (2026-12-09, items 66-86): smear-rig design
sequestered (velocity-weighted posed verts, trigger = fast-action
content); farm recipe complete and scripted (tools/farm_render.sh --
2-frame overlap splice, verified 108/108 frames + wav identical;
film_lua chunks exact outright, chunk wav byte-identical, SSAA chunks
exact at every frame); particle kit finished opt-in (trails with
interpolated stamps, radial soft edge, depth-intersection fade,
ground-plane collision with settle, screen-space velocity stretch --
all default-off, dust unchanged); cloth aero wind (per-triangle force,
replaces modulated-gravity hack); RGBA cutout and CSM researched and
deferred with triggers; BUG FIXED: lr.sky uninitialized in film_cut.c
(film_lua grade flipped run-to-run; stage_gate flake root cause, now
deterministic 8/8) plus an uninitialized-Req audit (clean) and
thread-safe mipcache/encode-LUT lazy builds (TSan suite+bench 0 races,
4T==1T bit-identical). Foot IK exists (wu_ik ik2 via cast_leg_ik in
film_gait) -- treat any gap list saying otherwise as stale. Checks
5-7 green end-to-end (items 73, 79, 84; 69 PASS each).

Fifth status update (2026-12-11): fast-math pass against SH4ZAM/Falco's
SH4 memcpy post — measured verdict in `docs/FAST_MATH.md` (SW back-end is
plain C on x86; glibc memcpy already at the dispatch endpoint; hardware
rsqrt+Newton is the transferable form). Shipped: `src/wu_fastmath.h`
single-sources wu_rsqrt/wu_rcp + `vnorm_fast`, spec-block divss removed,
bench mallocs checked, sky sun-length computed once. Suite 652/0, regress
exact (no re-bless), pedantic/headers/size/include/dead/alloc/opaque gates
PASS. The 176/124 ms bench figures in the body above are stale: current
`--bench 20` at 540x960 prints forward ~21-25 ms/f, deferred ~14-16 ms/f
(box throttle moves wall-clock ±30% run to run). README assertion counts
corrected to the binary's own tally (was 606 on one line, 409 on another).
Work-tree root purged of regenerable junk (--help/-o y4ms, probe PPMs);
see FAST_MATH.md "Devil's-advocate findings".

Sixth status update (2026-12-11, rounds 2-21 of the fast-math audit; full
record in docs/FAST_MATH.md): suite 655 passed / 0 failed. Shipped since the
fifth update: mesh block pool made thread-safe (mutex in get/put, TSan-proven;
a lock-free Treiber attempt was TSan-refuted and reverted), vnorm_safe/
vnorm_or degenerate-normal semantics, global -ffast-math measured and
REJECTED (NaN-guard blast radius for noise-band gain), tex_tri incremental
barycentric (default on, regress re-blessed with dHash-0 evidence;
attribute-incremental variants measured slower and removed), per-row mip
view replacing per-pixel tex_sample_mip (byte-identical), convex prop/street
boxes backface-culled where byte-identical (paving joints and open-bottom
dress boxes deliberately excluded, measured), F16C scalar decode (bit-exact),
shade_pixel specular invariants hoisted per pixel, shadow tap core and BRDF
hot trio header-inlined (wu_brdf baselined dormant in UNUSED.md with reason;
census now 454 public = 232 production / 165 tests-only / 57 never),
glow_add per-pixel restructure, uncached getenv pairs in tex paths cached,
seven unchecked film_add returns in film_desc.c checked. Measured and
REJECTED: float/double attribute-incremental texturing, raster span
restriction, luma-plane FXAA, post pass fusion, AVX2 gather sampler
(page-crossing hazard on unpadded textures), sky-ray recip hoist (re-bless
cascade not worth ~1%). Gates verified green this session: regress (exact),
pedantic (276 TUs), include_check, size_gate, dead_modules, dupscan,
street_gate, cloth_gate, gag_gate, classroom_gate, stage_gate, film_sky_gate,
dof_gate, titles_gate, split_gate, flags_gate, wet_gate, det_gate; ASan+UBSan
clean (49,560 B leak closed in round 1). Known structural deferral: film-path
band threading (demo-path only today) -- unmeasurable on this 1-core box,
documented in FAST_MATH.md. Stale ELF binaries untracked from the published
repo root. Disk: /opt/data 17G/25G (71%) after regenerable-cache purge.

Seventh status update (2026-12-11, rounds 28-33): the full gate soak is
complete. Every gate named in `make check` has been run green against the
current tree this session, including two fixes the soak forced:
tools/toon_stage.c compacted back to the 600-line size limit (round 28),
and docs/hardcode.baseline deliberately re-blessed after naming the glow
strides (round 30; see FAST_MATH.md). Also landed: lens() sqrtf only when
CA/vignette consume it (round 29), write_ppm checks fwrite+fclose
(round 31), final negative clamp fused into lens (round 32). Suite still
655 passed / 0 failed; regress exact-match every round. Container
restarted once mid-session (09:46 UTC); /opt/data tree unaffected, one
defunct [python3] zombie (pid 323) remains parented to the platform
dashboard process, which has not reaped it -- 0 RSS, not engine-owned.
Deferred as before: film-path band threading (unmeasurable on this
1-effective-core box; all lazy-init races on the band path are now
atomic/CAS-hardened in preparation).
