# WORKQUEUE — wu3d

A fresh session has no memory of the last one. This file is the memory. Read it, take the top item,
finish it, move it to DONE with the gate that proves it, and commit. Do not take two items at once and
do not rewrite the queue to look productive.

Rules:
1. Every item must end with a **gate** — a command whose output proves it (test count, ms, pixel count,
   max channel diff). No gate, no DONE.
2. If an item fails twice, move it to BLOCKED with what you tried. Do not delete it.
3. Build: `gcc -O3 -march=native -std=c11 -o wu3d wu3d.c -lm -lpthread`
4. Host: `make host && ./wu3d_host` (needs `third_party/Wua`; `make host` fetches it)
5. Publish: `bash /opt/data/work/wuBu3D-publish.sh "<message>"` then verify
   `git rev-parse HEAD` equals the remote, and every path touched returns HTTP 200.
6. Never claim a number you did not print.

---

## OPEN

### 11. Per-pixel shading dominates the frame — the cause is shader arithmetic, not the G-buffer
Measured with `tools/tilebench.c --decompose` (400 nodes, 540×960, 1 thread, **interleaved inside one process**, min of
5 — sequential runs drifted 94 → 32 ms on the same build):

- raster + shade + fog: **89.96 ms**
- raster + shade, no fog: **82.69 ms** → fog costs **7.26 ms**
- raster only: **12.21 ms** → **shading costs 77.75 ms (86 %)**

The first hypothesis here was cache misses in the deferred G-buffer (albedo 3 B, normal 12 B, world position 12 B,
depth 4 B per pixel, ~15 MB touched per pass). **`tools/shadebench.c` refutes it:** calling `shade_pixel` directly with
no G-buffer and no rasteriser costs **174 ns/px** — the entire shading cost reproduces itself in isolation, so the
buffer layout is not where the time goes.

Further decomposition of the shader itself (`shadebench`, radius 0, min of 5):

- 2 lights + fog: **177 ns/px**
- 2 lights, no fog: **155 ns/px**
- 1 light, no fog: **156 ns/px**
- **0 lights, no fog: 149 ns/px**

So there is a **149 ns/px floor that has nothing to do with lights or fog**, and lights cost about 3 ns each. The
unconditional remainder is `shadow_at` plus the rim term — and `shadow_at_taps` returns immediately when
`shadow.smap` is NULL, which it is in that bench, so the remainder is the rim term's `sqrtf`/normalise plus the call
overhead on a shared core running at roughly one effective CPU. With a 0.35 m light radius the soft-shadow path costs
**298 ns/px**, i.e. the blocker search roughly doubles the shader — that one is real and worth knowing before any scene
turns soft shadows on.

Gate, unchanged: identical image hash, and a lower min-of-N ms for the same scene and resolution.

Next candidates, in order of expected value and risk:
1. Cut one `sqrtf` out of the rim term (the view vector is shared by every pixel on a planar surface at the same depth
   bucket) — arithmetic, testable, cheap.
2. SIMD the shader four pixels at a time. This is the only change that can plausibly halve 78 ms, and it is a large
   change to the hottest function in the engine.
3. Nothing about the G-buffer: that hypothesis is dead, with the number that killed it.


---

## DONE

### 6. Tile-based binning for the threaded path — REFUTED WITH NUMBERS, not implemented
The item assumed the per-band iteration over every triangle was a real cost. Measured on a 400-node grid scene
(`tools/tilebench.c`, min-of-3, 540x960): **1.01 ms at 54x96** (5,184 px) against **94.44 ms at 540x960** (518,400 px).
Traversing and setting up all 400 nodes costs about **1 ms**; the other ~93 ms is rasterising and shading pixels.
Binning could therefore save at most ~1 % while adding an index build, and the item's own gate — "400+ primitives
shows a lower total ms" — would pass only as noise. Four threads measured **82.00 ms** and **132.42 ms** on separate
runs of the same build, so the box cannot even resolve a 1 ms difference. Closed without code.


