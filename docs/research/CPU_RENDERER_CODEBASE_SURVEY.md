# CPU renderer codebase survey — 25+ repos, gaps against wubu3d

Research pass 2026-12-19 (online, every step). Each repo's technique is listed with the wubu3d gap it maps to.
The raster-side ports (fixed-point top-left fill rule, SIMD inner loops, packet-mask binning) all change pixel-exact
output and are scoped behind the re-bless workflow; nothing here was flipped blind.

## SIMD / high-performance raster
- sofren2 — tile visibility buffer, lock-free binning, AVX2/NEON SoA, up to 8 triangles via SIMD edge equations.
  Gap: wubu3d raster is scalar row-band stepping; docs already name per-core SIMD as the lever.
- GLimpSW — AVX512; bins store packet IDs + masks not triangle IDs (30-60% single-bin packets); conservative tests
  for multi-bin packets; 4-bit subpixel in 32-bit ints. Gap: packet-mask binning absent.
- tiny-software-renderer — 24.8 fixed-point edges, top-left fill rule verified pixel-by-pixel on jittered meshes,
  SIMD 2x2 quads SSE2/NEON/WASM. Gap: exact shared-edge rule (wubu3d uses float RASTER_EDGE_EPS tolerance).
- krzosa/software_rasterizer — AVX/AVX2/FMA 8 pixels at a time, channels in separate registers, integer edge test.
- Dwrast-Rasterizer — x86_64 AVX2 software rasterizer.
- cathode — hand-tuned AArch64 NEON transforms + NTSC YIQ/QAM CRT signal chain.
- rnpt — CPU path tracer Rust, 8-wide SIMD BVH, MIS/GGX, online neural radiance cache.
- SoftRasterizer (Liupeter01) — SIMDe portable 8-pixel depth/perspective batches; 32x32 tile binning; 8 subpixel bits.
- ComputeRaster — compute-shader software raster: IA/vertex, bin, coarse tile, fine pixel stages (stage taxonomy).
- fatmap — fast software 2D/3D rasterizer pure C.

## From-scratch raster (pipeline reference)
- mtrebi/Rasterizer — CPU forward/deferred rasterizer C++ (depth, textures, normal mapping, Blinn-Phong).
- remisansfamine/rasterizer — C++17 CPU render library.
- marianpekar/software-renderer-c — 3D software renderer C.
- gnikoloff/software-renderer — C17 rasterizer dojo.
- AlephNaughtMuch/softwareRendering — C+SDL2 full pipeline.
- madureira/SoftwareRasterizer — C99 from scratch.
- dot-cross/eduraster — software rasterizer C.
- zoom-2x/software_renderer — software renderer.
- rgbguy/software-rasterizer — minimal single-triangle C rasterizer.
- mikoim/software-rasterization-toolkit — unoptimized C rasterizer toolkit.
- Bezier-Based-CPU-Renderer — CPU-optimised: volumetric extrusion, multithreaded rasterisation, shadow mapping,
  distance LOD, SSAA, ACES tonemap, png output.
- Paradox3D-software — CPU doom-style 3D engine.
- WarpFrame — PS1-style C rasterizer: tile binning with per-tile trivial reject (edge function at tile corner),
  SIMD inner loop; cites Giesen/rygorous.

## Embedded / retro / zero-alloc
- Jet (CubeCoders) — integer hot path, Bresenham-remainder scan edges exact at inclusive edges, per-span constant
  shading fillRGB565Span/TiledSpan (wubu3d docs already cite as next fill win), ESP32 100k tris/sec.
- kek — pure C99 no dynamic allocation, no GPU, minimal footprint.
- floplib — freestanding C cores, software 3D renderer, packer, glTF importer, floppy SDK.
- SolsticeSFG — single-file C99 graphics.
- frankenforce — lean CPU-only tactical FPS C SDL2.
- cloud-server-game-engine — raylib fork CPU soft-render base for GPU-less servers.
- kalyazin-os — immediate-mode GUI + rasterizer memory-safe.

## CPU path tracers (toon pipeline has none)
- convector — interactive Rust CPU path tracer BVH.
- jolteon — headless Rust/WASM zero-dep 3D renderer CPU path tracer deterministic (3d-cartoon engine).
- THaenlein/cpu-path-tracer — C++ multithreaded AA kd-tree.
- HeaoYe/CPUPathTracing — C++17 PBR teaching repo (+ Rust twin).
- rust-pathtracer — principled BSDF pathtracer abstracted backend; CPU SDF motivation no shader compile.
- LifeIsGoodMI/CPU-Path-Tracer, ChaosRayTracing, soft-trace, bakaq/cpu-raytracer, jakubtomsu/cpu-raytracer,
  mosamaasif/RT_in_a_Weekend_Ipml, gael-santamaria/rusty-raytracer — RT-in-a-Weekend family.

## Top-left rule (fetched, tiny-software-renderer src/core/renderer.cpp)
24.8 fixed-point edge function twice signed area (bx-ax)(py-ay)-(by-ay)(px-ax);
inside = edge>0 || (edge==0 && isTopLeft(a,b)); isTopLeft = dy<0 || (dy==0 && dx>0), y-down CCW.
Shared-edge pixels belong to exactly one triangle — the seam fix class behind wu_raster's float eps tolerance.

## sofren2 SIMD wrapper (fetched sofren2.c)
AVX256 wrapper SoA: gather loads, rcp_ps fast reciprocal, ddx/ddy permute helpers; triangles packed 8-wide
through edge equations. wubu3d already div-free rsqrt with one Newton step; rcp family is the same class.
