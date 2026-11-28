# STEPLOG — wu3d (devil's-advocate loop)

Findings from running the mindpalace four-phase loop against `src/wu3d.c`. Each entry follows the
palace finding template: claim, evidence, negative control, gate, status. A gate that passes with and
without the fix is not recorded here.

---

### Step 0001 — sunlit scene rendered through the host was black-fogged
- **Claim:** the fog table is initialised only in `wu3d.c`'s `main()`, so every other entry point
  (notably `wuapi.c`, whose `main()` is its own) evaluated fog against a zeroed table.
- **Evidence:** `probe_fog.c` includes the engine with `WU3D_NO_MAIN` and calls `fast_exp_neg(1.0f)`
  without any engine entry point having run. Pre-fix output:
  `exp(-1) via engine table: 0.000000  (true value 0.367879)` — a fog factor of zero means
  *no* transmittance, i.e. the fog colour replaces the surface completely.
- **Negative control:** the same probe built against the pre-fix source printed `0.000000`.
- **Smallest real increment:** lazy init inside `fast_exp_neg`; removed the eager call from `main()`
  so the defect cannot hide again, and made the first assertion in the suite the table self-test.
- **Gate:** `./probe_fog` → `0.367879`; suite → `PASS fog: exp table initialises on first use`.
- **STATUS: CLOSED**

### Step 0002 — a camera pointed straight down collapsed to one pixel column
- **Claim:** `cam_make` takes `right = cross(fwd, up)`; with `fwd` parallel to the world up vector the
  cross product is zero, `vnorm` falls back to `(0,1,0)`, and the basis degenerates.
- **Evidence:** `probe_cam.c`, top-down camera from `(0,5,0)` to the origin. Pre-fix:
  `right(0.000 1.000 0.000) up(0.000 0.000 -0.000)`, and both `world x=+1` and `world z=+1` projected
  to the identical pixel `col -64.5 row 100.0`. A whole frame collapses onto a line.
- **Negative control:** the pre-fix probe output above; the post-fix probe gives
  `right(-1 0 0) up(0 0 1)` and the two points at `(107,100)` and `(150,57)`.
- **Smallest real increment:** if `|cross(fwd, up)| < 1e-4`, use `(0,0,1)` as the reference axis.
  Normalise `up` as well, so the basis is orthonormal by construction.
- **Gate:** `PASS camera: looking straight down keeps a 2D basis -> (107,100) vs (150,57)` and
  `PASS camera: degenerate case still orthonormal -> dots 0.0e+00 0.0e+00 0.0e+00`.
- **STATUS: CLOSED**

### Step 0003 — sanitizers over the whole suite and the bench
- **Claim:** there are no heap errors or leaks in the test path, the demo render, or the threaded bench.
- **Evidence:** `gcc -fsanitize=address,undefined` over `wu3d.c`; three runs (``, `--no-test`,
  `--bench 3 --threads 4`) all exited 0 with no `ERROR`/`SUMMARY`/`runtime error` lines; 45 PASS lines
  printed under ASan.
- **Negative control:** not applicable — this is a negative result, recorded so a later change that
  introduces a leak has a baseline to fail against.
- **Smallest real increment:** none; the run is the artifact.
- **Gate:** `EXIT=0` for all three invocations.
- **STATUS: VERIFIED_NEGATIVE**

### Step 0004 — the cull counter changed meaning with thread count
- **Claim:** `tris_culled` incremented once per band, so at 4 threads it reported 4× the real culls
  (23,196 for 5,799 triangles). A metric that scales with the worker count cannot be used to judge a
  culling change.
- **Evidence:** `--bench` reported `culled 23196` at 4 threads and `5799` at 1 thread for the same scene.
- **Negative control:** the 4× ratio itself; after the fix both counts are 5,799.
- **Smallest real increment:** cull against the *image* rectangle, not the band (a band rejection is
  not a cull), and let only the band owning row 0 increment the counter.
- **Gate:** `PASS metric: cull count is thread-count independent -> 5799 vs 5799`.
- **STATUS: CLOSED**