### 7. 16-bit output (PPM P6 → PNM maxval 65535) — DONE
`src/wu_iout.{c,h}`: `ppm16_write/read/levels`, maxval 65535, big-endian. Gate passes with room: a 1024-step
ramp round-trips to **1024 levels** against **237** at 8 bits, and the reader **refuses an 8-bit file** instead of
shifting its bytes. The part that mattered was not the writer: `shade_pass` computed radiance in float and threw it
away in `to8`, so a "16-bit" file would have carried 8-bit data — found by rendering, not by the ramp gate. With
`Frame.hdr` keeping what `to8` truncates, the bench frame reports **65 unique red levels at 8 bits and 11,710 at
16 bits (×180)**. `tools/grad16.c` is the tool gate and exits 3 when a frame shows no gain.


### 5. Incremental edge functions in the raster inner loop — DONE, but not incrementally
**The form the queue asked for fails the queue's own gate.** Incremental accumulation (w0 += dw0dx per pixel,
re-seeded each row) compiles, keeps coverage identical at 282,478 px, and passes all 382 tests — and moves the image
hash from `4b769e29` to `ca499b66`. Accumulated float error along a row is not the original expression, and "max
channel diff 0 vs current" rules it out. A first attempt also dropped 14 % of coverage because `continue` skipped the
increment; that one was my bug, not the technique's.

**What shipped instead: row-invariant terms hoisted.** `(cy - py)`, `(by - py)` and `(ay - py)` do not change across a
row, so they are computed once per row rather than once per pixel — four subtractions per pixel become none, and it is
**bit-exact**, because the same values are multiplied in the same order and round identically.

Gate, both halves:
- image: hash **4b769e2962d17153 before and after**, coverage **282,478 px**, forward == deferred, deterministic across
  two runs;
- time (min of 6, interleaved with the old build to survive a loaded box): **forward 29.82 → 29.03 ms**,
  **deferred 21.77 → 21.52 ms**. Small — ~2 % — because the loop is dominated by shading and memory, not by two
  subtractions per pixel. The queue's estimate that the raster is ~4.9 ms of a 9.2 ms frame is not what this scene
  shows at 540x960.
**Tool:** `tools/raster_ref.c` — renders the bench scene, prints an FNV hash plus coverage, and `--time N` reports the
minimum of N renders for both paths.


