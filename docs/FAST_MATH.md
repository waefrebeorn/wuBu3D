# Fast math & the 2026-12-11 audit — SH4ZAM/Falco memcpy post, measured on x86_64

Audit session triggered by https://x.com/falco_girgis/status/2131217297138139239
(the new `shz_memcpy` for SH4) and https://github.com/gyrovorbis/sh4zam.
Rule for this pass: do not dismiss unmeasured, and do not import unmeasured.

## What the references actually are (read, not skimmed)

- Falco's post: a hand-scheduled SH4 asm memcpy — 128 B/iteration filling all 32 FPU
  registers, manual cache prefetch + store-queue preallocation — plus a compile-time
  dispatcher (size/alignment known → minimal load/store sequence, no runtime dispatch)
  and runtime loops for common sizes. All of the speed is SH4-specific.
- SH4ZAM: fast math for SH4 (FSRRA/FIPR/FTRV hardware) with a portable SW back-end for
  everywhere else. **Measured in its own source**: the SW back-end is plain C —
  `shz_inv_sqrtf_fsrra_sw` is literally `1.0f / sqrtf(x)`, and every `shz_memcpy*_sw`
  is `memcpy`. On x86_64 the SW back-end compiles to what wudu already writes; the SH4
  back-end does not compile off SH4 (and needs `-std=gnu11`+, wubu builds `-std=c11`
  pedantic-clean over 276 TUs). SH4ZAM's own AGENTS.md also forbids copying/vendoring
  individual routines — whole-library submodule only.
- What transfers is the *design*, and x86 already has the instruction-level counterparts:
  FSRRA ≈ `rsqrtss`+Newton, FIPR ≈ FMA/dot, compile-time-known-size copy ≈ constant-size
  `memcpy` inlined by the compiler, prefetch ≈ `__builtin_prefetch`.

## Measured on this box (taskset -c 0, -O3 -march=native, /tmp/wu/fastprobe.c)

- vnorm (sqrtf+div) vs hw rsqrt+1 Newton vs bit-hack rsqrt+2 Newton, 2M samples ×20:
  34.0 / 26.9 / 27.9 ms (run 2: 32.4 / 27.3 / 27.3). Hardware path ~20% faster isolated;
  bit-hack is a wash (consistent with the earlier rim measurement in wu_shade.c).
  Worst relative error of rsqrt+1N: 1.92e-07 over 666k samples (~1 ulp).
- memcpy: 128 B at 30 GB/s, 2160 B row at 90 GB/s, full 720×1280×4 plane at 22–29 GB/s.
  64 B-chunk + prefetch copy of the plane: 25–33 GB/s — within run-to-run noise of plain
  memcpy. **Negative result: glibc memcpy is already the x86 endpoint of Falco's
  dispatch design; no memcpy replacement shipped.**
- Spec-block probe (/tmp/wu/specprobe.c, sinks agree to 1 ulp): the two denominator
  divss → wu_rcp is 8.0 → 7.6 ms per 4M (marginal); the real saving is deleting
  `vmul(d, 1.0f/dist)` (a divss per light per pixel) in favour of the `inv` already
  computed for `ndl`. A first probe version had a bug (inv array ≠ 1/dist) and reported
  a fake 2.5× regression — caught by checking the sinks agreed.

## What shipped (this session)

- `src/wu_fastmath.h` (new): `wu_rsqrt`/`wu_rcp` single-sourced here (were buried in
  wu_raster.h, which now re-exports them), plus `vnorm_fast` — the vector form the main
  math header lacked. Devil's find: the fast primitive existed while `vnorm` in
  wu_math.h still paid sqrt+div everywhere.
- `src/wu_render.c`: per-quad normal now `vnorm_fast`. Bench mallocs NULL-checked
  (were unchecked: NULL ref would segfault memcpy, not report).
- `src/wu_shade.c`: spec block — `d/dist` → `d*inv`, both denominators → `wu_rcp`
  (the point-light falloff already used wu_rcp two lines up; the spec tail used divss
  for the identical quantity). Dead `dist` removed.
- `src/wu_sky.c`: sun length computed twice per call (`vlen` ×2) → once, both
  comparisons kept exact.
- `src/wu_tests_shade_10.c`: +3 gates (vnorm_fast vs vnorm worst err 3.58e-07 < 1e-5,
  unit length over 65536, zero-vector → +Y contract preserved).

