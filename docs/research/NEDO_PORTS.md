# NeDO in the wild — two public ports (fetched 2026-12-08)

Sequester of the research that followed the F17 volumetric body. Both are
Apache-2.0 and both are checkable against `docs/research/TET_BODY.md`.

## 1. nedo-strix — jethac (Rust + Vulkan/wgpu, RDNA 3.5 WMMA)

https://github.com/jethac/nedo-strix — "Standalone Rust + Vulkan/wgpu NeDO
... engineered for AMD Strix Halo (RDNA 3.5 / Radeon 8060S, 128 GB unified
LPDDR5X)".

- 3-tier dispatch, auto: `WmmaCoopMat` (GLSL 460 `GL_KHR_cooperative_matrix`
  16x16x16 FP16->FP32 SPIR-V, B=64 tiles, K_STEP=32 uvec4 weight slabs,
  LDS 30.375 KiB so 2 workgroups/CU), `F16Subgroup` (B=32), `PortableF32`.
  Overridable with `NEDO_FORCE_F16=1` / `NEDO_FORCE_F32=1`.
- 225 KiB WMMA/F16-aligned weights (`checkpoints/2026-12-05.pt`) resident
  in L2. 3-step PyTorch parity: max upd err 8.81e-7 (Strix) / 1.06e-6 (RTX
  5060 Ti) for WMMA, 4.80e-6 f16+subgroup, 6.46e-7 f32.
- Full physics in-tree: isotropic StVK, exact orthotropic C2D plane stress +
  Choi-Ko post-buckling + Rayleigh damping, per-triangle normal pressure,
  directional dihedral hinges `B(psi) L0 / Ae` + damping, volumetric Stable
  Neo-Hookean tets, lock-free per-vertex CSR constraints (springs,
  barycentric seams with activation ramps, compliant attachments), GPU
  VT + strict-interior EE self-contact (65536x48 table, canonical
  dedup), per-solid Baerentzen-Aanaes CSG-union SDF colliders, regularized
  Coulomb friction, Divide-and-Truncate (DAT) separating-plane projection
  with thickness clearance.
- Benchmarks (Strix vs RTX 5060 Ti):
  - 45.4K tris, 5 it, h=1/300: 3.493 ms (57.25 eff FPS) vs 4.565 (43.81)
  - +SC+DAT+VT+EE, 5 it: 4.412 (45.33) vs 5.186 (38.57) — 1.18x
  - 10 it: 8.578 (23.32) vs 10.359 (19.31)
  - 20 it: 16.972 (11.78) vs 20.185 (9.91)
  - 100:1 mixed 1K verts, 15 it: 1.637 vs 1.902
  - **volumetric 6K tets, 15 it: 1.722 vs 2.089**
  - 2-layer DAT sphere, 10 it: 3.513 (min_r 0.1991) vs 3.692
  - couture 150K v / 300K tris, 10 it: 45.160 vs 52.338
  - WMMA vs f32 speedup 2.71x-4.92x depending on load
  - vs Apple M1 NeDO-Metal: 28.8x faster (127 ms -> 4.41 ms)
  - vs RTX 4090 CUDA: 1.43x slower (3.08 ms)
- Commit that last touched the README (2026-12-07) also fixed the
  broadphase: unpadded spatial hash, cell_size = max(query_radius, 0.015),
  8x cell bloat eliminated, max bucket occupancy on dense 2-layer silk
  310 -> 41 with 0 drops, and DAT clearance tightened to 0.6*cloth_radius
  (0 inter-layer crossings on 288 frames by Moller-Trumbore audit).

## 2. NeDO-Web-Sim — scottstts (WGSL/WebGPU, TypeScript)

https://github.com/scottstts/NeDO-Web-Sim — "renderer-independent core
(`src/core`), zero three/DOM/ML-runtime dependencies".

- Handwritten WGSL compute; every pipeline binds at most 8 storage buffers
  (works on adapters without elevated limits).
- Cloth 2D membrane + dihedral bending (optional rest angles); volumetric
  Stable Neo-Hookean tetrahedral soft bodies (Smith et al. 2018) with
  per-tet stiffness/density fields; DAT; BVH; barycentric skinning;
  multi-scale broadphase; overflow recovery.
- Weights: `assets/weights/nedo-2026-12-05.{fp32,fp16}.nedw`, deterministically
  converted from upstream `zhojyu/nedo` `checkpoints/2026-12-05.pt`
  (commit df8f8945dabcc45cb35e5b664cddb71f00b40c61) by a dependency-free
  stdlib Python converter; **SHA-256 2be06733c735120e89ad008b1a79e216290a3026db9b83d5cb6389e06b3c498f**
  pinned in the repo.
- Tests: Node unit tests (.nedw integrity, PyTorch GNN parity, central-FD
  gradient checks), real-Chrome WebGPU E2E, CPU-vs-WebGPU parity, FP16
  parity, DAT intersection and BVH tests, npm-pack verifier into a clean
  consumer project. A CPU reference solver exists for parity.
- Repo is 3 days old at fetch (12 commits) — fast-moving; pin by commit.

## What each one says about wu_tet

1. **The volumetric body is the least-demanding workload** in both ports:
   6K tets / 15 it in 1.722 ms on an 8060S, and our 24.5K-tet body is
   28.7 ms/15 it on one CPU core. Scaling linearly, 6K tets would be ~7 ms
   here; a prop in the low thousands of tets is realtime on one core.
2. **The learned solver's win is the MLP, not the physics.** Their
   physics path is the same Stable Neo-Hookean / StVK / dihedral family we
   implement analytically; what they trained is the per-step update that
   replaces iterations. That means our F17 body is not competing on
   accuracy of the material model — it is competing on iterations-to-
   converge, which is exactly what the benchmark table measures.
3. **The three-tier dispatch is a pattern, not a trick.** Automatic
   WMMA -> f16+subgroup -> f32 with a measured parity floor per tier is
   how you ship one solver across hardware. On CPU the analogous tiers
   are scalar -> SSE/AVX2 -> AVX-512 with the same "measure the parity
   floor per tier" discipline.
4. **DAT + VT/EE is the contact stack to adopt**, not our cloth contact.
   Their broadphase numbers (max bucket 41 after the unpadded-hash fix)
   are the kind of concrete target a broadphase rewrite should be held to.
5. **The `.nedw` format + pinned checkpoint + CPU reference solver is the
   strongest available cross-check of F17.** Running their CPU reference
   on a small mesh and comparing our analytic Neo-Hookean response to it
   would validate `wu_tet` against a learned solver, not just against
   itself. That is the next verification step, not another feature.

## Not done / not claimed

- Neither port has been run. The numbers above are theirs, quoted, not
  re-measured here.
- No claim that `wu_tet` matches NeDO's learned update: it implements the
  analytic constraint pair, which the paper trains *toward*, not the
  trained map itself.
