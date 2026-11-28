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

### 4. Shadow-aware ink
Ink on a shadowed surface should stay visible (a black line on a black shadow disappears). Gate: ink
pixels inside the shadow footprint remain above a minimum contrast against their own surface.

### 5. Incremental edge functions in the raster inner loop
Three barycentrics per pixel become two adds. The raster is ~4.9 ms of a ~9.2 ms frame.
Gate: same image (max channel diff 0 vs current), raster ms measurably lower, reported both ways.

### 6. Tile-based binning for the threaded path
Bands already parallelise; binning triangles per tile would cut the per-band iteration over every
triangle. Gate: identical image, and a scene with 400+ primitives shows a lower total ms.

### 7. 16-bit output (PPM P6 → PNM maxval 65535) or float EXR
Cartoon gradients band at 8 bits after fog. Gate: round-trip a frame through the writer and read back
756 unique levels or more on a gradient ramp.

---

## DONE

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