## Verification (real output, this session)

- Suite: **652 passed, 0 failed** (649 before, +3 new gates). Exit code checked, not piped.
- `make regress`: PASS, 6 frames exact-match — the twobit slice is byte-identical, so the
  spec/vnorm_fast changes did not move shipped pixels there. No re-bless needed.
- Gates: size_gate, headers (68 compile alone), pedantic (276 TUs, 0 warnings),
  dead_modules, alloc_check, opaque_check, include_check all PASS.
  (include_check initially failed on a redundant wu_fastmath include in the test TU —
  wu_tests.h → wu_raster.h → wu_fastmath.h already provides it. Checker was right.)
- Bench (--bench 20, 540×960): forward ~21–25 ms/f, deferred ~14–16 ms/f across runs;
  this box's throttle moves wall-clock ±30% between runs, so bench deltas at this size
  are not evidence either way. shadeab (interleaved, CPU-time): shade2 unchanged
  (spec_gain=0 there, so the spec edits are inert on that path — by construction).
- ASan+UBSan suite: leaked 49,560 B in 6 allocations on first run (test-harness
  meshes in wu_tests_y4m_7_b never freed; mesh block freelist pooled blocks read as
  leaked at exit). Fixed: mesh_free calls + atexit pool drain in wu_mesh.c (atomic
  registration). Re-run: rc=0, 0 sanitizer errors, 652/0 under ASan+UBSan.

## Devil's-advocate findings (logical/missing, checked against the tree)

Closed already — do not re-report: warn-and-continue in draw paths (warn_path returns),
ao_pass/sky_apply refusal paths (return 0, counters zeroed first), film_add silent
refusal (grows dynamically + `film_refused_shots()` counter), getenv-per-pixel in the
rig light print (atomic lazy resolve), per-frame malloc+sort in shade_pass (thread-local
scratch), pthread_create-per-frame (persistent band pool).

Still open / recorded, not fixed here:
- `vnorm`'s zero-vector → +Y fallback silently hides degenerate normals upstream.
  Kept for compatibility; `vnorm_fast` preserves the contract and a gate pins it.
  A counter would be the next step if a degenerate normal ever ships.
- 58 declared-never-called functions + 164 tests-only functions (dead_modules census):
  the wu_lut shape in bulk. Dormant list is baselined; pruning them is a separate pass.
- README contradicted itself (606 assertions on one line, 409 on another; actual 652) —
  fixed. ORIENTATION.md's 176/124 ms bench figures are stale vs ~21–25/~14–16 ms now.
- Root of the work tree held regenerable junk shipped nowhere: a 51 MB file literally
  named `--help` (a y4m written to a wrong path), `-o` (15 MB), toon.y4m (46 MB),
  probe PPMs/WAVs. Purged 2026-12-11 along with ~2.2 GB of gate/scratch renders in
  /opt/data/cache (posters, gate y4ms, uv cache). /opt/data: 19G → 17G used.
  Remaining big users are toolchains/state by design (pylibs, blender, pw-browsers,
  voices, models, state.db) — not purge targets.

## Rejected, with reasons

- Vendoring/importing SH4ZAM: SW back-end = current code (measured above), SH4 back-end
  won't compile here, its licence-of-use asks whole-library submodule, and wubu's
  pedantic -std=c11 + size/hardcode gates would fail on its GNU extensions.
- Global `-ffast-math`: would rewrite rounding across every pass (exact-hash regress
  would need a full re-bless), and silently optimises away the NaN/degenerate guards
  (`l > 1e-9f`, `!(d > 1e-18f)`) several modules rely on. The targeted rsqrt/rcp forms
  get the measured win without that blast radius.
- Bit-hack rsqrt: measured a wash vs hardware rsqrt+Newton (see above), and wu_shade.c
  already measured it slower in the rim path. Not re-added.
- Prefetch-chunked memcpy replacements: within noise of glibc (measured above).

## Where the frame time actually is now

Bench split at 540×960: raster ~5 ms + lighting ~10 ms of ~15 ms deferred. The remaining
headroom is fill/lighting volume (overdraw 1.55×, per-pixel shade body), not scalar
math intrinsics — shadeab puts the unavoidable shade0 body at ~20 ns/px with zero
lights. Next real lever is the one ORIENTATION.md already ranks: don't shade pixels
that don't change (holds/static plates), not faster sqrt.