### 4. Shadow-aware ink — DONE
Ink was a pure multiply, `v * (1 - s)`, and a multiply can only remove the value a pixel has. On a
surface the shade pass has already pushed to black there is nothing to remove, so the line wrote the
same number back and vanished — exactly where a drawing needs the edge most. `ink_apply(f, v, strength,
weight)` now darkens while the subtraction supplies `ink_min_contrast * weight` levels, and reflects
instead when the surface is darker than that floor itself: the same contrast, above the surface. The
floor is scaled by the depth weight so distance may thin a line but blackness may not erase it, and it
only engages below the floor, so a faint line on a bright surface (a far line, a low strength) is left
alone rather than turned into a highlight. `Frame.ink_min_contrast` is 14 levels, set in `frame_alloc`;
0 is the old multiply exactly, which is what the hand-built frames and the negative control use.
`Frame.inkm` (one byte per pixel, calloc'd, freed in `frame_release`) publishes the pixels the pass
decided to draw, so the test measures the line the engine actually painted instead of re-deriving the
detection rule.
Gate output (black cube on a shadowed floor, 320x320, 9-tap PCF, ink px read through `f->inkm`):
```
PASS  ink shadow: a lit pixel still just darkens -> 50.0 (want 50.0)
PASS  ink shadow: a black pixel is lifted by the floor -> 14.0 (want 14.0)
PASS  ink shadow: 60 is dark enough to subtract, not to lift -> 15.0 (want 15.0)
PASS  ink shadow: a far line is thinned by weight, not lifted -> 50.1 (want 50.1)
PASS  ink shadow: floor 0 is the old multiply -> 10.0 (want 10.0)
PASS  ink shadow: no pixel above 64 is ever brightened by the line -> 0
PASS  ink shadow: the pass publishes what it drew -> 35766 texels, 509 px, mask 509
PASS  ink shadow: the line crosses the shadow and a black face -> 282 px in footprint, 223 on black
PASS  ink shadow: every shadowed ink px keeps its contrast -> min 13.0 levels (floor 8)
PASS  ink shadow: the shadowed line is not merely legible, it reads -> mean 14.0 levels
PASS  ink shadow: no shadowed ink px falls under 8, none is invisible -> 0 under, 0 invisible
PASS  ink shadow: the lift never brightens a lit surface -> 0 px
PASS  ink shadow: floor 0 draws the same line, only quieter -> 509 px, 282 in footprint
PASS  ink shadow: without the floor the black face's line is invisible -> min 0.0, 223 under 8, 223 unseen
```
382 passed, 0 failed (368 before this item). Negative control: collapse `ink_apply` to `return
v * (1 - s)` — the old code — and 4 of the 14 fail: lift 0.0 instead of 14.0, min contrast 0.0, mean
3.7 levels, 223 of 282 shadowed ink px under 8 and literally unchanged, and the binary exits 1.
A sphere does not reproduce the defect: its 18-degree segments never trip the normal test and its
silhouette carries the rim lift, so its darkest ink pixel still removed 4-5 levels. A cube's 90-degree
edges put the line in the middle of a face, where albedo 0 stays 0 and the multiply removed nothing —
which is why the gate uses a cube. Item 3's numbers are bit-identical after this change (near 0.755,
far 0.241, 14.0 levels; outline 481 px, rim 19 vs centre 167) and the demo still inks 2,826 px, because
the floor only engages on surfaces darker than the floor itself.

### 3. Ink line weight by depth — DONE
`ink_pass` multiplied every line by one global strength, so a rim two metres from the lens and a rim
thirty metres out came back identical. It now multiplies by `ink_weight_at(f, z)`: a smoothstep from
1.0 at `f->ink_near` (2.5) to `f->ink_far_scale` (0.22) at `f->ink_far` (35.0), held at that floor
past `ink_far`. The three are `Frame` fields set in `frame_alloc`, like the shadow filter, so a shot can
retune the curve; a zero-filled Frame (`ink_far <= ink_near`) falls back to weight 1.0, which is why the
hand-built frames elsewhere are untouched. Attenuating the darkening *is* fading toward the fog colour:
at weight 0 the pixel keeps the value the shade pass already fogged toward `fogc`.
Gate output (two spheres, one image, same angular size at 4 and 30 units):
```
PASS  ink depth: weight is full at the near plane -> 1.000
PASS  ink depth: the curve holds its floor past the far plane -> 0.220 / 0.220 (floor 0.220)
PASS  ink depth: weight falls monotonically -> 0.995 0.895 0.565 0.270 0.220
PASS  ink depth: both lines are drawn -> 563 px painted, 280 near, 283 far
PASS  ink depth: the near line darkens its surface -> 56.4 levels
PASS  ink depth: the near line carries its full weight -> mean 0.755
PASS  ink depth: the far line is lighter but still visible -> 0.241 vs 0.755 near (32% of it)
PASS  ink depth: the far line still darkens its surface -> 14.0 levels
```
294 passed, 0 failed. Negative control: collapsing `ink_weight_at` to `return 1.0f` (one global weight,
the old behaviour) fails 3 of the 8 — floor 1.000/1.000, non-monotone 1.000 everywhere, far line at
100% of near — and the binary exits 1. The old single-sphere ink checks still pass unchanged (481 px,
rim 19 vs centre 167).