### Step 0005 — depth resolution at distance
- **Claim:** storing view-space z (rather than 1/z) with a linear depth test resolves small separations
  far from the camera, so the 0.05 near clip does not force z-fighting on wide exteriors.
- **Evidence:** two quads 0.02 apart at 40 units and again at 200 units, drawn far-then-near; the near
  one wins in both cases (`PASS depth: 0.02 separation resolves at 40 and 200 units -> 0 failures`).
- **Negative control:** the test also re-runs the same pair at 1/5 the distance; a comparison that
  only worked near the camera would fail the 200-unit case.
- **Smallest real increment:** none needed — recorded so a future switch to a 1/z buffer has to beat it.
- **Gate:** the two-distance assertion above.
- **STATUS: VERIFIED_NEGATIVE**

### Step 0006 — deep rig hierarchy
- **Claim:** `node_find` recurses once per level and world transforms compose by multiplication, so a
  deep chain could overflow the stack or accumulate error.
- **Evidence:** a 400-level chain; `node_find(root,"d399")` returns the node, and the accumulated
  translation after `node_update` is `y 4.0000` for 400 × 0.01.
- **Negative control:** the accuracy assertion fails at 1e-3 if the composition double-applies a level,
  which is the bug class that a flat test tree hides.
- **Smallest real increment:** none; 400 levels is far past any rig this engine will carry.
- **Gate:** `PASS hierarchy: find works 400 levels deep`, `PASS ... 400 accumulated transforms stay
  accurate -> y 4.0000`.
- **STATUS: VERIFIED_NEGATIVE**

### Step 0007 — no ink: the engine rendered but did not draw
- **Claim:** a cartoon renderer needs an outline pass, and the deferred G-buffer already carries what
  one needs (depth + normal), so this is detection, not modelling.
- **Evidence:** `ink_pass` marks a pixel when a right/down neighbour is background (silhouette), differs
  in relative depth by > 2% (hard step), or differs in normal beyond cos 0.86 (crease); it then darkens
  that pixel by 0.70. On a 24×16 sphere at 240×240: **481 ink px out of 13,643 covered** — a rim, not a
  fill — with the interior still at r=167 and the silhouette at r=19.
- **Negative control:** the "rim not fill" assertion (painted < covered/3) fails immediately if the
  detector tests the pixel against itself or floods.
- **Smallest real increment:** one post pass over the image, no extra geometry, no second render.
- **Gate:** four ink assertions; demo frame reports 2,842 ink px at 540×960.
- **STATUS: CLOSED**

### Step 0008 — the frame had no shadow at all
- **Claim:** `Frame` carried `smap/smat/ssize/stan/sbias` and `shadow_at()` read them, but nothing in
  `wu3d.c` ever filled them, so the shadow term was identically 1.0 — "fully lit" for every pixel of
  every frame the engine has ever produced.
- **Evidence:** `shadow_build` rasterises depth from a camera at the light (256x256, 80 deg, bias 0.02):
  **35,766 texels** written. With a ball 0.55 above a floor and an overhead light, the floor directly
  under it averages **23** while open floor a metre away averages **46**.
- **Negative control:** with the map absent the same sample read **25 vs 0** (the "lit" sample was
  uninitialised), and the 1.4x brighter-than assertion fails immediately.
- **Smallest real increment:** a light-space z-rasteriser and one matrix build; the lookup, the bias and
  the per-pixel call were already there.
- **Gate:** `PASS shadow: depth map built -> 35766 texels`, `PASS ... floor under the ball is darker ->
  23 shadowed vs 46 lit`; suite 55/55.
- **STATUS: CLOSED**

---

## Standing gates

| Gate | Command | Result |
|---|---|---|
| engine suite | `./wu3d` | 55/55 |
| host suite (Wua) | `./wu3d_host` | 17/17 |
| render bench | `./wu3d --bench 10 --threads 4` | 4-thread image == 1-thread, max diff 0 |
| sanitizers | `-fsanitize=address,undefined ./wu3d_asan` | exit 0, no findings |