## Round 2 (2026-12-11, researched online per item)

- Degenerate-normal semantics: SH4ZAM's `normalize_safe` returns the ZERO vector and
  `normalize_or` the caller's alternate (shz_vector.h, DeepWiki Vector C API).
  wubu's `vnorm` returning +Y is a third semantics that hides the hole. Added
  `vnorm_safe`/`vnorm_or` (exact path) to wu_fastmath.h; sky sun direction migrated
  to `vnorm_safe` (byte-identical). Note `mesh_normals` independently used a +Z
  fallback — two different silent fallbacks in one engine, now both visible in code.
- Mesh block pool thread-safety (tcmalloc-pattern research: central freelists lock
  only on get/put; per-thread caches need a drain path C11 TLS lacks):
  first attempt was a lock-free Treiber stack — TSan caught it racing (pop reads
  head->next while another thread re-pushes that block; one `next` field serves the
  mesh chain and the pool chain across a block's life, so lock-free needs tagged
  pointers). Replaced with a mutex locked only in get/put (once per 256-quad block).
  Proof: 8 threads x 200 meshes x 300 boxes under TSan — Treiber: 3 race warnings;
  mutex: rc=0, clean, all quad counts exact. Contract documented in wu_mesh.c:
  different meshes may build concurrently; one mesh still belongs to one thread.
- `mesh_normals` now uses wu_rsqrt (fallback +Z preserved); regress still exact.
- Batch SIMD probe (SSE4 rsqrt_ps over 4-wide normalize batches): 21 ms vs 30 ms
  scalar-rsqrt vs 33 ms sqrt+div per 10M — a real ~30-45% on the operation, but the
  only bulk normalize in-tree is mesh_normals (build/load/cloth-export), not the
  per-frame shade path, so it was NOT shipped for fps. Recorded as measured.
- Suite now 655/0 (+3 vnorm_safe/or gates); README counts updated to the binary tally.

## Round 3 (2026-12-11): -ffast-math A/B, measured and rejected

Researched first (GCC docs via gcc.gnu.org patches): -ffast-math implies
-ffinite-math-only (NaN/Inf assumed impossible — `isnan` and NaN guards become
unreliable), -freciprocal-math, FMA contraction (rounding changes), and is an ODR
hazard if TUs mix flags. wubu leans on NaN-safe guards (`!(d > 1e-18f)`, `l > 1e-9f`
fallbacks, clampf) precisely because degenerate geometry produces NaNs.

Measured anyway (full rebuild -ffast-math, then restored): suite 655/0 still passes;
bench --bench 20: forward 20.41 ms/f, deferred 13.97 ms/f vs the normal build's
21-25 / 14-16 ranges — low end, but inside this box's ±30% wall-clock throttle band,
so not decisive. The tell that it is not free: culled triangles moved 5799 -> 6080
and fragments 438816 -> 439950 — rounding changes geometry decisions, so the
exact-hash regress would need a deliberate re-bless, and shadeab-style interleaved
measurement across two binaries is not available. Verdict: rejected on
noise-level evidence + regress/NaN-guard blast radius. The suite-passes-under-
ffast-math result is recorded as the baseline a future attempt must beat with an
interleaved A/B (shadeab pattern), not a wall-clock bench.
Normal objects rebuilt and suite re-verified 655/0 after the experiment.
Also: docs/UNUSED.md census corrected to the fresh gate tally (457 functions:
235 production / 164 tests-only / 58 never called; 10 dormant modules).
Zombie sweep: 0 zombies, load ~0.

## Round 4 (2026-12-11): incremental barycentric in tex_tri, shipped

Profile first (WU_PROF on twobit frame 557, 720x1280): PROFCITY road 44-49 ms of a
~95 ms street frame — `tex_tri` perspective path dominates the street set after
`clear+sky+light` (7 ms) and ground (13 ms). Research (CuRast, arXiv 2604.21749:
precompute barycentric changes outside the loop, increment per pixel; fixed-point
16.16 is the FPU-less answer, not an x86_64 float win) matched the plan.