Prerequisite fixed on the way: `make host` did not build at this HEAD. The module split lost wuapi.c's
transitive `<stdio.h>` (it opens the script file), the host rule linked `wu_main.o` alongside wuapi.c's
own `main` (duplicate symbol), and it never added `-I$(WUA)/src` for `wb_lv.h`. Makefile now filters
`wu_main.o` into `HOST_OBJS` and passes the Wua include path; wuapi.c includes `<stdio.h>`. `wu3d_host`
builds, its 17 ABI checks pass, and `./wu3d_host examples/hello.lua` still renders 299,162 px.


### 8-10. Face decals, captions, colour grading — DONE
`node_face()` parents eye/mouth cards to a head (two-sided, unlit, so they travel with it and never go
dark); `draw_caption()` paints screen-space type after the grade; `grade_pass()` with DAY/NIGHT/SUNSET/
HORROR presets. Gate: eyes paint 2,799 dark px, decals follow the head, caption 1,170 px, DAY identity,
NIGHT r 56->19 and blue/red 0.72 -> 1.30. Suite 66/66.

### 1. Shadow map — DONE
Light-space depth map (`shadow_build`/`shadow_draw`/`shadow_raster_tri`), one 256x256 map, `shadow_at`
unchanged. Gate output:
```
PASS  shadow: depth map built -> 35766 texels
PASS  shadow: sample points are on screen -> (100,117) and (163,131)
PASS  shadow: floor under the ball is darker -> 23 shadowed vs 46 lit
```
Negative control: the darker-than check (lit mean must exceed shadowed mean by 1.4x) fails outright if
the map is empty or the lookup returns 1.0 everywhere — which is exactly what the engine did before.
Next: PCF, since one tap gives stair-stepped edges.

### 2. PCF on the shadow lookup — DONE
`shadow_at` is now `shadow_at_taps(f, p, taps, spacing)`; `shadow_at` is a one-line wrapper that reads
`Frame.pcf` / `Frame.pcf_texels` (defaults 1 / 1.0, set in `frame_alloc`). 9 taps runs the same depth
test on the 8 neighbour texels and averages, so the silhouette becomes a 3-level ramp instead of a
flip. Off-map taps count as lit, matching the single tap's edge rule. Gate output:
```
PASS  pcf: scene renders against a shadow map -> 35766 texels, 39044 px
PASS  pcf: one tap leaves a stair-stepped silhouette -> 944 hard edge px
PASS  pcf: 9 taps cut the hard edge px -> 944 -> 54 (94% fewer)
PASS  pcf: partial shadow px exist only with taps -> 0 -> 3560
PASS  pcf: the filter moves px on the silhouette only -> 3560 px changed
PASS  pcf: interior shadow area holds within 2% -> 1858 vs 1858 px of 33830 (0.00% off)
PASS  pcf: the shade pass uses it -> 3560 px differ, max channel diff 74
PASS  pcf: interior px with an unchanged term shade identically -> 32998 px, max diff 0, 832 touched
```
77 passed, 0 failed (the binary printed 60 before this item). "Hard edge" = an adjacent pixel pair
flipping the shadow term by more than half the range; the term is sampled per visible pixel from the
G-buffer world position, so it is the number the shade pass consumes. Negative control: collapse the
tap loop to one sample (`if (taps >= 0)`) and 4 of the 8 checks fail — 944 -> 944 (0% fewer), penumbra
0 -> 0, 0 px moved, 0 px differ — and the binary exits 1.
Found on the way, because "keep both binaries green" could not be met without it: `wu_set_parent`
detached a node but left `scene.root->last` pointing at it, so the next root append followed the stale
tail into the moved subtree. That is why the host's layout script lost p3 and then segfaulted on the
NULL lookup, and why `wu.count()` read 1 instead of 2. `node_detach` now repairs the tail; host prints
17 passed, 0 failed (it segfaulted before this fix).

---

## BLOCKED

(nothing yet)
