# wubu3d: the gaps and needs for the best and fastest CPU renderer

The goal is specific and it is not "a game engine". wubu3d makes **cartoons and VFX for video**:
finished frames, offline, a modest number of them, and every frame has to survive being paused on.
So "best and fastest" here means: correct, attractive stills, delivered as fast as the box allows,
with the time spent where a paused frame actually shows. Realtime 16 ms, gameplay netcode, editor
UX and physics stability at 60 Hz are explicitly **not** the target (see ENGINE_GAPS.md, "Not a
gap, on purpose").

This document consolidates the existing gap/perf notes (ENGINE_GAPS, WUBU3D_GAPS, PERF,
RASTER_PERF) with current CPU-renderer research into one prioritized list of gaps and needs. Every
number is either measured in this repo (with the command that produced it) or cited to the source.

---

## 1. Current state (measured, not assumed)

**Raster / fill (RASTER_PERF.md)**
- Edge-function stepping (row-start + one add per pixel instead of two edge evaluations): **20.2 → 17.3 ms/frame (~14%)**, output identical to 0.02% of pixels.
- Shadow lookups skipped where the summed key term is ~0 (below 0.35): free, no visual change.
- Rejected: fog LUT (29% slower than glibc `expf`); opaque front-to-back depth buckets (25% slower, our culling already removes the overdraw); vertex reuse (~6%, right code but the raster is fill-bound).
- **The raster is fill-bound**: 2,534 vs 7,140 triangles cost about the same per frame at the same pixel coverage. Vertex-stage work buys single-digit percentages. The next win is the **inner loop** (fewer ops per covered pixel) or **fewer covered pixels**.

**Batch / ctypes boundary (PERF.md)**
- The Python/ctypes per-triangle path was 82 % of the frame (47.8 us/tri in scene vs 8.9 us bare `shade_tri`). `wubu_shade_batch` (one numpy-packed call, loop in C) gave **3.24x**, **4.32x** with backface cull; 4800-tri scene 229.3 → 75.9 ms; a 420x700 ss2 frame 82 ms.
- Three bugs it exposed (placeholder normal lighting every character; `[all tri-A][all tri-B]` layout requiring `concatenate` not `repeat`; vertex proliferation). Parity: diff mean 0.13 levels, 0 px over 10.
- Instancing: geometry build 256.1 → 2.0 ms (**126x**); draw unchanged (correct — the object path already batched).
- End to end: a 160-frame short (720x1280, twos, incl. encode) **118 s** wall clock.

**Known slow spots**
- Per-pixel shading with N point lights: a `sqrt` + `pow` per light in the inner loop (~9 us per large triangle).
- Supersampling: 2x SSAA is 4x the pixels by definition; `ss=1` with a good tonemap is the cheaper path.
- This box: `nproc=4` but **~1 effective core** (forked workers idle ~12 % CPU). Parallelism here is limited; per-core SIMD is the lever that still works.

---

## 2. Gaps

### 2a. Feature gaps (what a paused frame shows that we don't have)
From ENGINE_GAPS.md (video-renderer axes) and WUBU3D_GAPS.md (market census: 21 missing / 3 partial / 6 done):

- **Hair/groom** — none (hair is four boxes). 32 products sell it.
- **Subsurface scattering / translucency / transmission** — none (opaque lambert+specular). 3 products each.
- **Normal mapping** — none (no tangent space in the mesh path). 14 products.
- **Motion blur in the toon pipeline** — film_cut accumulates subframes; toon does not, so a fast toon pan strobes.
- **Cloth on bodies / soft body / ragdoll** — cloth exists (PBD, ground+self collision) but collides only with ground/self; no body collision, no secondary motion, no solver. 5/6/16 products.
- **Particles/VFX** — sized-disc splats + dust exist; textured/rotated sprites, emitter curves, motion trails, radial+depth soft edges, velocity stretch, ground-plane collision are opt-in/partial. 56 products sell particles.
- **Bloom/glare, AO between parts, volumetrics/participating media** — partial or unused.
- **Navmesh/pathfinding, retopo/UV unwrap/LOD/instancing-batching** — none (we consume prepared meshes; one resolution; every face pushed individually).
- **Colour management** — ACES-fit tonemap + exact sRGB LUT ship in post; no scene-linear/OCIO workflow.

The renderer-performance gaps are separate and are the focus of §3.

### 2b. Performance gaps (the renderer)
- **Fill-bound inner loop**: the fill still evaluates per-pixel; span filling with per-span constant shading (Jet's `fillRGB565Span`/`TiledSpan`) is the identified next win (RASTER_PERF.md).
- **Per-light cost**: `sqrt`/`pow` per light per covered pixel.
- **SSAA cost**: 2x SSAA = 4x pixels.
- **Parallelism**: this box gives ~1 effective core, so thread-level gains are limited here; the engine should still be structured for multi-core targets (and measured per-core), but do not promise thread scaling on this box.

---

## 3. Needs (research-backed, prioritized)

The research (sofren2, tiny-software-renderer, the ETH sparse-strips thesis, the CPU-only guide) points at the same levers the measurements already suggest. Ranked by expected gain per unit of risk on a fill-bound CPU raster.

### Need 1 — Span-based fill with per-span constant shading (quick win, highest value)
Replace the per-pixel inner loop with span filling: compute the span's start/end + the constant (or cheaply varying) shade per span, so a covered span is filled with one store loop rather than per-pixel edge evaluation + shading. This directly attacks the fill-bound bottleneck (fewer ops per covered pixel).
- Evidence: RASTER_PERF.md already names Jet's `fillRGB565Span`/`TiledSpan` as the next win; the raster is fill-bound, so this is the highest-value target.
- Measure with `wuburaster` (internal ms/frame) and the bench; keep parity (pixel diff) as the gate.

### Need 2 — Drop SSAA in favour of a cheap post-resolve (quick win)
SSAA is 4x pixels at 2x. A cheap post-resolve (or a good tonemap/AA in post) recovers most of the visual quality at 1x pixels. Measure the frame time and the paused-frame quality (not a luma metric — look at the frames).
- Caveat: SSAA is what makes silhouettes clean on this renderer; the post-resolve must be validated visually per shot, not assumed.

### Need 3 — Per-light cost reduction (mid)
Replace the per-light `sqrt`/`pow` with a LUT / half-vector / precomputed-light setup in the inner loop. PERF.md marks this as slow but ~9 us/tri; the win scales with N lights.
- Keep the scalar fallback; measure with the bench at 1/4/8/16 lights.

### Need 4 — SIMD inner loop (mid, per-core)
SoA layout + explicit SIMD (AVX2 8-wide / NEON 4-wide) with a scalar fallback, for the span/fill and shading math. This is the per-core lever that works even with ~1 effective core.
- Research: tiny-software-renderer — SIMD quad shading (2x2, SSE2/NEON/wasm SIMD128 + scalar fallback) gave **2.2–2.4x faster per core** than the scalar shader, with thread scaling 6.7–11.2x on 8 physical cores (SMT helps where the time is texture/shadow-memory waits). ETH sparse-strips thesis — SIMD flattening/raster/packing gave **>3x** with a tile size of 4 sweet spot. sofren2 — AVX2/NEON, SoA, meshlets, multithreaded tile-based visibility buffer.
- Caveat: this box ~1 effective core → measure per-core; SIMD is the reliable win here, thread scaling is not.

### Need 5 — Tile-based binning + multithreading with a job system (structural, multi-core targets)
Bin triangles into screen-space tiles, resolve tile by tile with a job system / lock-free binning, SoA payloads, optional meshlets/visibility buffer. This is how sofren2/tiny-software-renderer scale on many cores.
- Caveat: this box has ~1 effective core, so thread scaling is not measurable here; build it for multi-core targets and validate per-core SIMD independently. Do not block the quick wins (Needs 1–3) on this.

### Need 6 — Profiler-driven discipline (process, not a feature)
`WU_PROF` phase attribution exists (wu_post.c). Extend it to the raster inner loop / span fill and the per-light path, and keep the standing rule: **measure before changing, keep parity, keep the internal per-frame number (wall clock swings 3x with load)**. The bench.py + wuburaster harnesses are the gate.

---

## 4. Prioritized roadmap

1. **Now (quick wins, low risk):** Need 1 (span fill, per-span constant shading) and Need 2 (SSAA → cheap post-resolve, validated per shot). Both attack the fill-bound inner loop / pixel count. Gate: parity + visual per shot + internal ms/frame.
2. **Next (mid):** Need 3 (per-light LUT/precompute) and Need 4 (SIMD span/shading, scalar fallback, per-core measured).
3. **Structural (multi-core targets, not blocked on this box):** Need 5 (tile binning + job system + meshlets/visibility buffer), then profiler extension (Need 6) throughout.

Each step keeps the parity gate (pixel diff) and the "measure before changing" rule; each is judged by looking at frames, not by luma/sat/p95 metrics (the standing rule).

---

## 5. Constraints and non-goals

- This box: ~1 effective core (parallelism limited), /opt/data writes slow (~2.4 s/MB), so render/temp intermediates go to /tmp and finals to /opt/data; disk guard active.
- Offline renders, not realtime: the target is finished frames, not 16 ms.
- Not a gap, on purpose: realtime performance, gameplay netcode, physics stability at 60 Hz, editor UX, retopo/UV/LOD/mocap (we consume prepared assets; those are feature gaps in §2a, not renderer-performance gaps).
- The renderer is ~13 KB of C11 per-pixel lighting, no GPU, no shader compiler, no engine runtime; the whole thing is `cc -O2` and a ~9 MB binary. That simplicity is the constraint and the advantage: the inner loop is the whole game.

---

## 6. Research references (for the needs above)

- sofren2 (cyprus327/sofren2) — multithreaded tile-based visibility buffer, meshlets, explicit AVX2/NEON SIMD, SoA; the structural target for large scenes/multi-core.
- tiny-software-renderer (feelgxxd) — 64x64 tile binning, one thread per tile in order, SIMD 2x2 quad shading (SSE2/NEON/WASM SIMD128 + scalar fallback), **2.2–2.4x per-core**, thread scaling 6.7–11.2x on 8 physical cores; the per-core SIMD + tiling reference.
- ETH Zurich sparse-strips thesis (Laurenz Stampfl, 2025) — SIMD flattening/strips/raster/packing, **>3x**, tile size 4 sweet spot; the span/strip fill reference.
- "Graphics Programming Using the CPU Only" (Alheraki) — tiling for cache, SIMD (SSE/AVX), multithreading, lock-free sync; the general CPU-rendering checklist.

---

## 7. Next code step (first implementation target)

Implement **Need 1**: span-based fill with per-span constant shading in the raster inner loop, behind the existing `wuburaster`/bench harness, with the parity gate (pixel diff) and the internal ms/frame measurement. Then Need 2 (SSAA → cheap post-resolve, per-shot visual validation). Keep Needs 3–6 as the roadmap; do not start the structural tile/thread work until the quick wins are measured and the per-core SIMD path is in place.

---

*Consolidated 2026-12-16 from ENGINE_GAPS.md, WUBU3D_GAPS.md, PERF.md, RASTER_PERF.md + current CPU-renderer research. The muse is offline; this is the working plan.*