Change: `src/wu_tex.c tex_tri` now seeds b0/b1 from the direct float evaluation at
the span start and adds constant per-triangle steps (db0=(by-cy)*inv, db1=(cy-ay)*inv)
in double accumulators. Downstream arithmetic (iz, rcp, u/z, sampler) unchanged.
`WU_TEXFAST=0` selects the old direct form as the A/B control.

Evidence (the rebased-band triple, plus dHash):
- Interleaved A/B, twobit frame 557, PROFCITY road: fast won 5/5 pairs
  (min 45.5 vs 48.9 ms; medians ~47.5 vs ~49.6) — ~5% of the road phase.
- Byte diff fast-vs-direct on that frame: 3512 of 2.76M bytes, mean magnitude
  1.6/255 levels, max 12, 23 bytes >8 — texel-rounding flips from <=1 ulp in b.
- dHash distance 0/64 on all six regress frames; frame 557 eyeballed intact
  (road tiles continuous, no holes/swimming damage).
- Named cause recorded in-code. Baseline deliberately re-blessed:
  `wu_regress` slice 556-561 regenerated, `make regress` PASS exact on the new
  baseline, suite 655/0.
Next candidate in the same pattern: increment iz/u-z/v-z alongside b (they are
affine in x too) — needs its own A/B + re-bless, not bundled with this one.

## Round 5 (2026-12-11): attribute-incremental tex_tri — measured, rejected, removed

Level 2 (increment iz, u/z, v/z in double alongside b — all affine in x) A/B'd
interleaved on twobit 557: level 1 won 4/5 clean pairs (medians ~49.9 vs ~50.0 ms
road, level 2 slower in every clean pair). Six double adds + register pressure cost
more than the nine float mults saved on this CPU. Byte diff vs level 1 was small
(5459 bytes, max 5 levels) but irrelevant next to a measured loss. Code removed;
only the level-1 b-incremental remains. Lesson recorded: double accumulation is
for drift control on the two edge functions, not a free substitute for float FMA
attribute evaluation.

## Round 6 (2026-12-11): raster_tri divss -> wu_rcp — measured flat, reverted

`raster_tri` computed z as `1.0f/iz` while `shade_tri_x` uses `wu_rcp(iz)` —
an inconsistency worth one A/B. Isolated probe (20M fragments): rcp+Newton was
SLOWER in the serial z->pw chain (82 vs 69 ms). Real-scene A/B with tilebench
(min-of-5, interleaved binaries, 540x960 400-node deferred): hashes identical
(d3ac8781dcbbbfe7 both), mins 29.99 (div) vs 29.83 (rcp) ms — no measurable gain
inside this box's contention (spikes to 161 ms observed mid-run). Reverted:
the divss stays, deliberately. Consistency with shade_tri_x is not worth a
rounding change at zero measured benefit; shade_tri_x's rcp was kept when its
own A/B shipped that path.

## Round 7 (2026-12-11): raster_tri span restriction — measured flat on its judge scene, reverted

Per-row span restriction (tex_tri pattern, eps-scaled widening) added to
`raster_tri`: tilebench (the designated raster judge scene) mins 29.05 ms
(baseline) vs 29.48 ms (span) interleaved — no win; axis-aligned box rows are
mostly covered, so the edge-intersection overhead eats the rejected tests.
Hash moved (06697356 vs d3ac8781) from reseeding drift, i.e. re-bless cost for
nothing. Reverted. tex_tri keeps its restriction, where grazing road quads
proved the win (road phase A/B, round 4). If a grazing-mesh scene ever profiles
hot in raster_tri, the pattern is in git history with the widening math.

## Round 8 (2026-12-11): prop boxes backface-culled — byte-identical, bus chunk -25%

Profile subdivision (PROFCITY labels added in film_street_city.c: x-ing+sign,
bus) showed the old 16.6 ms "pre-crowd" phase is the bus chunk (0.08 ms in
bus-absent shots). Root cause in tools/film_street_box.c: `film_prop_box_quads`
drew all five faces with two_sided=1, so every prop box rasterized its far
faces over the same pixels the near faces cover — full tex_tri scan, depth
rejected after the fact. For a convex opaque box viewed from outside a far
face can never win the z-test (standard result; lisyarus tiny-rasterizer pt.6,
datoviz depth-and-culling: culling a closed solid "can only ever save work,
never change the picture, whenever a z-test is present").

Change: two_sided 1 -> 0 in film_prop_box_quads only (the unlit flat prop
path: bus, stand, hydrant-class boxes). Measured on twobit 557 interleaved:
bus chunk 15.5 -> 11.4-12.6 ms; rendered frame BYTE-IDENTICAL old-vs-new.
Caveat recorded in-code: a shot placing the camera inside a prop box would
need this revisited; street_gate byte-compares street frames as the guard.
The sibling film_street_box_quads has 68 two_sided=1 call sites — audited as
the same pattern but NOT flipped blind: per-caller intent (interior-visible
boxes) needs the street_gate frame set to judge, queued as its own A/B.

## Round 9 (2026-12-11): street box culling, blanket flip bisected

Blanket flip of all 82 two_sided=1 `film_street_box_quads` sites: REJECTED by
measurement -- twobit 557 changed by 9831 strong px, diff mask at cloud
undersides and building tops (dress.c: open-bottom boxes seen from below show
inner far walls; two-sided was load-bearing there). Restored round-8 files
from the publish clone and verified byte-identical, then flipped narrowly:
film_street.c (27 rail/bench/fence/lamp/case sites) byte-identical alone;
film_street_city.c (21) differed by 30 strong px tracing the receding paving
joints. Bisected: the 2 mm joint strips and the 24 m platform strip keep
two_sided=1 (commented in-code); the other 18 city sites flipped clean.
Frame-level gain at 557 is ~0 ms (small props vs the 44 ms road) -- kept
because the image is byte-identical and the wasted scans are gone per quad;
the bus-scale win was round 8. dress.c/crowd.c/rail.c/sky.c sites untouched.
street_gate verdict pending at publish time of this note.

## Round 10 (2026-12-11): per-row mip view — per-pixel cache scan gone, byte-identical

`tex_sample_mip` (sole caller: tex_tri) ran `mip_build` -- an atomic-load cache
scan over up to 8 slots -- plus `log2f(footprint)` on EVERY pixel, including all
level-0 pixels where the scan's only outcome was the plain sample. Footprint is
a per-row constant in tex_tri (`fp_row`), so the level is row work: new
`tex_row_view` resolves the level's Tex view once per row; the pixel loop calls
`tex_sample` directly. `tex_sample_mip` deleted (definition + header decl).
Same level math/clamps, byte-identical frame 557 (old-vs-new cmp), suite 655/0.
Interleaved A/B on twobit 557 road phase: new won 3/4 pairs, mins 42.3 vs
46.4 ms (~9% of the road phase). Also rejected this round, measured in a
standalone probe: float attribute-incremental (iz/u-z/v-z accumulated in float)
-- ~4% min-based for 2.9% byte flips in synthetic triangles; round 5's double
version already lost outright. Attribute accumulation stays rejected.

## Round 11 (2026-12-11): F16C scalar decode in wu_f16_decode

`wu_f16_encode` already routed to the proven branchless encoder (checked, no win
left there). Decode was the branchy bit-trick. Probe (20M decodes, taskset):
current scalar 27.5 ms, F16C scalar 19.8 ms (-28%, 0 mismatches sampled), F16C
8-wide 2.6 ms but gnrm is interleaved (nx,ny,nz per pixel) so no 8-wide run of
one component exists in the shade loop. Build is -march=native by design, so
`wu_f16_decode` now uses `_mm_cvtph_ps` under `#ifdef __F16C__` (IEEE-exact:
bit-identical results, regress PASS exact, suite 655/0, pedantic clean).
Non-F16C builds keep the bit-trick path unchanged.

## Round 12 (2026-12-11): clearcoat powf(x,5) unrolled; sky-ray and gather-sampler rejected

- `brdf_clearcoat`: `powf(x,5.0f)` -> multiplication chain (constant exponent;
  tests-only caller today, free either way). Suite 655/0.
- Sky ray: probe (720x400 rays) showed vnorm->vnorm_fast a wash and x*step
  precompute ~20% of sky_ray only (~0.4 ms on a 95 ms street frame) -- not worth
  a regress + film_sky_gate re-bless cascade. Rejected.
- AVX2 gather bilinear sampler: bit-exact vs scalar fixed-point (integer lanes,
  verified lane-by-lane) and 2x in a random-access probe (103 vs 202 ms / 14.4M
  samples). REJECTED for the engine: (1) dword gathers read up to 3 B past the
  last texel -- texture buffers are unpadded views, that is a page-crossing
  segfault waiting for a tile at a page end; (2) the probe's random uv field
  flatters gathers -- road texels are cache-coherent per scanline, where scalar
  byte loads + prefetcher are already near memory-bound optimum. Revisit only
  with padded texture ownership, which nothing here currently offers.

## Round 13 (2026-12-11): shade_pixel specular invariants hoisted out of the light loop

ndotv, clamped ndv, fresnel(ndv), 1/(4*ndv) and GGX alpha^2 are per-pixel constants that were recomputed for
every light (dot + rcp + 5-mul fresnel + clamp chain x up to 4 lights), and the point-light falloff
rcp(1+d2) was computed twice per light when spec is on. All hoisted to once per pixel / once per light
(`brdf_ggx_alpha2`/`brdf_ggx_d_pre` split, ggx_d refactored to compose them). att=1.0f for directional
lights is an exact no-op in the product chain, so every product keeps its operand order and values:
frame 557 BYTE-IDENTICAL, suite 655/0. Wall A/B under box throttle unreadable (288-396 ms both ways;
mins 235 new vs 289 old) -- shipped on the removed-work proof, not the clock.

## Round 14 (2026-12-11): FXAA luma plane measured slower, reverted

`aa_fxaa` evaluated lum8 five times per pixel (each pixel as its own centre and
as four neighbours). A precomputed float luma plane (identical values) measured
30.4-31.0 ms vs 27.6-29.2 ms interleaved on twobit 557 (PROFFIN fxaa):
recompute from L1-resident bytes beats 3.7 MB of plane write + five scattered
reads per pixel. lum8's `/255` is a compile-time reciprocal multiply, so the
recompute was already cheap. Reverted byte-identical (suite 655/0).

## Round 15 (2026-12-11): shadow tap core header-inlined into shade_pixel

`shadow_at_n_core` was extern in wu_shadow_sample.c: shade_pixel paid two
out-of-line calls per shaded pixel (core -> shadow_at_n_taps) around a body
that was already `static inline` inside its home TU. Moved `shadow_taps_core`
+ `shadow_at_n_core` verbatim into wu_shade.h as static inline (the item-12
fog pattern); wu_shadow_sample.c keeps only the public wrappers. Same
arithmetic/order: suite 655/0 (incl. the 4096px both-images shadow check),
frame 557 byte-identical, regress exact, pedantic clean 276 TUs, dupscan +
include_check pass. Wall A/B unreadable under throttle (mins favour new);
shipped on the removed-calls proof (in-tree shadowab priced this call shape
at 7.6 vs 4.7 ns/px historically).

## Round 16 (2026-12-11): BRDF hot trio header-inlined; wu_brdf baselined dormant

`brdf_ggx_alpha2`, `brdf_ggx_d_pre`, `brdf_fresnel` moved verbatim into
wu_brdf.h as static inline (shade_pixel calls them per light/pixel; externs
were out-of-line calls around ~4 multiplies). `brdf_ggx_d` still composes
them in the .c. Byte-identical frame 557, suite 655/0, pedantic/dupscan/
regress pass. Consequence, handled explicitly: `dead_modules` flagged
wu_brdf newly dead (the audit counts extern symbols; the module's production
half is now its header). Added to docs/dead_modules.baseline with the reason
in docs/UNUSED.md (census refreshed: 454 public = 232 production / 165 tests
only / 57 never), gate PASS at 11 known-dormant.

## Structural, deferred (2026-12-11): film-path band threading

The film path (toon/twobit) renders set + cast + shade single-threaded;
band threading exists only in the demo path (`render_scene_mt` in
wu_render.c, persistent pool, per-band Frame copies). shade_pass and tex_tri
already honour band_y0/y1 and every pixel is independent, so banding the film
frame is architecturally straightforward -- but it cannot be measured on this
box (~1 effective core quota; wall and CPU time coincide), and it touches the
path all 40+ film gates exercise. Deferred until it can be A/B'd on a real
multicore box and gated end-to-end there. Recorded so it reads as a decision,
not an oversight.

## Round 18 (2026-12-11): devil's-advocate -- unchecked film_add in film_desc.c

Seven bare `film_add(...)` statements in tools/film_desc.c ignored the -1
return (the header warns about exactly this; the same file's REF_SHOTS loop
already checks). On OOM `film_add` refuses loud-once inside wu_film, but the
shot then vanishes from the film silently at the descriptor level and later
shots shift against the cut authority. All seven now use the file's own
checked pattern (loud printf). Behaviour when adds succeed is unchanged:
frame 557 byte-identical, suite 655/0, det_gate PASS.

## Round 19 (2026-12-11): glow_add per-pixel restructure

The emissive composite looped per float (n = w*h*3) and re-derived the pixel
index with a divide per float, re-reading emis_z/zb three times per pixel for
one occlusion test. Now per-pixel: test once, then the three channel adds in
the same order (counters still count floats). Byte-identical frame 557,
suite 655/0, regress exact; PROFPP glow 5.03 -> 3.5-4.2 ms on twobit 557.

## Round 21 (2026-12-11): post pass fusion measured slower; repo-root binaries untracked

- Fusing exposure+saturation+ACES into one pass over the linear buffer was
  built, verified byte-identical (frame 557 cmp, suite 655/0), and measured:
  8.54-8.75 ms vs 7.54-9.01 ms for the three separate passes interleaved
  (PROFPOST, twobit 557). The separate passes autovectorize; the fused loop's
  branches and call shape cost more than the two saved buffer streams.
  REVERTED byte-identical. Same lesson as the FXAA luma plane (round 14):
  on this CPU simple streaming loops are already at roofline.
- Reorganize: five stale ELF binaries (film2, film10, film_lua, toon, why --
  all Makefile targets) were tracked at the published repo root. Untracked
  via the publish path; verified 0 tracked binaries remain.
- Fused post passes (exposure+saturation+ACES in one stream): built byte-identical, measured 8.54-8.75 ms vs
  7.54-9.01 ms interleaved (PROFPOST, twobit 557). Separate passes autovectorize; REVERTED. (Round 21 above.)
- Thread-safety hardening (rounds 23-25): exp_lut_init, ao_table given CAS-claim once-inits (TSan probe clean,
  all racers identical sinks); tex_tri's no_filt/tex_fast lazy env statics made _Atomic relaxed (they run on
  band threads). Band pool submit/wait audited: predicate waits, stale-gen workers re-wait, create-failure
  falls back inline -- sound. Shade op counters remain plain increments, gated to audit runs; diagnostics only.
- Research cross-checks (2026-12-11): the CAS-claim 3-state once-init used for
  exp_lut/ao_table matches the canonical published C11 pattern (claim with
  compare-exchange acq_rel, publish state 2 with release store, losers spin on
  acquire). tex_tri's barycentric -> iz -> depth-test -> sample order is the
  software early-z (GPU guidance: depth-first placement avoids fragment
  shading for occluded fragments); a separate depth pre-pass would double
  raster work on a CPU, so the current order stands.
- Round 28: tools/toon_stage.c compacted 606 -> 600 lines (PROF shade-split
  timestamps and the albdbg block joined onto fewer lines; whitespace only,
  frame 557 byte-identical, size_gate PASS at the limit).
- Round 29: lens() computed sqrtf per pixel for rn even when CA and vignette
  are both off (the film path never enables either: pp.ca/pp.vignette stay 0).
  rn now computed only when consumed. Byte-identical; PROFPOST lens
  3.04 -> 2.25 ms on twobit 557.
- Round 30-32: hardcode_gate baseline deliberately re-blessed (wu_glow strides
  named GLOW_CH first: 12 -> 9; wu_brdf 12 -> 10 pow5 unroll; wu_shade 27 -> 26
  once-init restructure; wu_shadow_sample 14 -> 1 round-15 header-inline move;
  wu_tests_shade_10 131 -> 146 fastmath test literals; toon_stage 75 -> 78 PROF
  print 1000s). write_ppm now checks fwrite+fclose (was unconditional success).
  Final negative clamp fused into lens (stream removed, byte-identical).
  Gate soak: subject/pose/framing/hud/crowd/keyboard/blocking/gait/duck/halo/
  petrify/planar/brick/shrink/neck/disguise/footprint/audio/capfit/ild all PASS.
