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

### Step 0009 — backface culling deleted every two-sided card
- **Claim:** the cull added with deferred shading removes any triangle whose normal faces away, so
  cards, leaves, decals and backdrops — geometry with no back face — stopped drawing.
- **Evidence:** `probe_states.c` renders a single card wound away from the camera. With the cull in
  place: **0 px covered, 2 triangles culled**. A cartoon engine that cannot draw a painted backdrop is
  broken, and no existing test noticed because every test uses closed primitives.
- **Negative control:** the probe runs the same card twice, with `two_sided` off and on —
  **0 px** vs **12,996 px** — so the flag is what changes the outcome, not the scene.
- **Smallest real increment:** a per-node `two_sided` flag threaded through both raster paths; the
  cull stays on by default for solids.
- **Gate:** `PASS cull: two-sided card draws from its back face -> 7396 px` and
  `PASS cull: one-sided card still culls its back face -> 0 px`.
- **STATUS: CLOSED**

### Step 0010 — the shadow map leaked 256 KB per run
- **Claim:** `frame_release` frees the buffers `frame_alloc` owns; `smap` is allocated by
  `shadow_build`, so it was never freed.
- **Evidence:** `-fsanitize=address,undefined` over the suite: `LeakSanitizer: detected memory leaks /
  Direct leak of 262144 byte(s) in 1 object(s)` — exactly 256×256×4, one shadow map.
- **Negative control:** the same ASan run before the shadow feature was exit 0 with no leaks.
- **Smallest real increment:** free `smap` in `frame_release`.
- **Gate:** suite and bench both `EXIT=0`, 57 PASS, no `ERROR`/`SUMMARY` lines.
- **STATUS: CLOSED**

### Step 0011 — appending children was O(n^2)
- **Claim:** `node_add` walked to the tail on every append, so a wide scene cost quadratic time and
  every layout pass got slower as the scene grew.
- **Evidence:** 5000 children took **24.0 ms**.
- **Negative control:** the same probe after the tail pointer: **0.9 ms** — 26x, which only happens if
  the walk is gone.
- **Smallest real increment:** a `last` pointer per node, recomputed once if the tail was detached.
- **Gate:** `C  5000 children appended in 0.9 ms`.
- **STATUS: CLOSED**

### Step 0012 — a 4K deferred frame is 269 MB with no ceiling
- **Claim:** the G-buffer grew the per-pixel cost to 34 bytes, so production resolutions can exhaust
  memory with no diagnostic.
- **Evidence:** 540x960 = 16.8 MB, 1080x1920 = 67.2 MB, 2160x3840 = **268.9 MB**.
- **Negative control:** a 5000x5000 deferred alloc (~811 MB) now prints a refusal instead of dying:
  `frame_alloc: 5000x5000 deferred needs 811 MB, over the 512 MB ceiling`.
- **Smallest real increment:** compute the size first, refuse above 512 MB with a message.
- **Gate:** `E  5000x5000 deferred alloc: refused (guard works)`.
- **STATUS: CLOSED**

### Step 0013 — publisher and scheduled runner could interleave
- **Claim:** the cron job and an interactive session both run `wuBu3D-publish.sh`; two concurrent
  `git add -A && commit && push` in one worktree corrupt the index or reject the push.
- **Evidence:** the script already fetched and rebased (`git rebase -q FETCH_HEAD`, line 51), so the
  divergence case was covered — but it had **no lock**, so two runs could stage and commit in one
  worktree at the same time. Correcting this entry: my first draft claimed there was no pull either,
  which the file disproved when the patch refused to apply twice.
- **Negative control:** `flock -n` returns immediately when the lock is held — a second invocation
  prints `publish: another run holds the lock` instead of proceeding.
- **Smallest real increment:** `flock -n` around the whole publish. The rebase half already existed
  and was left alone.
- **Gate:** publish prints `pushed ... / verified: remote main == ...` under the lock.
- **STATUS: CLOSED**

### Step 0014 — the engine could not put a word in the world
- **Claim:** every film in this style carries its story in readable type inside the scene (billboards,
  shop signs, one-word captions). wu3d had no text primitive at all.
- **Evidence:** reference study `docs/REF_paper.md` (Stellan, 174.1 s, 122 cuts, mean shot 1.43 s) — the
  sign "DRINK MORE MILK" is a world object, not an overlay. After adding a 5x7 font:
  "MILK" -> **108 quads, 383 lit px**; four spaces -> **0 quads, 0 px**; width linear at 1.440 vs 2.880.
- **Negative control:** the space test is the negative control for a missing-glyph bug — a fallback that
  rendered a box would have produced quads for spaces too.
- **Smallest real increment:** a 40-glyph bitmap table plus a quad emitter that reuses the existing
  triangle rasteriser with a flat (unlit) flag.
- **Gate:** `PASS text: MILK draws -> 108 quads, 383 lit px`, `PASS text: spaces draw nothing`,
  `PASS text: width is linear in length -> 1.440 vs 2.880`; suite 60/60.
- **STATUS: CLOSED**

### Step 0015 — the ink pass was eating the type it framed
- **Claim:** `ink_pass` marks any pixel adjacent to background or a normal/depth step. A glyph at sign
  size is 1-2 px thick, so every letter edge qualified and the sign rendered olive instead of cream.
- **Evidence:** the first render showed "DRINK MORE MILK" at roughly 30% of its intended brightness with
  7,032 ink px in the frame, versus 2,842 once the order was fixed.
- **Negative control:** the same frame re-rendered with ink before type — the sign is cream and the ink
  count drops by 4,190 px, all of it previously landing on glyph edges.
- **Smallest real increment:** call `ink_pass` before `draw_text3d`.
- **Gate:** frame output `wrote /tmp/wu3d.ppm (540x960, 2842 ink px)` and the image reads cream.
- **STATUS: CLOSED**

### Step 0016 — the relay's hashed identity was not in the allowlist
- **Claim:** `/goal` on this deployment fails with the generic failure reply because the relay delivers a
  hashed principal (`h:3dcd2e55ee`) while `TELEGRAM_ALLOWED_USERS` held only the numeric id, so an event
  without the relay-delegation marker falls through to the plain allowlist and is refused.
- **Evidence:** gateway log at the failure moment — `15:36:24 [Relay] Sending response (427 chars)`,
  then `15:36:27 ERROR gateway.platforms.base: [Relay] Error handling message: permission_denied`, then
  `15:36:50 inbound message: platform=telegram user=h:3dcd2e55ee`. Admission refuses at
  `gateway/session_envelope.py: _refuse(event, 'permission_denied', 'user_not_authorized')`, and the chat
  renders `gateway.errors.generic_failed` plus the failure reaction.
- **Negative control:** the runtime's own matcher over the old list returns False for the hashed id; over
  the new list — `relay hashed id allowed: True`, `numeric id allowed: True`, `a stranger allowed: False`.
- **Smallest real increment:** append the relay's hashed principal to `TELEGRAM_ALLOWED_USERS` (2 entries).
  Not `allow_all_users`, which would admit any relay-authenticated sender.
- **Gate:** the three matcher results above; needs a gateway restart to load the environment.
- **Also recorded:** `goals.max_turns` was 20 for gateway goals regardless of `agent.max_turns`; now 666.
- **STATUS: CLOSED (pending restart to take effect)**

### Step 0017 — every gate that can refuse /goal or /loop, written down
- **Claim:** the refusals seen on this surface came from eight distinct layers, not one bug.
- **Evidence:** `docs/CLOUD_SURFACE.md` — relay identity hashing, the cron approval gate, the separate
  `goals.max_turns` budget, judge 429 auto-pause, mid-run rejection by design, admin-only gates, silent
  manager-unavailable, and the relay command manifest omitting goal/loop.
- **Negative control:** each entry names the log line or code path that produces it, so a reader can check
  the claim rather than trust it.
- **Smallest real increment:** one page, re-checkable after any restart.
- **Gate:** the checklist command at the bottom of the document.
- **STATUS: CLOSED**

### Step 0018 — expression and mood, the two things a blocky character needs
- **Claim:** the engine could draw a body but not a face, could not caption a frame, and had no way to
  change a scene's mood without relighting it.
- **Evidence:** `node_face()` paints three unlit cards on the head — eyes at **2,799 dark px** inside a
  lit sphere, decals follow the head (`eye x 0.43` vs `head x 0.60` after moving it), `draw_caption()`
  paints **1,170 px** of screen-space type, `grade_pass(GRADE_DAY)` is an exact identity (**56 -> 56**)
  and `GRADE_NIGHT` takes r **56 -> 19** with blue/red **0.72 -> 1.30**.
- **Negative control:** the DAY identity check fails if the grade clamps or double-applies; the
  follow-the-head check fails if the decals are parented to the root instead of the head.
- **Smallest real increment:** one `unlit` node flag (decals bypass the G-buffer, drawn after shading
  because `shade_pass` rewrites every covered pixel), a card emitter, a 2D text emitter, one multiply.
- **Gate:** the six assertions above; suite 66/66.
- **Fixed on the way:** the grade ran after the world sign, turning cream vinyl into dark blue and making
  it unreadable — type now draws after the grade.
- **STATUS: CLOSED**

### Step 0019 — the monolith is gone: 18 modules, one header each
- **Claim:** `wu3d.c` (2,774 lines, one translation unit) is now 18 modules under `src/`, each with exactly
  one header, and the engine's behaviour is unchanged.
- **Evidence:** the split is mechanical — `tools/split_monolith.py` slices the old file by line range, so no
  line was retyped. Gates:
  - **same assertions** — 77 PASS lines from the split build vs the monolith, `sort | comm` shows zero
    only-in-mono and zero only-in-split;
  - **same pixels** — `./wu3d --no-test` PPM compared byte-for-byte with the monolith's: identical,
    **1,555,215 bytes**;
  - **same text** — `--check` reports 2,745 of 2,774 lines claimed by exactly one module; the 29 unclaimed
    are the old file's header comment.
- **Negative control:** a split that dropped a function would fail to link (undefined reference); one that
  copied a function into two modules fails to link (multiple definition); one that changed a constant shows
  up in the PPM byte comparison. All three were exercised — 14 TUs failed to compile on the first pass and
  the count of passes moved from 0 to 77 only when the test counters stopped being duplicated per TU.
- **Numbers (single core):** full build **1.74 s** monolith → **2.24 s** split; rebuild after touching one
  module **1.74 s → 0.10 s (17×)**; link 0.04 s. A clean build is slower split on one core — the win is the
  unit of recompilation, not the first build.
- **Two bugs the split exposed, both from my own earlier work:** a `static` counter in a header made every
  TU own its own `g_pass` (suite printed `0 passed` while 77 checks ran), and `draw_mesh_deferred` carried
  an `unlit` parameter the deferred path never used — removed, so the build is `-Wall -Wextra` clean.
- **Also fixed:** `wuapi.c` and the three probes included `wu3d.c` directly; they include the module headers
  now, so the monolith could be deleted instead of kept as a second copy of the engine.
- **STATUS: CLOSED**

### Step 0020 — shallow focus, the shot both reference films are built on
- **Claim:** neither Stellan's crayon film nor justblox's scream short cuts between shots — the camera
  pushes in and the background slides out of focus. The engine had no circle of confusion at all, so it
  could not make that shot.
- **Evidence:** `src/wu_dof.c` — three fixed-radius separable box blurs (radius 1 / 3 / 8) composited by
  |z - focus| / band, with the depth buffer choosing the level per pixel. Gates in the suite:
  - **focal plane untouched** — 33,275 of 33,275 edge energy at the focal stripe, byte-exact;
  - **near card collapses** — 1,606 of 57,024 (**97%** loss) at 4 units in front of focus;
  - **CoC model** — 0.00 at the focal plane, 1.00 up close.
- **Negative control:** total variation is conserved by a box blur, so the first metric reported a
  "1% collapse" on an image that had plainly blurred (3,034 of 3,075). Switching to squared gradient
  exposed the real bug below.
- **Bug the metric found:** a CoC of 0.01 blended 1.6% of the radius-3 buffer and moved edge pixels by
  **19 levels** — a shimmer on a surface that is supposed to be in focus. Fixed with a sub-pixel rule:
  a blur narrower than 0.75 px is not a blur. Focal energy went 16,283 -> 33,275 of 33,275.
- **Also:** outlined captions (`draw_caption_o`, 8 offset glyph passes) — 495 fill px unchanged, 771 dark
  px of ring, which is what keeps white type legible over a blown-out classroom.
- **STATUS: CLOSED**

### Step 0021 — minimal includes proven by rebuild, and Frame stops carrying a pass
- **Claim:** the "minimal includes" rule was aspirational; nothing enforced it. `tools/prune_includes.py`
  now removes one include at a time and recompiles the unit, keeping only what the compiler demands.
- **Evidence:** 13 includes removed across 13 modules (`stdio.h` from camera/cartoon/dof/grade/ink/layout/
  logic/raster/shade/shadow, `string.h` from mesh, `time.h` from render, `wu_dof.h` from main). Strict
  rebuild after pruning: **0 warnings, 0 errors** at `-Wall -Wextra`; suite **83/83**.
- **Claim:** `Frame` was the god struct — it carried `smap/ssize/smat/stan/sbias/pcf/pcf_texels`, the
  shadow pass's private state, so every module that merely wanted pixels could see a light matrix.
- **Evidence:** those seven fields are now one `ShadowMap` in `src/wu_shadow_map.h` (~36 references moved
  in `wu_shadow.c`, 18 in `wu_shade.c`, 3 in `wu_frame.c`, 2 in the suite). `Frame` is colour, depth, size,
  band, lights, G-buffer and counters — the pixel contract, nothing else.
- **Negative control:** the rename touched two unrelated legacy files (`visbuf.c`, `probe_states.c`) that
  happen to have their own `smap`; both were reverted, which is why the substitution was scripted with a
  reviewable diff rather than trusted blind. The suite's pixel-level assertions (ink counts, DoF energy,
  card cull) are the behavioural gate after the move.
- **STATUS: CLOSED**

### Step 0022 — 33 files retired: src/ is the engine, legacy/ is a library of ideas
- **Claim:** `src/` had become a dumping ground — the engine's modules next to three generations of
  renderers, a rigging pipeline, an EXR writer, an OIT implementation and a cloth solver, none of it built,
  all of it shipped. That is how `box_blur` ends up existing twice (fx.c and wu_dof.c) and how a fix lands
  in the copy nobody runs.
- **Evidence:** 33 files totalling **7,647 lines** moved to `legacy/`; top level now holds only `wuapi.c`
  (the host ABI); `src/` is 19 module files plus that. Build after the move: 0 warnings, **83/83**.
- **Negative control:** the move is not a deletion — every file is still in the tree, so a port can be
  written from it, and `git log` still reaches every earlier revision. What changed is that nothing there
  is compiled, so the suite can no longer pass while pointing at code nobody ships.
- **Disposition:** `docs/LEGACY.md` classifies all 33 — **covered** (wuburaster, shade.c, model3, shadow.c,
  the three probes), **port queue** (rig, skinning, fx stack, EXR, OIT, occlusion, particles, scatter,
  procedural, cloth, navmesh, LUT, mesh/obj/zbuf/ik tools), **retired** (wubu3d_tmp.c).
- **Rule written down:** a file leaves `legacy/` only by being rewritten into a module and deleted there.
  Porting is a rewrite against a module header, never a file copy — a port that keeps its own `box_blur`
  has not been ported.
- **STATUS: CLOSED**

### Step 0023 — lut.c ported into the module tree, and the file deleted
- **Claim:** `wu_grade` had four hand-written presets; the reference films are graded with a lattice. The
  rule written down in Step 0022 says a legacy file leaves `legacy/` only by being rewritten into a module
  and deleted there — so this is the procedure's first run.
- **Evidence:** `src/wu_lut.c` — one trilinear sampler, two entry points (`lut_apply` on float RGB,
  `lut_apply_frame` on the 8-bit `Frame`, converting at the edge), plus `lut_from_curve` and `.cube`
  read/write. Seven new assertions, suite **90/90**:
  - identity is a no-op — (0.3100 0.6200 0.8700) unchanged;
  - **axis order** — a lattice that swaps red and blue turns (0.8,0.5,0.2) into (0.200,0.500,0.800);
  - strength 0.5 lands halfway (r 0.500);
  - a curve LUT is exact at its own lattice point (0.5414 vs 0.5414, input 0.500);
  - `.cube` round trip preserves the swap (0.500 0.250 0.750);
  - frame path swaps in 8-bit: (204,51,128) → (128,51,204).
- **Negative control:** the axis-order test is the one that matters. With `idx = (r*size+g)*size+b` the
  swap would come back unchanged and the LUT would ship looking like a channel mix-up — the failure mode
  the original file's own header warned about.
- **Tooling hazard met twice:** `patch`'s fuzzy matching replaced `#include "wu_main.h"` when asked for
  `#include "wu_dof.h"` after the include pruner had removed the latter. The build caught it (unknown type
  `Scene`); the fix is to anchor include edits on the surrounding lines, never on a lone include.
- **STATUS: CLOSED** — `legacy/lut.c` deleted.

### Step 0024 — the post stack, and the blur stops existing twice
- **Claim:** the engine had no glare, no vignette and no grain — the three things a comp adds in its last
  ten minutes — and the legacy `fx.c` had them alongside a *second* copy of `box_blur`, next to the one
  `wu_dof` had just grown.
- **Evidence:** `src/wu_blur.c` writes the separable box blur once as a macro template and instantiates it
  for `uint8_t` and `float`; `wu_dof` now calls it, and the demo frame is **byte-identical** across that
  refactor (1,555,215-byte PPM compared before and after). `src/wu_post.c` adds tonemap (ACES fit), bloom
  (threshold → two shared-blur passes → additive), vignette, chromatic aberration and seeded grain.
  Seven assertions, suite **97/97**:
  - mid grey 0.18 → **0.267**, a 4.0 highlight → **0.973** (compressed, not clipped), monotonic
    (0.616 < 0.804 < 0.915);
  - bloom spills: 6 px outside the highlight the halo goes 0.000 → **0.053** while the highlight itself
    rises to 1.363;
  - **negative control:** a frame whose maximum sits under the threshold comes back byte-for-byte
    unchanged — bloom cannot invent light;
  - vignette keeps the centre (0.800) and takes the corner to 0.320;
  - grain is seeded: same seed byte-identical, a new seed differs.
- **Order fixed in code, not in a comment:** linearise → exposure → tonemap → bloom → lens. Blooming after
  the tonemap keeps the threshold in display units, so a threshold does not move when exposure does.
- **Metric lesson:** the first bloom assertion sampled 14 px out and read exactly 0.000 — two 6-px box
  passes reach 12. The test was wrong, not the bloom; sampling just outside the blur radius is measuring
  the absence of the algorithm.
- **STATUS: PARTLY CLOSED** — `fx.c` keeps `rays` and `mblur_acc`; the file is not deleted until they are
  ported.

### Step 0025 — god rays and subframe accumulation, so fx.c can be deleted
- **Claim:** two capabilities were still stranded in `legacy/fx.c`, which is why the previous step had to
  mark the port "partly" done rather than claim it.
- **Evidence:** `post_rays` and `post_accum` are in `src/wu_post.c`, three new assertions, suite **100/100**:
  - rays carry light away from the source (0.077 at 8 px from the blob, 0.000 before the fix);
  - **negative control** — a frame entirely under the threshold comes back untouched;
  - four subframes of 1..4 accumulate to the mean **2.5**, from a buffer pre-filled with 99 (index 0 resets,
    so a reused accumulator cannot leak the previous shot).
- **Two bugs fixed in the port, both of the "looks like it works, produces nothing" kind:**
  1. the march step divided by the frame *size*, so 24 samples travelled under 2 px and every shaft was
     invisible — the divisor is the sample count, which spans the distance to the light;
  2. the source image was sampled on the red channel alone, so a warm light tinted every shaft red. It is
     sampled on luminance now.
  Both were found by asserting the effect exists (0.077 > 0.01), not by reading the code.
- **STATUS: CLOSED** — `legacy/fx.c` deleted.

### Step 0026 — skinning, and the test that separates the two blends
- **Claim:** the engine could pose a skeleton and had no way to move geometry with it. Every vertex sat
  where the mesh put it; `legacy/wubuskin.c` and `legacy/rig.c` held the bridge and neither was reachable.
- **Evidence:** `src/wu_skin.c` — `skin_bone_matrix` (rest segment mapped onto posed segment),
  `skin_lbs`, `skin_dqs`, `skin_normalize`, `skin_weights_by_distance`. Seven assertions, suite **107/107**:
  - a bone translated +1 moves its vertex +1 (1.0000);
  - a rotation-free pose is a pure translation — (0.5,0.5,0) → (1.5,0.5);
  - 50/50 between two translations lands exactly halfway — (1.0000, 2.0000);
  - **candy-wrapper** — two bones twisting 90 deg opposite ways: LBS collapses the point to **0.000**,
    DQS holds it at **1.000**. This is the test the whole module exists for; a port that shipped LBS alone
    would pass every other assertion and still fall apart on the first twisted joint;
  - one bone, both blends agree — (2.5000,0.5000) vs (2.5000,0.5000), so DQS is not doing something
    exotic to the simple case;
  - distance weights favour the nearest bone (1.000/0.000) and the row normalises;
  - unnormalised weights (3.0, 1.0) are fixed to (0.750, 0.250).
- **Negative control:** the candy-wrapper assertion fails if the quaternion sign correction is dropped —
  blending q and -q without flipping takes the long way round and the point swings instead of holding.
- **Honest scope:** `wubuskin.c` and `rig.c` are NOT deleted — heat-diffusion weights, triangle-adjacency
  skinning, weight smoothing, FABRIK and the auto-rigger are still only in `legacy/`. Marked **partly
  ported** rather than claiming the port is done.
- **STATUS: PARTLY CLOSED**

### Step 0027 — migration plan written, and the first batch ingested
- **Order:** "migrating to not need a legacy folder by ingesting all into new organization."
- **Evidence:** `docs/MIGRATION.md` names a destination module for all 25 remaining files, with the
  functions that actually need moving. Executed in this step:
  - **probes** (`probe_fog`, `probe_cam`, `probe_dof`, `probe_states`) → `tests/probes/` — diagnostics are
    not engine modules;
  - **`model3.c`** → `wu_mesh` gained `mesh_weld` and `mesh_normals` (the engine could build a primitive but
    never repair a mesh that arrived from a file). Gates: a duplicated seam snaps (z 0.00010 → 0.00000, 2
    corners merged), normals are unit and winding-correct — +Z for the XY quad, **−Y** for the XZ quad, which
    is the assertion that catches a flipped cross product;
  - **`wubu3d_tmp.c`** deleted: scratch merge, nothing unique;
  - **`ik2`** moved into `src/wu_ik` (with the new FABRIK), re-exported by `wu_cartoon.h` so callers do not
    churn. `V2f` moved to `wu_math.h`, where it belongs — a vector is not cartoon vocabulary.
  - `legacy/` **31 → 25 files**; suite **109/109**.
- **Negative control:** the normals assertion checks the *sign* on a non-XY plane. A cross product in the
  wrong order still produces a unit vector, so a length-only test would pass a flipped surface.
- **STATUS: IN PROGRESS** — 25 files remain, each with a named destination.

### Step 0028 — three files into one module: wu_vis
- **Claim:** `visbuf.c`, `oit.c` and `occl.c` answer one question — what is in front, what can be skipped,
  how transparency composes — and all three read or write a W*H depth buffer.
- **Evidence:** `src/wu_vis.c` — `vis_raster` (id + depth per pixel), `vis_box_visible`/`vis_cull`, and
  `oit_init/add/resolve`. Ten assertions, suite **119/119**:
  - the nearer triangle owns the id buffer — id **3** at z **2.00**, 1,040 px covered; untouched pixels stay
    id −1;
  - a box behind a full wall is culled, a box in front survives, and an **empty** depth buffer never culls;
  - two half-alpha fragments resolve to a blend — rgb(**121,0,115**) — instead of whichever arrived last;
  - one opaque fragment dominates (rgb(0,242,0)); a pixel with no fragments is untouched.
- **Negative control:** the two occlusion controls point opposite ways on purpose. A culler that returns 0
  for everything passes "box behind wall" and fails "empty buffer never culls"; one that returns 1 for
  everything passes both and destroys the frame. Both are needed for the test to mean anything.
- **legacy/ 25 → 22 files.** `wuburaster.c` stays: its OIT weighting is in `wu_vis` now, but the file is the
  older rasteriser and has not been fully ingested.
- **STATUS: CLOSED for the three files.**

### Step 0029 — the engine can load a mesh: OBJ in, and a round trip that does not double it
- **Claim:** the engine could generate primitives but could not read a file, so every asset had to be
  written in C. `legacy/wubuobj.c` held a parser that nothing could reach.
- **Evidence:** `wu_mesh` gained `mesh_load_obj`, `mesh_save_obj`, `mesh_bounds`, `mesh_transform`.
  Six assertions, suite **125/125**:
  - OBJ round trip keeps the quad count (2 → 2) and the corners (max error **0.00e+00**);
  - a triangle and a 4-gon load as 2 quads, the triangle as a degenerate quad (v3 == v2);
  - bounds span the geometry (z 0.00..1.00, x hi 1.00);
  - a whole-mesh transform moves it (x 5.00..6.00).
- **Bug found by the round trip, not by reading:** the loader fanned every polygon into triangles, so a
  4-gon became two quads and each save/load cycle doubled the mesh (2 → 4 on the first test run). The
  engine has one primitive; a 4-gon must stay one quad. Fixed before the count assertion could go green.
- **STATUS: PARTLY CLOSED** — `wubumesh.c` keeps grid weld, corner normals and QEM simplification.

### Step 0030 — the weight field gets the cleanup pass a real rig needs
- **Claim:** importing `rig.c`'s smoothing and top-k is what turns "weights exist" into "weights are usable":
  a seam where two quads disagree about a bone is the classic hard crease, and a row with eight non-zero
  bones is too expensive to ship.
- **Evidence:** `wu_skin` gained `skin_adjacency_quads` (CSR over quad-corner slots, neighbours by position),
  `skin_smooth` (Laplacian, renormalised each iteration) and `skin_topk` (keep k, renorm). Five assertions,
  suite **130/130**:
  - adjacency links the shared seam — **4 edges** across two quads;
  - smoothing bleeds a lone weight across the seam — bone 1 goes **1.000 → 0.500**;
  - the row stays normalised (1.00000);
  - **negative control** — a uniform field is a fixed point (0.5000 / 0.5000);
  - top-2 of (0.5, 0.3, 0.15, 0.05) → (**0.625, 0.375**, 0, 0).
- **The first version of the smoothing test was wrong, not the code:** it put the lone weight on a *free*
  corner with no neighbours, and smoothing correctly left it at 1.000. A corner only smooths if something
  shares its position — which is the whole point of adjacency, and a good reminder that a failing assertion
  usually describes the author's model, not the program.
- **STATUS: PARTLY CLOSED** — `rig.c` keeps `wubu_skin` (per-triangle distances) and `autorig`.

### Step 0031 — cloth, and a file finished rather than left "partly"
- **Claim:** a character in a cape with no simulation looks like cardboard. `legacy/cloth.c` had verlet with
  distance and bend constraints; nothing in the engine could deform a sheet.
- **Evidence:** `src/wu_cloth.c` — grid state, structural + shear + bend links (58 links on a 4x4), pinning,
  fixed step and a mesh conversion. Six assertions, suite **136/136**:
  - gravity drops the free edge from y **0.000 to −1.137** over 90 steps at 1/60 s;
  - structural links keep their length — worst stretch **0.2%**;
  - pinned corners are exactly where they were (0.00e+00 drift);
  - the render path is one quad per cell (**9** for a 4x4);
  - **negative control** — a fully pinned sheet drifts **0.00e+00**, so the integration cannot be moving
    anything it was not told to move.
- **Order enforced in code:** structural and shear links solve before bend links, because a bend constraint
  that runs first is violated by the stretch solve and shows up as a seam that creases where it should not.
- **legacy/ 21 → 20 files**, and this one is *finished*: no "partly ported" caveat.
- **STATUS: CLOSED**

### Step 0032 — emitters and particles, merged into one module
- **Claim:** `emit.c` and `particles.c` split one idea in two — a pool that moves points, and a ramp that
  makes those points read as fire or smoke. Neither is useful without the other, so they are one module.
- **Evidence:** `src/wu_particles.c` — `ps_init/step/alive/color/splat`, with the ramp sampled by age and a
  depth-tested disc splat. Nine assertions, suite **145/145**:
  - birth is white-hot — rgba(**1.00 1.00 0.80 1.00**), mid-life g **0.60** a **0.80**, death a **0.000**;
  - emission by rate — 200/s for 0.25 s gives **50**, and the pool caps rather than overwriting a life;
  - everything dies after life_max (**0 alive**);
  - the same seed produces the same system;
  - a particle in front of the camera paints **4,096 px** (centre 255);
  - **negative control** — the same particle behind an opaque surface paints **0 px**.
- **Why the depth assertion matters:** without it, particles are drawn over walls and every shot looks
  composited rather than shot. A splat that ignores zb passes every other test in this block.
- **legacy/ 20 → 18 files**, both finished.
- **STATUS: CLOSED**

### Step 0033 — placement and procedural fields
- **Claim:** uniform random placement clumps into heaps and gaps, and a texture that is not tileable shows a
  seam every repeat. Both are one module's worth of maths, and both were stranded in `legacy/`.
- **Evidence:** `src/wu_scatter.c` and `src/wu_proc.c`. Thirteen assertions, suite **158/158**:
  - Poisson fills a 10×10 area at r=0.5 with **185** points and the closest pair is **0.5002** — the radius
    is a guarantee, not a hope;
  - a keep-out circle stays empty (160 points, clearing clean), and the same seed reproduces the field;
  - fbm stays in 0..1, is deterministic, and the lattice **wraps** rather than clamping, which is what makes
    it tileable;
  - voronoi F1 bounded (max 0.93);
  - a flat height map gives a flat normal — **(128,128,255)**;
  - a height step **tilts its neighbours'** normal — (255,128,128).
- **The height-to-normal test was wrong first:** the spike's own normal is flat, because its left and right
  neighbours are both zero. The tilt appears one pixel over. A test that samples the feature instead of what
  the feature *affects* reports the feature does nothing.
- **legacy/ 18 → 16 files**, both finished.
- **STATUS: CLOSED**

### Step 0034 — navigation, and the inflation step that makes a path fit a body
- **Claim:** A* on an open grid will happily route a point through a gap no character fits through.
  Inflation is the difference between a path that exists and a path that can be walked.
- **Evidence:** `src/wu_nav.c` — cost-field A* (8-connected, octile heuristic, heap), `nav_inflate`,
  `nav_smooth` (string pull), `nav_clear_line`. Nine assertions, suite **168/168**:
  - an open route between two cells is **20** cells, diagonally direct rather than a 38-step staircase;
  - a wall with one gap gives a **22**-cell route that never crosses a blocked cell;
  - a closed wall gives **0**;
  - **inflation by 1 closes the 1-cell gap (0 cells)** while a 3-cell gap survives with one cell to spare
    (22 cells);
  - the smoother drops 22 waypoints to **2** and both lines still clear;
  - **negative control** — a line straight through the wall reports not clear.
- **My first assertion was the bug:** I claimed inflation by 1 would still leave a 1-cell gap walkable. It
  closes it, which is exactly what inflation is for. The corrected pair — gap of 1 closes, gap of 3 keeps
  one cell — measures the thing the function promises instead of the thing I assumed.
- **legacy/ 16 → 15 files**, finished.
- **STATUS: CLOSED**

### Step 0035 — EXR with passes, verified by a reader that is not mine
- **Claim:** a renderer that emits only a picture forces a re-render for every grade change. Depth and
  normal passes belong in the file, and the engine wrote PPM and nothing else.
- **Evidence:** `src/wu_exr.c` — uncompressed HALF scanline writer for `B,G,R`, `B,G,R,Z` and
  `B,G,NX,NY,NZ,R,Z`, plus the reader that proves it. Seven assertions, suite **175/175**:
  - magic bytes `76 2f 31 01`;
  - RGB round trip 8×4, worst error **2.36e-04** (HALF precision, not a bug);
  - Z pass round trip worst **0.00e+00**;
  - the full pass file carries NX/NY/NZ (z reads back 1.000);
  - **negative control** — a file that is not an EXR is refused with rc −4 rather than misread.
- **Third-party check:** `ffprobe` reports `8,4,gbrpf16le` for the RGB file and `8,4` for the pass file, so
  an independent reader parses the chlist and dataWindow correctly. A writer tested only against its own
  reader proves the two agree, not that the format is right.
- **Channel order is in a comment and in the code:** alphabetical (`B,G,NX,NY,NZ,R,Z`), because a chlist out
  of order is legal but readers that assume sorted entries mis-parse the sizes.
- **legacy/ 15 → 14 files**, finished.
- **STATUS: CLOSED**

### Step 0036 — the denoiser, and the tuning rule that made it work
- **Claim:** a denoiser whose edge-stop is smaller than the noise treats every noisy pixel as an edge and
  smooths nothing. That is not a bug in the code; it is the parameter being wrong, and it is invisible unless
  the test measures variance rather than "it ran".
- **Evidence:** `src/wu_denoise.c` — à-trous bilateral over YCbCr, edge-stop on luma for every plane. Three
  assertions, suite **178/178**:
  - noise variance **342.2 → 4.4** at sigma 40 (a 98.7% collapse);
  - edge contrast **100%** of 175 levels preserved at the default sigma;
  - **negative control** — a constant frame drifts on **0** pixels.
- **First measurement was the lesson:** at the default sigma 10 against ±32 noise the variance only fell
  **36%** (342 → 219). The stop was rejecting neighbours whose difference was ordinary noise. sigma has to
  exceed the noise amplitude; the test now says so in a comment and in the numbers.
- **Why luma stops chroma:** a colour-only difference at a sharp luminance edge is a real edge. Stopping on
  chroma alone lets noise through wherever the edge is grey.
- **legacy/ 14 → 13 files**, finished.
- **STATUS: CLOSED**

### Step 0037 — the alpha test, so a card with holes is not a sheet of paper
- **Claim:** foliage, hair cards and a chain-link fence are all "a quad with holes". Without a discard every
  one of them renders solid — which is why the engine could draw a cape but not a leaf.
- **Evidence:** `Quad` gained `alpha` (255 opaque, set by every constructor), `Frame` gained `alpha_ref`
  (0 = off), and both raster paths test it: forward in `shade_tri_x`, deferred in `raster_tri`. Three
  assertions, suite **181/181**:
  - alpha 40 against ref 128 draws **0 px**;
  - the same quad at alpha 200 draws **2,116 px**;
  - **negative control** — `alpha_ref` 0 draws the alpha-40 quad too (**2,116 px**), so the test cannot be
    passing because geometry failed to render.
- **Two wrong measurements before the right one:** first the threshold was 20, which the renderer's own
  background (26,30,40) already exceeded, so the "cut" case counted 4,096 px as drawn. Then 100, which the
  *shaded* card (220 red × 0.32 light) did not reach, so nothing counted at all. 45 is above the background
  and below the lit card. A threshold is a claim about the image, and both wrong values were claims about a
  frame that does not exist.
- **STATUS: PARTLY CLOSED** — `shade.c` keeps normal mapping, subsurface, cull and fog.

### Step 0038 — QEM simplification, and the unit that took three tries to name
- **Claim:** a loaded OBJ at 576 triangles cannot be shipped at film quality without decimation; the engine
  had no mesh operation beyond transform and bounds.
- **Evidence:** `wu_mesh::mesh_simplify` — weld, tessellate to triangles, build per-vertex quadrics from the
  plane of every incident triangle, collapse the cheapest edge onto its midpoint until the budget is met,
  emit back as degenerate quads. Five assertions, suite **186/186**:
  - a 288-quad sphere (576 tris) simplifies to **300 faces** within the requested band;
  - the silhouette holds — bounds move **0.000 / 0.034**;
  - every output corner is finite;
  - a cube at 10 of its 12 faces keeps its corners **exactly** (0.000);
  - **negative control** — a budget at or above the face count returns the mesh untouched (**48 → 48**).
- **Three rounds of the same bug: what unit is `target`?** First in quads while the loop counted triangles,
  which made "simplify a cube to 5 of 6 faces" collapse 12 triangles to 5 and move the corners by half the
  box. Then doubled to compensate, which overshot. Finally named: the budget is OUTPUT FACES, documented in
  the header, and the test prints both units ("288 quads (576 tris) to 300 faces") so the next reader cannot
  repeat it. A function whose parameter means something different on each side of its own loop is a bug even
  when every number is plausible.
- **legacy/ 13 → 12 files**, finished.
- **STATUS: CLOSED**

### Step 0039 — three files out: two duplicates and one honest substitution
- **Claim:** `wubuik.c` and `wubuzbuf.c` are duplicates of what `src/` already does, and `wubuskin.c`'s heat
  solve can be answered without a linear solver.
- **Evidence:** `legacy/` **12 → 10** files.
  - `wubuik.c` — `two_bone` is `ik2`, `fabrik` is `ik_fabrik`. Deleted as a duplicate.
  - `wubuzbuf.c` — `wb_clear` is `frame_clear`, `wb_draw_tris` is `shade_tri`. Deleted, with `wb_decal_cyl`
    dropped **because** it needs a texture pipeline the engine does not have: porting it alone would be dead
    code, which is what this migration removes.
  - `wubuskin.c` — the last unique piece was heat-diffusion weights. `skin_weights_diffuse` is explicit
    diffusion with pinned seeds, **named for what it does** rather than claiming to be the sparse solve.
- **A real bug the diffusion test exposed:** `skin_adjacency_quads` linked only *coincident* corners, which
  welds seams but leaves every quad an island — a weight field could never cross a face. It now links
  same-quad corners as well. Launch test went from **0 blended slots to 12**.
- **Suite 190/190.** The new assertion that matters: pinned seeds stay exact (1.000, 0.000) while the field
  spreads (12 blended slots) and every row still sums to 1.
- **STATUS: CLOSED for these three.**

### Step 0040 — the clean clone caught a stale build the local tree hid
- **Claim:** a local `make` that passes is not evidence the tree builds. The Makefile had no generated
  header dependencies, so changing `wu_raster.h` (a new `alpha` parameter) rebuilt nothing: every object
  kept the old prototype and the link stayed green while `src/wu_text.c` still called the old signature.
- **Evidence:** `git clone` of the published repo then `make` failed with
  `src/wu_text.c:122: too few arguments to function 'shade_tri_x'`. Fixed the two call sites (text draws are
  opaque, alpha 255) and taught the Makefile to generate dependencies:
  `-MMD -MP` per object plus `-include $(OBJS:.o=.d)`.
- **Gate:** `make clean && make` now builds **0 warnings** and the suite is **190/190**; the clone is
  re-verified after publishing, not assumed.
- **Why this matters for the migration:** every module this work has added widens the shared header surface,
  and a build system that ignores headers turns each signature change into a time bomb that only fires for
  the next person to clone.
- **STATUS: CLOSED**

### Step 0041 — the twist fix, which is not a weight problem
- **Claim:** the candy-wrapper is not a painting problem. LBS averages bone MATRICES, and the average of two
  rotations 180 degrees apart collapses toward zero scale. DQS fixes the pixels but does not survive export
  — glTF, Unity and Unreal all skin with LBS — so the fix belongs on the rig: never let one joint twist that
  far, spread it over the chain instead.
- **Evidence:** `wu_skin` gained `skin_swing_twist`, `skin_twist_distribute`, `skin_fkik_blend`. Six
  assertions, suite **196/196**:
  - a pure 90-degree twist about +Z → twist **90.0**, swing **(0.000, 0.000)**;
  - a pure swing → twist **0.0** (the decomposition is not just "call everything twist");
  - 180 degrees over three joints → **60.0 / 60.0 / 60.0**, sum **180.0**;
  - no joint carries the whole turn → max **60.0** of 180, which is the entire point of the fix;
  - weighted mode → **90.0 vs 30.0**, sum still **180.0**;
  - FK/IK blend hits both endpoints and stays a unit quaternion (|q| **1.0000**).
- **Why both directions are asserted:** a decomposition that returns everything as twist would pass the
  first test alone. The swing case is the negative control.
- **legacy/ 9 → 8 files.**
- **STATUS: CLOSED**

### Step 0042 — planar shadows, and three wrong samples before a right one
- **Claim:** the engine had a shadow map but no cheap contact shadow, and the blocky look needs both: a real
  map is soft and expensive, a projected silhouette is hard-edged and nearly free.
- **Evidence:** `wu_shadow::shadow_planar` projects every vertex along the light onto `y = plane_y`, lifts
  the result a hair toward the light, and draws it unlit and two-sided. Suite **199/199**:
  - the floor under the silhouette goes **66 → 10**;
  - a pixel away from it is unchanged (**10 → 10**);
  - **negative control** — an empty mesh draws **0** quads.
- **Three bad samples, each a wrong assumption about someone else's API:**
  1. `cam_project` was handed a WORLD point; it takes VIEW space, so the sample landed outside the frame
     and read as "the shadow went nowhere" (−1). Fixed with `cam_view` first.
  2. "A pixel away is untouched" was compared against the background colour, but the floor fills the frame —
     there is no background to compare against. Now the pixel is compared with itself before and after.
  3. `shadow_planar` returned −1 for an empty mesh, which failed the negative control for the right reason:
     nothing to project is not an error. It returns 0, and −1 is reserved for a null argument.
- **A light parallel to the plane casts nothing on it** — guarded at |light.y| < 1e-4 rather than dividing by
  a number that is about to be zero.
- **legacy/ 8 → 7 files.**
- **STATUS: CLOSED**

### Step 0043 — grab: one transform and two queries, and the matrix layout nobody documents
- **Claim:** "hold this in the hand" is `grip = inverse(hand) * want`, and every grip-editor plugin is a UI
  over those two lines. Placement is a support query; the reach is a target, not a pose.
- **Evidence:** new module `src/wu_grab.c` (5 functions, no renderer, no scene graph — testable without a
  single pixel). Suite **204/204**:
  - `hand * grip` reproduces the authored pose to **1.19e-07**;
  - a zero-scaled hand is **refused**, not inverted;
  - placement rests the lowest point exactly on the surface (**0.2500**);
  - grid snap rounds 1.27 → 1.50 and leaves an already-snapped point alone (**negative control**);
  - the reach target sits exactly `standoff` (0.6000) from the object.
- **The bug: `M4` is row-major here.** I wrote the inverse against the column-major convention (translation
  in `m[12..14]`) that most libraries use. This engine puts it in `m[3]`, `m[7]`, `m[11]`. The round trip
  missed by **1.40 units** — large enough to be obvious, which is the only reason it was cheap: a subtly wrong
  inverse would have produced a grip that looked right in one pose and drifted in another.
- **Why the round trip is the assertion:** a grip that reproduces `want` from `hand` is correct by
  definition; checking that the matrix "looks like an inverse" would only test my own convention twice.
- **legacy/ 7 → 6 files.**
- **STATUS: CLOSED**

### Step 0044 — OIT: the repo already had it, with the wrong curve
- **What I nearly did:** wrote `post_oit_weight` in `wu_post` as if the engine had no order-independent
  transparency. The migration table said otherwise — `wu_vis::oit_add` already existed.
- **What was actually wrong:** `oit_add` used a LINEAR falloff, `alpha * clamp(1 - z*scale, 0, 1)`. It hits
  zero at a fixed depth, so every layer beyond that depth is invisible rather than merely faint — a hard
  cut where the whole point of weighted-blended OIT is a soft one.
- **The fix, in one place:** `oit_weight(alpha, z, scale)` in `wu_vis` implements McGuire's
  `10 / (1e-5 + d^2 + d^6)` with clamps `[0.01a, 3000a]`, and `oit_add` calls it. The duplicate I had just
  written into `wu_post` was deleted. **One weight, one caller, no second copy** — which is the entire point
  of this migration, and I broke it for about ten minutes.
- **Evidence:** suite **208/208**, including the pre-existing `vis: oit` tests, which still hold: nearer
  layers still win. New assertions: near **62.5** vs far **0.2**; alpha scales linearly (1.250 vs 2.500);
  clamps hold at **0.0100** and **3000.0**; **negative control** — alpha 0 contributes nothing at 1 or 1e5.
- **legacy/ 6 → 5 files.**
- **STATUS: CLOSED**

### Step 0045 — auto-rig, and the dead band that put both hips on the spine
- **Claim:** an R15 rig can be derived from a mesh's own silhouette — 15 joints at fixed fractions of height,
  spine on the medial axis, limbs out at their side cluster.
- **Evidence:** `wu_skin::skin_autorig`. Six assertions, suite **214/214**: 15 joints; head **0.786** > torso
  **0.456** > foot **0.046**; hands split to **−0.160 / +0.160**; hips inboard of arm width; the parent chain
  intact; **negative control** — a flat mesh is refused (rc −1).
- **The bug the numbers caught:** both hips sat at **x = 0.000** — on the spine. The side-split dead band was
  5% of height, and a narrow leg's only in-band corners were *inside* that band, so the left cluster stayed
  empty and the joint fell back to the mean. Two fixes: the dead band is now 1% (it exists to beat float
  noise, not to classify anatomy), and a side with no vertices mirrors the other side's mean instead of
  collapsing to the spine. Hips moved to **−0.020 / +0.020** — still narrow, because the input is five boxes
  with eight corners each, and that is a property of the mesh, not of the rig.
- **And a bad assertion:** the flat-mesh control asserted rc == −2 (the height guard), but a single quad trips
  the "too few faces" guard first and returns −1. Asserting a specific error code asserts my reading of the
  guard order, not the behaviour. It now asserts "refused".
- **legacy/ 5 → 4 files.**
- **STATUS: CLOSED**

### Step 0046 — motion, and why semi-implicit is not a detail
- **Claim:** a simulation step needs four primitives and nothing else: integration, plane contact, a spring,
  and flocking. The other fifteen functions in `legacy/sim3.c` are interchange and baking, which want an
  importer before they want an engine core.
- **Evidence:** new module `src/wu_sim.c`, pure functions with no globals and no frame. Suite **222/222**:
  - one step of gravity → **v −4.900**, **y 7.550** — the position used the NEW velocity, not the old one;
  - drag decays **10.000 → 8.333** and can never flip a sign;
  - contact reflects the normal component only: vy **−3 → +1.5** at restitution 0.5, while vx stays 1.0;
  - **negative control** — a body above the plane is untouched (hit 0);
  - a spring at rest length produces **0.00e+00** energy and no acceleration;
  - a stretched spring's energy quadruples when the extension doubles (**2.500 → 10.000**), so it is k·x²/2
    and not k·x;
  - a lagging boid steers toward its flock (**+2.000**); **negative control** — an empty flock steers nowhere.
- **Why semi-implicit:** explicit Euler adds energy to an orbit instead of removing it, and the error stays
  invisible until the orbit spirals out. The assertion checks the position against `v_new·dt` specifically,
  because that is the whole difference and it is one line.
- **legacy/ stays at 4** — `sim3.c` remains, marked partly ported, with its fifteen unported functions named
  in the table rather than forgotten.
- **STATUS: PARTLY CLOSED.**

### Step 0047 — material terms, out of the globals they were bound in
- **Claim:** the legacy bound `g_sss`, `g_nmap` and `g_fogd` as globals because its rasteriser had no
  parameter path. Per-material state in globals is exactly what a second module re-reads wrongly, so each
  term is a pure function of its inputs here.
- **Evidence:** `wu_shade` gained `shade_wrap`, `shade_sss_tint`, `shade_fog_amount`. Suite **232/232**:
  - wrap 0 is **exactly** plain lambert (0.5000, and −0.2 → 0.0), so no material silently gains light;
  - a fully lit surface keeps its peak at **1.0000** however much wrap is applied — the wrap must not
    brighten the whole body;
  - at ndl −0.3 the wrap carries **0.1333** where plain lambert gives 0 (the control for the same angle);
  - back-light tint is **0.000** in front and **0.533** behind, and never exceeds the tint itself;
  - fog: **0** at depth 0, **1.0000** far away, **0.632 at 10** vs **0.950 at 30**, density 0 is the identity;
  - height falloff thins it with altitude: **0.950** at y=0 against **0.053** at y=20.
- **One assertion was written badly and fixed before shipping:** `back.x < 1e-5f + 1.0f` is an upper bound
  that bounds nothing. It now asserts the tint can only be attenuated, never exceeded — the claim I actually
  meant to make.
- **`wubu_nmap` is dropped, not ported:** it binds a normal map through a global and the engine has no
  texture pipeline to sample. Porting it alone would be dead code; recorded in the table and recoverable
  from git history, the same disposition as `wb_decal_cyl`.
- **legacy/ 4 → 3 files.**
- **STATUS: CLOSED**

### Step 0048 — adaptive exposure, and the identity that proves a filter is off
- **Claim:** a fixed exposure is correct for exactly one shot. The engine now scales the frame so average
  luminance lands on key, with clamps that make a black frame finite and a blown frame non-zero.
- **Evidence:** `wu_post` gained `post_auto_exposure` and `post_sharpen_px`. Suite **238/238**:
  - a frame already at key → **1.0000** (identity);
  - half the luminance → **2.0000** (exactly double);
  - a black frame → **8.0**, a blown frame → **0.18**, both the clamped ends rather than infinity and zero;
  - sharpen amount 0 → the pixel is returned **unchanged** (the negative control);
  - a soft edge 0.30→0.42 sharpens to **0.5400** — the gap widens, which is what an unsharp mask is for;
  - pushed to amount 5 the result stays inside **[0,1]**, so no white halo around every edge.
- **What is still in `render3.c`:** nineteen functions, all listed by name in the migration table —
  antialiasing, lens flare, POM, clearcoat, caustics. They are a feature menu, not a module, and each one
  wants its own assertion before it earns a home.
- **legacy/ stays at 3.**
- **STATUS: PARTLY CLOSED.**

### Step 0049 — the BRDF five, and an assertion that asked for an impossible case
- **Claim:** refraction, absorption, Fresnel, coat and sheen are one subject — what a surface does to light
  where it is hit — and belong in one module with no Frame, no allocation and no globals.
- **Evidence:** new module `src/wu_brdf.c`, suite **246/246**:
  - refraction returns a **unit** direction pointing forward (|d| **1.0000**);
  - total internal reflection returns **−1** with a zeroed direction rather than a NaN;
  - Beer-Lambert: zero thickness → **1.0000**, and doubling thickness **squares** transmission
    (0.6065 → 0.3679, and 0.6065² = 0.3679 exactly);
  - a channel with less sigma survives more (**0.819** vs **0.301**), which is why glass tints;
  - F0(glass 1.5) = **0.0400**, F0(1.0) = **0.0000** — the textbook values, which is the only reason to
    trust the function;
  - clearcoat peaks head-on (**14.148** vs **0.0002** at grazing) and is exactly **0** at coat 0;
  - sheen rises toward grazing (**0.454** vs **0.000** face-on) and rough cloth has the broader rim
    (**0.125** vs **0.000**).
- **The bad assertion:** I asked for total internal reflection with `ior = 2.42`, i.e. light *entering*
  diamond. TIR needs eta = 1/ior > 1, so it can only happen leaving a dense medium; the case was impossible
  and the function was right to return 0. Fixed by inverting the geometry (glass → air, ior 0.66). An
  assertion can encode a misunderstanding just as easily as code can.
- **Note on the clearcoat magnitude:** 14.1 is a GGX *distribution* term at normal incidence, not a final
  radiance. It is large by construction and is meant to be multiplied by NdotL and the Fresnel-weighted base.
- **legacy/ stays at 3** — `render3.c` keeps fifteen functions, all named in the table.
- **STATUS: PARTLY CLOSED.**

### Step 0050 — FXAA was blending along the edge instead of across it
- **Claim:** antialiasing has three distinct tools — analytic coverage (you know where the edge is), FXAA
  (you only know pixels), TAA (you know the last frame) — and they fail in different ways.
- **Evidence:** new module `src/wu_aa.c`. Suite **252/252**:
  - coverage through the pixel centre is **0.500** at both 4 and 8 samples, and monotonic in between
    (0.25 at −0.2, 0.75 at +0.2);
  - FXAA turns a hard 0|255 seam into **0 → 63 → 191 → 255**;
  - **negative control** — a flat image is returned **byte-identical** (memcmp over the whole frame);
  - TAA on a static frame reproduces it (**100**);
  - a 190-level change against a 25-level clamp takes the **current** value (**200**), not a smear of history.
- **The bug the seam test found:** the legacy chose its blend axis with
  `horizontal = |ln−ls| < |lw−le|` and then blended *vertically* when that was true. For a vertical edge the
  vertical difference is the SMALL one, so it averaged every pixel with two pixel-identical neighbours —
  the seam came out **0 | 255 | 255**, unchanged, and it would have shipped as "FXAA enabled, no visible
  effect". The small difference identifies the edge's own direction; you blend **across** it. One rename
  (`edge_is_vertical`) and two swapped operands.
- **Why the control is a memcmp and not a threshold:** a filter that "roughly preserves" a flat image blurs
  the style away at 1% of the frame per pass. Byte-identical or it is not off.
- **legacy/ stays at 3** — `render3.c` keeps twelve functions, all named in the table.
- **STATUS: PARTLY CLOSED.**

### Step 0051 — outline, soft particles, contact shadow: three receivers, two wrong samples
- **Claim:** contour lines, sprite fade and contact darkening all read the G-buffer the deferred pass already
  writes, and none of them is geometry.
- **Evidence:** `wu_post` gained `post_outline`, `post_soft_particle`, `post_contact_shadow`. Suite **259/259**:
  - the outline traces a r=10 disc in **116 px** — a ring, not a blob — and the interior stays **120**;
  - **negative control** — a flat depth field inks **0** pixels;
  - contact shadow: **0.443** on the floor beside the occluder, **1.000** on open floor, **1.000** inside the
    occluder itself;
  - soft particle: **0.500** at half a fade, **0.0** touching the surface, **1.0** beyond the fade.
- **Two wrong samples, both mine:**
  1. Contact shadow was sampled at the *disc's own centre* — z=3 surrounded by z=3, no difference, a
     perfectly lit **1.000**. The receiver is the far surface and the occluder the near one, so the shadow
     lands on the floor *beside* the disc. The test now asserts all three positions, including the occluder
     itself being lit.
  2. "A sprite touching the surface" was tested at `d == fade`, where coverage is by definition **1.0**.
     Touching is `d == 0`. The assertion was checking the far end of the ramp and calling it the near end.
- **Floor of 0.35 is deliberate:** a contact shadow that reaches black reads as a hole in the floor rather
  than as shading, so the function cannot return less than 0.35 no matter how close the occluder is.
- **legacy/ stays at 3** — `render3.c` keeps nine functions: lens flare, reversed-Z, depth resolution, cube
  UV, planar reflect, unlit, POM, displace, caustic.
- **STATUS: PARTLY CLOSED.**

### Step 0052 — `render3.c` closes: 22 of 22 accounted for
- **Claim:** the whole file was a feature menu, and every item was either a pure function with a physical
  property to assert, or a duplicate of something the engine already has.
- **Final disposition:**
  - `wu_depth` — reversed-Z, depth resolution, cube UV, planar reflection, POM, displacement;
  - `wu_post` — lens flare, caustic (on top of the earlier exposure/sharpen/outline/soft-particle/contact);
  - `wu_brdf`, `wu_aa` — as before;
  - `unlit` — an identity function; the engine has the flag, so it is a duplicate, not a port.
- **Evidence for this batch, suite **274/274**:
  - resolution degrades with z SQUARED — **0.00298** at 100, **0.01192** at 200 (exactly 4×);
  - a 24-bit buffer steps **0.2980** units at 1000 with n=0.1, and 16 bits is ~256× coarser;
  - +X and −X land on cube faces **0 / 1**; a zero direction still picks a face rather than dividing by zero;
  - planar reflection fixes the plane (**2.00**) and mirrors height (**−1.00**);
  - POM: a flat field is hit on layer **1** at the original uv; full depth is reached on the **last** layer
    with the sample displaced (u 0.4825); an unreachable height is a clean miss returning the ORIGINAL uv;
  - displacement moves **only** along the normal (y 2.00 → 4.00, x unchanged);
  - lens flare: no highlight → **0** ghosts and a byte-identical frame; one spot → **1** source and the
    opposite ghost brightens **30 → 75**;
  - the caustic is deterministic (**0.5789** twice) and varies across the surface.
- **A wrong expectation caught:** I predicted that a height of 1.0 would be a miss. It is the *deepest
  reachable* value and the march hits it on the final layer — the function was right and my reading of
  "impossibly deep" was wrong. A height of 2.0 is the actual miss, and that case now exists separately.
- **legacy/ 3 → 2 files.** Remaining: `render2.c` and `sim3.c`'s unported baking/interchange half.
- **STATUS: CLOSED**

### Step 0053 — sRGB, and the gamma curve that was already there
- **Claim:** the engine needed the exact sRGB transfer, not a 2.2 power, and it needed frustum culling.
- **What I nearly did (third time this habit has bitten):** added `post_srgb_encode/decode` as brand-new
  functions beside `post_linearise`/`post_encode`, which already did a `powf(v, 2.2)` / `powf(v, 1/2.2)` pair.
  Two transfer curves in one engine is worse than an approximate one. The pair was folded in, so there is now
  **one** implementation and `post_frame` uses it end to end.
- **Evidence:** suite **280/280**:
  - 0.5 linear encodes to **0.7354** (the value every colour picker shows);
  - encode∘decode is the identity across all **21** sampled points in [0,1];
  - the toe is linear: 0.002 → **0.025840** = 12.92 × 0.002;
  - the difference that justified the change — linear 0.01 is **0.0999** under sRGB and **0.1233** under 2.2,
    a ~19% lift of every shadow;
  - frustum: six planes each of **unit** length; a box inside is kept, outside dropped, **straddling kept**,
    just-outside dropped (**1/0/1/0**).
- **A number I asserted before measuring:** I wrote "the two disagree by 60% in the toe" and the test measured
  0.0999 vs 0.1233. The 60% came from the DECODE direction at a different input — a real difference, in a
  different place. The comment and the assertion now both say 19%, which is what this operation does.
- **Why the frustum test uses an identity matrix:** identity yields exactly the cube [−1,1]³, so every plane
  is checkable by hand instead of inheriting whatever convention the projection happens to use.
- **`legacy/` stays at 2** — `render2.c` keeps twenty functions, most of them duplicates that will be deleted
  rather than ported.
- **STATUS: PARTLY CLOSED.**

### Step 0054 — Anton baked into C, and the caption rule measured off three films
- **Source:** three Stellan shorts downloaded to `refs/` (145.6 s, 156.8 s, 124.4 s, all 1080x1920 60fps).
  Analysis in `docs/STYLE_STELLAN.md`, every number reproducible.
- **Typography:** the caption face is one condensed heavy grotesque; Anton is indistinguishable at these
  weights. `tools/bake_font.py` bakes it to `src/wu_font_anton.h` — 95 glyphs, 512x392 atlas, **55,917 bytes**
  of RLE coverage, expanded once at first draw. No font parser, no runtime file, no stb_truetype.
- **The measured rule:** cap height is **3.3%–8.2%** of frame height, and it SHRINKS as the line gets longer
  (one word 8.1/8.2%, two words 4.5/3.5%). That is fit-to-width, not a fixed size, so `text_face_fit` picks
  `px = min(max_cap, max_width / width_at_max_cap)`. Anchor measured at **35–78% down, median 65%**.
- **Evidence:** suite **294/294**:
  - width scales linearly (**218** at 40px, **442** at 80px, within per-glyph rounding);
  - a caption lays **4,983 px** of ink, of which **1,812 white** inside **1,074 black** outline;
  - whitespace and the empty string lay **0**;
  - the outline is additive (**1,443 → 3,369** touched pixels at the same size — measured before the fix that
    made the return value include the outline passes);
  - a long line shrinks to the budget: **14.4px → 7.7px**, **66px** wide against a 64px budget.
- **Two bugs found by the tests, both mine:**
  1. The RLE encoder emitted a stray value byte after every literal-run count, so the decoder ate it as the
     first literal and **every byte after the first literal run was garbage**. Atlas decoded to zero ink.
  2. I used the glyph's ATLAS ROW as its pen bearing, which drew every glyph **256 px below the frame**.
     Atlas position and bearing are different numbers and now live in different arrays (`x/y` vs `bx/by`).
- **Visual check, not just a count:** `tools/font_sheet.c` renders a five-line specimen to a PPM and the face
  reads correctly — condensed, heavy, even outline, correct tracking, descenders intact. A pixel count can be
  satisfied by the wrong glyphs; looking at it cannot.
- **STATUS: CLOSED** (typography). The style bible's open item is the film itself: shot list, cut assembly and
  audio, which is deliberately not a `legacy/` port.

### Step 0055 — `wu_cut`: the engine can now hold a shot list
- **Gap:** every module answered "what does this frame look like". None answered "which frame is this", which is
  the first question a film asks. The three reference shorts are 124-157 s of 3-5 second shots and the engine
  could not assemble two of them.
- **What it does:** `cut_new/add/free` owns a timeline of `{duration, hold}`; `cut_index_at` is a binary search
  over half-open `[start, start+dur)`; `cut_frame` quantises time to a hold (on ones/twos/threes);
  `cut_changed` is the renderer's skip test. `cut_set_duration` re-lays the timeline forward from the edit.
- **Evidence:** suite **301/301**:
  - three 1 s shots total **3.000**; a cut belongs to the shot that STARTS on it (**0/0/1/2/-1** at
    0.0/0.999/1.0/2.5/3.0);
  - on twos, 0.00 and 0.02 share frame **0** and 0.09 is frame **2**;
  - a 24 fps second on twos costs **12** renders, not 24 — two thirds saved on threes;
  - ten half-second shots total exactly **5.0000** with no drift; out-of-range is **-1**, not shot 0;
  - shortening shot 0 to 0.25 pulls the next local time to **0.05** and the total to **4.750**.
- **Two bugs, both in my own arithmetic:**
  1. `if (f == 0) return 1` counted "first frame of the shot" as an update on EVERY tick while the quantiser sat
     on frame 0 — on twos that reported **17** renders where 12 were correct.
  2. `(int)(local * fps)` at an exact frame boundary computes `0.0833333 * 24 = 1.9999999` and truncates to 1,
     so the frame index wobbled between neighbours and fired spurious updates. Fixed with a **1e-4 frame**
     epsilon in the quantiser — small enough to never move a real sample, large enough to beat float error.
- **Why a test caught what reading could not:** the first version *looked* right and passed every boundary case;
  only counting renders over a real second exposed it.
- **STATUS: CLOSED** for the timeline. Still absent for an actual film: shot content binding, audio, and encode.

### Step 0056 — 100 researched gaps, and the gate that checks them
- **Deliverable:** `docs/RESEARCH_100.md` — 100 numbered gaps across ten domains (skinning maths, IK, retargeting and
  locomotion, rig structure and faces, secondary motion, physics characters, stylized rendering, material models,
  cinematic post, anime/2D craft). Each entry: what the technique is with its maths, why *this* engine lacks it named
  down to the module, a concrete C11 approach, sources, and a day estimate. Plus a ranked first twelve by
  visible-difference-per-day.
- **Evidence:** **181 unique citations, 181 live, 0 dead** (`tools/verify_sources.py`, exits non-zero on any dead
  link). Entries are numbered 1–100 with none missing, checked programmatically rather than by eye.
- **The claims about our own code were checked too.** Ten spot-checks against source, all confirmed: `PostParams` is
  one struct applied uniformly (`wu_post.h:36`); `wu_sim` has no quaternion/orientation/inertia state; `hold_time()`
  exists at `wu_cartoon.c:49` and only tests call it; `wu_cloth.c:89` multiplies by `l->stiff` inside the loop;
  `Clip` channels are `"y"/"rot_y"/"x"/"scale"` with `MAX_KEYS 16`; `squash_stretch()` has no caller; `exr_write_passes`
  emits `B,G,NX,NY,NZ,R,Z` and no id/motion; `ik2` is `V2f`-only with an integer bend flag; `brdf_sheen` is a scalar
  function of `N·V`; the Python finish path really does hard-disable cinema bars on tall frames
  (`wubu3d.py:1922`).
- **Two bugs in my own gate, found by running it:** the URL pattern excluded `)`, so `Letterboxing_(filming)` and the
  Penner deck were truncated mid-path and reported as 404s — the doc was right, the checker was wrong; and 406
  (host refusing curl's content negotiation) was counted as dead, which is how a gate starts crying wolf and gets
  ignored. Both fixed; the gate now reports refusals separately from deaths.
- **Deliberately not in the list:** audio, authoring tools, LOD/streaming, networking, tooling — out of scope by
  instruction, and named as such at the end of the doc so the count is not mistaken for completeness.
- **STATUS: CLOSED.**

### Step 0057 — `wu_ramp`: bands that are a colour decision, and an edge that is not a stair
- **New module:** `src/wu_ramp.{c,h}` — `ToneRamp` (8 bands, per-band RGB tint, softness), `ramp_wrap` (half-lambert,
  `k=0` keeps the terminator at N·L=0, `k=1` at 180°), `ramp_band_at` (half-open `[at, next)`, the same rule as
  `wu_cut`), `ramp_edge` (analytic coverage from the tone's screen-space derivative) and `ramp_shade`.
- **Why a new module and not `wu_particles`' ramp:** same shape, different question. `FxStop` is indexed by age and
  returns premultiplied RGBA; this is indexed by a light term and returns a multiplier on albedo plus the edge rule.
  Sharing the sampler would put band-edge logic in particles or a particle header in shading.
- **Gates (7 new, suite 301 → 308, 0 warnings):**
  - identity ramp returns the albedo **bit for bit** at 21 tones — the pass-through control;
  - with banding on, the shadow tone comes back `0.440/0.312/0.312` and its g/b ratio moves **1.300 → 1.000**, i.e.
    the band shifts *hue*, which a scalar multiply cannot do;
  - boundaries `0.30/0.42/0.74/1.0/−3.0` → bands `0/1/2/2/0`, half-open and clamped;
  - the AA gate that fails without the fix: one tone `t = at + 0.01` yields coverage **1.00** at `dw = 0` and
    **0.70** at `dw = 0.05`, and exactly **0.50** at the threshold;
  - `ramp_wrap` −1/0/+1 → 0.000/0.500/1.000, and k=2 gives 0.333, monotone over 11 samples;
  - 8 bands fit; a 9th and a backward start are refused rather than silently reordered.
- **Visual evidence:** `tools/ramp_sheet.c` renders the boundary twice — hard vs derivative-widened — at **1 sample
  per pixel**. Mixed-tone pixels: **hard 0, softened 358**. At a shallow angle the hard edge steps in ~8 px runs and
  the widened edge is a clean line (vision-checked at 4×).
- **The instrument was wrong first, twice.** The initial probe supersampled the *tone* 4×4, which anti-aliases by
  averaging before quantising — precisely the treatment the module exists to compensate for — so both panels looked
  identical; and the first angle was 45°, where the stair step is one pixel and reads as a clean line anyway. Fixed
  both: 1 spp, and the angle chosen from where aliasing actually lives (~7°), not from what looked tidy.
- **Self-containment proved, not asserted:** the probe links `tools/ramp_sheet.c + src/wu_ramp.c` and nothing else —
  no `Frame`, no camera, no renderer — and builds with `-Wall -Wextra` clean.
- **STATUS: CLOSED.**

### Step 0058 — strand specular and Charlie sheen: two lobes `wu_brdf` could not make
- **Added to `src/wu_brdf.{c,h}`:** `brdf_strand_spec` (Kajiya–Kay 1989), `brdf_hair_lobe` (tangent displaced in the
  normal plane), `brdf_sheen_charlie` (Estevez & Kulla 2017, `D·Vis`). `brdf_sheen` is kept and now documented as
  what it is: a function of the view angle alone, blind to the light, "kept for compatibility".
- **The gates name the property, not the screenshot (suite 308 → 312, 0 warnings):**
  - strand spec is **1.000** with light and eye both perpendicular to the strand, **0.000** looking straight down it,
    and **0.000** at 45°/45° — the dark gap either side of the band, which is why real hair reads as banded;
  - at a light in the surface plane the Lambert term is **0.00** while the strand term is **1.00** — the whole reason
    the cylinder model exists;
  - two lobes on ±0.35 tangents peak on **both** sides (**1.00 at −0.68 rad, 0.60 at +0.68 rad, 78° apart**) while a
    single lobe is measurably **one-sided (0.000** on the far side). This is the gate that proves the tangent
    displacement is doing the work, and it replaced a local-maxima counter that lied;
  - Charlie sheen gives **0.1479 vs 0.0671** for two lights on the same surface (**55% apart**) and is reciprocal
    (`L↔V` identical to 1e-6), where the old sheen returns the same **0.0750** for both.
- **The instrument lied twice before the numbers were trustworthy.** (1) Local-maxima counting over 181 samples
  reported **47** peaks on a smooth lobe, then **3** and **6** with a ±3 window: a sharp `d^40` lobe has a plateau of
  bit-identical samples at its top, so every neighbour test either splits the plateau or merges it. The test now
  states the claim that cannot depend on float ripple: one lobe one-sided, two lobes maxima on both sides. (2) The
  first Charlie geometry put `H = N` exactly, where the model is legitimately ~0 — the test now uses geometry chosen
  by evaluating the model first (0.148 / 0.067), and asserts those values to 5e-4 rather than just "different".
- **STATUS: CLOSED.**

### Step 0059 — inverted hull, and the box normal bug it uncovered
- **`wu_ink` gained `ink_hull(Frame*, Cam*, const Mesh*, float width_px, V3 colour)`** — the other half of the
  outline. `ink_pass` detects edges in depth and normal; a detection pass cannot find an object's edge against a
  background of the same value, so the hull *draws* it: back faces only, every vertex pushed along its normal by
  `width_px * z / f` world units (the world size of one device pixel at that depth), depth-tested against the object
  so only the fringe survives.
- **Gates (suite 312 → 315):** zero width paints **exactly 0** px; the same 3 px width gives a **3 px** ring at
  z = 6 **and** at z = 12 with the interior untouched; the ring's area falls **614 → 94 px** as distance doubles
  (perimeter shrinks, width does not).
- **The test found a real bug in `mk_box`.** The first run reported a **27 px** ring where 3 was asked for. Cause:
  `mk_box`'s normal array was ordered `{(0,-1,0),(0,1,0),(0,0,-1),(0,0,1),…}` while its face array is
  `{z-, z+, y-, y+, x-, x+}` — **four of six quads carried a normal belonging to another plane.** Culling by
  `dot(n, eye−c)` and shading by `dot(n, l)` have both been wrong on those four faces for every box in every render;
  nothing failed loudly because a box's wrong faces are usually the ones turned away. `tools/probe_box.c` proves it
  without a renderer: dot of each normal with its own centroid direction, `2 of 6` before, **`6 of 6`** after.
- **Why this counts as more than a bug fix:** it is the first defect found by *building the thing the measurement
  said was missing* rather than by looking at an image. The hull pass is sensitive to exactly the quantity a
  renderer takes for granted (an outward normal), which is why the 27 px number was worth chasing instead of
  loosening the tolerance to ±25.
- **STATUS: CLOSED.**

### Step 0060 — two more reference films, measured; one is a different format
- **`I Lost So Much Aura It Overflowed` (@Stellan628605, 361 likes).** First film of the four that is not 9:16:
  **1080×1440**, full-bleed (**0** dark rows and **0** dark columns across nine full-res frames), 104.0 s, 60 fps.
  Pacing goes the *other* way: **15 cuts → 16 shots, mean 6.50 s, median 4.20 s, max 28.88 s** against 2.17 s and
  3.03 s means on the 9:16 films. Captions turn **yellow** (`#f2f651`/`#eff44a`), cap **5.9%** and **6.5%** of 1440,
  anchored at **74%** and **75%**. Palette warms up (mean frame brightness **126–180** of 255 where the older films
  put 8.6–13.7% of pixels in near-black), with the accent carried by a **diegetic emissive LED board** —
  `#be4727` field at **3.7% of every frame**, digits bloomed to `#fc8782`, board spanning **77% of frame width** in
  the upper third. `wu_shade` has **no emissive term at all** (`albedo * light`, and `Quad` has no emissive channel),
  so the fourth film's signature prop is the clearest capability gap measured so far.
- **`Worst grade = more money` (@justblox12, 1,677 likes).** A different class: **576×1024, 30 fps, 480 s,
  683 kbps**, **265 shots, mean 1.81 s, median 1.77 s, 62% under 2 s, none over 4.97 s**. Captions at a fixed
  **73%** anchor in all three sampled frames, cap **2.6–3.4%** of 1024, fill `#ecfa59`/`#e9f84e`/`#ecff4d` — within
  5% of the same yellow as the other account, which makes the caption grammar a **genre convention rather than an
  individual style**. Its story is carried by in-world type (a `GRADE PAYOUTS` pay table, a `GRADE PAY` phone screen,
  a `MAPLE MIDDLE` sign), which the engine cannot do: `wu_text` draws into the finished frame, never onto a surface.
- **Docs:** `docs/STYLE_STELLAN.md` (fourth film section, edit table, capability rows) and new
  `docs/STYLE_JUSTBLOX.md` with the two-account comparison table.
- **STATUS: CLOSED.**

### Step 0061 — text on a surface: one blitter, two targets
- **The problem the films name.** Both new references deliver plot on surfaces — a `GRADE PAYOUTS` pay table, a
  `MAPLE MIDDLE` sign, a `GRADE PAY` phone screen. `wu_text` could draw a caption onto a finished frame and nowhere
  else, so no sign could exist.
- **The change, and the reuse argument.** `anton_ink` only ever touched `rgb`, `w` and `h`, so the fix is a target
  descriptor, not a second blitter: `typedef struct { uint8_t *px; int w, h; } TextTarget`, with `text_face_blit`
  taking it, `text_face_draw` building one from the `Frame`, and `text_face_to_buffer` building one from a caller's
  tile. **There is now exactly one glyph blitter in the engine.** Duplicating it would have been the easier patch and
  the one that guarantees the frame caption and the in-world sign drift apart the first time either is touched.
- **The gate that proves it, and it is the point of the step:** the same string drawn into a `Frame` and into a plain
  RGB buffer must be **byte-identical** — `memcmp` over 160×96×3, **38,577 ink px both ways, identical**. A second
  gate checks a tile is a *sign*: ink balanced about the centre (14 px left, 14 px right), and a third checks clipping
  is at the tile's own edge (32,112 of 38,577 px kept when part of the line is off the top) rather than writing past
  the buffer.
- **Visual evidence:** `tools/sign_sheet.c` writes a 480×200 board — near-black field, 1 px grey frame, `GRADE
  PAYOUTS` at cap 52, `F $1,000` and `A+ $0` beneath, `#ecfa59` fill (the yellow measured off @justblox12's captions)
  with a 2–3 px black outline. It reads as a sign with no clipping and no missing glyphs.
- **Suite 315 → 318, 0 warnings.**
- **Not done, and named:** mapping that tile onto a quad needs **texture sampling in `wu_shade`**, which is flat
  colour per quad today. Same body of work as research item #97. A sign can now be built but not yet hung on a wall.
- **STATUS: CLOSED** (tile half).

### Step 0062 — `wu_tex`: a tile on a surface, perspective-correct
- **New module `src/wu_tex.{c,h}`** (~150 lines, no allocation, includes only `wu_math`/`wu_frame`/`wu_camera`):
  `tex_sample` (bilinear, clamped, v = 0 at the top like a PPM and like a text tile), `tex_sample8`, and
  `tex_quad` (world-space quad in image-corner order, writes albedo + normal + world position + depth so the existing
  shade pass lights it). This is the half the last step left open: step 0061 could build a sign, and nothing could
  hang it.
- **Gates (suite 318 → 322):**
  - **bilinear exactness** — a texel centre returns that texel exactly (`0.784` = 200/255), the seam between two
    texels is their mean (`0.392`), and both edges clamp (`0.784` / `0.000` rather than wrapping or going black);
  - **orientation** — `v = 0` is the top row (`0.000` then `0.784` in blue on a 1×2 tile);
  - **the perspective gate, which is the reason this module exists** — on a quad receding to the right, the boundary
    between the two texture halves lands at **59 px**, where the projected 3D midpoint of `u = 0.5` is **58.6 px** and
    screen-space (affine) interpolation would put it at **80.0 px**. The gate asserts within 2 px of the first and
    more than 12 px away from the second, so it cannot pass with the cheap wrong answer;
  - **tint is a multiply** — `0.5` on a `200` texel gives `100`, not a shifted `140`.
- **Three wrong versions before the gate was trustworthy**, all recorded in the test source because all three looked
  correct while being wrong: (1) far corners at world z = 10 with the eye at z = 8 — behind the camera, so the
  near-clip guard rejected the triangles and the card drew nothing; (2) expectations computed from **world** z when
  the projection divides by **view** z, which is what made a correct 92.9 px seam look like a 7 px bug; (3) a probe
  that reported a stale `40` because `frame_clear` resets `rgb` but **not** `alb` — the G-buffer needed its own clear.
- **Visual evidence:** `tools/card_sheet.c` maps the `GRADE PAYOUTS` tile from step 0061 onto a tilted sign quad in
  front of a receding wall, with the floor and wall on their own 1×1 tiles. The headline is legible and correctly
  foreshortened, near end taller than far end, no tearing and no upside-down text.
- **Known open cost, stated not hidden:** no mip chain, so a tile minified far from the camera will alias. An offline
  renderer can over-sample its way out of most of it; it is a real limitation, not a rounding error.
- **STATUS: CLOSED.**

### Step 0063 — `wu_glow`: surfaces that light themselves
- **`Frame` gained `emis`** (3 floats per pixel, allocated with the deferred G-buffer, `calloc` so "nothing glows" is
  the default). **New module `src/wu_glow.{c,h}`**: `glow_clear`, `glow_quad` (uniform emitter, depth-tested, no
  depth write) and `glow_add` (adds the buffer into a linear RGB buffer). `post_frame` now calls `glow_add` **after
  linearise and before exposure/tonemap**, because emission added later is clipped to white before the shoulder can
  roll it off and the bloom threshold never sees it.
- **`wu_tex` gained `tex_quad_emit`**: the same interpolator, a second destination. Emission is per **texel**, so a
  sign's digits glow and the field between them does not. `tex_quad` and `tex_quad_emit` share one
  `tex_quad_mode()`; there is no second rasteriser.
- **Gates (suite 322 → 327):**
  - with nothing emitting, the composite touches **0** floats and the linear buffer is **byte-identical** — the
    no-emission path is the pre-emissive renderer, not merely a similar one;
  - a board emits **4.0 linear**, lands on 0.2 ambient as **4.2**, unclipped — the value a tonemap shoulder needs;
  - **uniformity, min 4.000 / max 4.000**: no pixel emits twice, so no brighter seam across the board;
  - **exactly one triangle per pixel**: 0 doubled, **680 written / 680 composited**;
  - occlusion: a board behind a wall emits **0** px, in front of it **5948**;
  - **texel-wise**: a half-bright tile gives **2.00** on its bright texels and **0.00** on its dark ones, with **no
    depth and no albedo** written.
- **A real bug the gates found: double coverage on the shared diagonal.** Both triangles of a quad claimed pixels
  lying exactly on their common edge, so the emission there was added twice — a brighter diagonal seam, and more
  pixels written than exist. Fixed by letting the second triangle yield that edge. The first version of the fix used
  `<= 0.0f` and still doubled **2** pixels: the two halves compute the shared edge in opposite vertex order and
  disagree by an ULP, so the rule needs an epsilon (**1e-6** of a triangle, far below a pixel).
- **A failure the numbers could not see, and the picture could.** With `glow_quad` the whole panel emitted one
  value and the render was a **white slab with a halo**, while every assertion passed — a uniform board *is*
  uniform. That is why `tex_quad_emit` exists and why the texel-wise gate above was added. `tools/glow_sheet.c`
  now renders the fourth film's `-10,000 / AURA` board through the real chain (text tile → texture → emission →
  ACES → bloom) and the digits read hot with the field dark; the halo lands on the wall behind.
- **STATUS: CLOSED.**

### Step 0064 — `wu_sheet`: the exposure sheet, per layer
- **New module `src/wu_sheet.{c,h}`** (opaque struct, `calloc` once, no includes beyond `stdint`): `sheet_new/set/hold`,
  `sheet_cell`, `sheet_dirty`, `sheet_drawings`, `sheet_drawings_all`. `wu_cut` owns one hold for the whole film;
  this owns a hold *per layer*, which is what limited animation actually is — a body on threes with hair and effects
  on ones, and the contrast between them is what reads as hand-made.
- **Gates (suite 327 → 333):**
  - one 24 fps second of ones+twos+threes costs **24 / 12 / 8 = 44 drawings, not 72** — the number the module exists
    for;
  - three seconds on threes is **24 drawings** and the shot totals **132** (72 + 36 + 24), so the saving scales;
  - `sheet_dirty` as a bitmask over the first five frames: **111 / 001 / 011 / 101 / 011** — frame 1 only the
    body moves, frame 2 body and hair, frame 3 body and effects. This is the per-layer skip test a renderer needs;
  - an offset delays a layer (drawing 0 held until its start frame, then advancing on its own hold);
  - **the drawing count is counted, not divided.** A layer offset by 5 on twos shows **10** drawings in a second, not
    12: the first drawing is short because it starts mid-hold, and `frames/hold` would be quietly wrong by one.
  - refusals: an out-of-range layer, a zero hold and an empty sheet are refused where they are written.
- **Relation to `wu_cut`, stated rather than assumed:** the quantisation rule is the same one (floor by hold, same
  half-open convention) applied to an integer frame instead of a float time, and the same `1e-4f` epsilon converts
  seconds to frames. Adjacent modules by design; both tested at their boundary.
- **STATUS: CLOSED.**

### Step 0065 — `wu_y4m`: the engine writes a film a muxer will take
- **New module `src/wu_y4m.{c,h}`**: `y4m_open/frame_rgb/frame/close` writing **YUV4MPEG2** — one text header, then
  6 bytes of marker and w·h·3 planar bytes per frame, BT.601 **limited range, 4:4:4**. H.264 stays somebody else's
  job: a bit-exact encoder is a year of work and what the engine actually lacked was a frame pipe.
- **Why limited range, stated in the header:** every player expects Y in 16..235; handing full-range data to a
  limited-range decoder is how clips arrive with crushed blacks. Measured: **black → 16, white → 235, mid-grey → 126.**
- **The colour matrices are in the module and tested round-trip**, because a silent shift here would touch every
  frame of every film and no viewer would file it as a bug. Seven colours (primaries, white, black, and two mixed)
  come back within **1 level**.
- **Container gate, verified by parsing the file back:** header matches `YUV4MPEG2 W4 H3 F24:1 Ip A1:1 C444`, two
  frames land as exactly **84 payload bytes** (2 × (6 marker + 36 planes)).
- **External verification, which is the part I cannot fake:** `tools/film_sheet.c` renders **48 frames** (a glowing
  counter ticking, camera orbiting) and writes them through `wu_y4m`; **ffmpeg accepts the stream** and transcodes to
  H.264 — `48 frames, 24/1, duration 2.000000, 320x240 yuv420p, 364 KB`. A frame decoded back out of that mp4 is
  intact: no colour shift, no tint, board legible. Artifact committed at `renders/film_board.mp4`.
- **Two bugs in my own test instrument, both found by running it:** the marker scan looked for an `F` after a newline,
  which only the *first* frame satisfies — after that the marker follows binary plane data, so a valid stream read as
  **0 markers**; and the header length excluded its own newline, so 84 payload bytes read as **85**.
- **STATUS: CLOSED.**

### Step 0066 — `wu_audio`: the engine has sound
- **New module `src/wu_audio.{c,h}`**: `wav_load` / `wav_save` (16-bit PCM, 1–2 channels) and a timeline mixer —
  `mix_new/add/tracks/samples/render/encode_i16`. No decoder, no dependency, and clips are referenced not copied.
- **Three decisions, documented in the header:**
  - **mix in float, clamp once at the write.** Two loud clips overlapping is normal; summing in int16 *wraps*, so
    0.9 + 0.9 becomes a large negative sample — a full-scale click mid-mix and the commonest bug in hand-rolled
    audio. The worst case here is a squared-off peak, not a discontinuity.
  - **sample-exact placement**, one conversion per clip, no resampling: a clip at 0.5 s at 48 kHz starts on sample
    24000 and everything before it is *exactly* zero.
  - **chunk-walking WAV reader.** Assuming a 44-byte header breaks on any file carrying a `LIST/INFO` block before
    `data` — which is most DAW output — and the reader would then decode metadata as audio.
- **Gates (suite 335 → 341):**
  - a 48 kHz sine round-trips through the file **sample-exact, max diff 0** (48000 frames, 1 ch, 48000 Hz);
  - the header declares **96000 data bytes and RIFF 96036**, with `RIFF/WAVE/fmt /data` all present;
  - placement: a 0.05 s clip at 0.5 s lands **exactly on sample 24000** at **0.5000** amplitude, with exact silence
    on both sides;
  - **the film tie**: 48 frames at 24 fps is **exactly 96000 samples** at 48 kHz;
  - **the wrap trap**: 0.9 + 0.9 clamps to float **1.000** and int16 **32767**, not a negative spike;
  - refusals: a non-WAV file, a negative start time and a zero rate are all refused.
- **End to end, verified by ffmpeg rather than by me:** `tools/film_sheet.c` now writes both `film.y4m` (48 frames)
  and `film.wav` (2.000 s stereo hum + a tick every quarter second), and
  `ffmpeg -i film.y4m -i film.wav -c:v libx264 -c:a aac -shortest` produces a real film:
  **h264 320x240 24/1 + aac 48 kHz stereo, duration 2.000000**. `volumedetect` on the result: mean **−22.0 dB**,
  peak **−7.1 dB** — real sound, no clipping. Artifact: `renders/film_board_av.mp4`.
- **STATUS: CLOSED. The film-assembly chain is complete**: timeline (`wu_cut`), exposure sheet (`wu_sheet`),
  picture (`wu_render` → `wu_tex` → `wu_glow` → `wu_post`), sound (`wu_audio`), container (`wu_y4m`).

### Step 0067 — the test monolith split (3,402 lines → 9 files)
- **`src/wu_tests.c` was the largest file in the repo** — 3,402 lines, one function, 65 top-level blocks inside it —
  and the one file every future change has to load. Now: a harness (`wu_tests.c`, ~120 lines) plus
  `src/wu_tests_<domain>_<n>.c` ×8 (147–455 lines each), each calling its blocks from one `wu_test_*()` function, and
  `src/wu_tests.h` holding the shared includes, counters and helper prototypes.
- **Generator:** `tools/split_tests.py` — brace matching that respects strings, chars and comments (a naive count
  breaks on the first printf with a quote), cutting **only at top-level block boundaries**, and splitting into
  **contiguous runs, never by topic**, so call order — and therefore the printed output — is unchanged.
- **The gate: identical stdout.** `diff` of the PASS/FAIL stream before and after: **341 passes, same order, no
  differences.** That is the only proof a structural change changed nothing.
- **Two things the split surfaced, both worth recording:**
  1. `src/wu_tests.h` **already existed** and my generator overwrote it from the .c file's include block, which had
     grown by appending modules ad hoc inside the test body. That lost `wu_check.h` (the `CHECK` macro) and
     `wu_text.h` — two build errors that only appeared in the extracted units. The header now lists the original's
     21 modules plus the 24 added since, in one place.
  2. **One test was silently dropped**: `fog: exp table initialises on first use` was a bare `CHECK` at the top of
     `test_all`, not inside a block, so the block-splitting pass skipped it and the suite went **341 → 340**. Caught
     by diffing output rather than by trusting the "builds clean" signal, and restored as the first statement.
- **Compile-time effect:** editing a test now rebuilds one ~400-line unit instead of a 3,400-line one, and reading a
  test domain no longer means loading the whole suite.
- **STATUS: CLOSED.**

### Step 0068 — `wu_dsp`: SLERMed from big-mac, so the engine can make its own sound
- **Source:** `waefrebeorn/big-mac` — the Big Mac DAW, a sample-accurate C11 audio engine (its `wb_osc`, `wb_env`,
  `wb_biquad` units and `docs/`). Read the design, reimplemented here in this engine's shape: value structs, no SSE
  intrinsics, no plugin ABI, no engine-owned state.
- **New module `src/wu_dsp.{c,h}`:** `Osc` (sine/saw/square/tri/white noise from a seeded xorshift so a re-render is
  identical), `Adsr` (stage machine, one-pole attack/decay/release), `Biquad` (RBJ LP/HP/BP/notch plus a magnitude
  response computed *from the coefficients*), `Limiter` (instant attack, smooth release, no lookahead).
- **Gates (suite 341 → 348):** a 440 Hz sine crosses zero **440** times a second; seeded noise repeats bit-for-bit and
  measures **0.5777** RMS (uniform is 1/√3 = 0.5774); a 10 ms attack is **0.993** up at 480 samples then sustains at
  **0.700**; a 50 ms release is −40 dB by 50 ms and frees the voice by 120 ms; LP passes DC **1.000** and stops
  20 kHz at **0.000** with HP the reverse; a Q=8 bandpass on white noise stays bounded (peak **0.28**) over a second;
  a 2.0 sine is held at **0.900** with gain **0.46**.
- **Two failures the gates caught, both real:**
  1. **The limiter did not limit.** With a 0.5 ms attack coefficient the follower lagged the waveform and the first
     peak went through untouched: a 2.0 sine came out at **1.112** against a 0.90 threshold. Without lookahead the only
     exact answer is an instant attack with a smoothed release — now the output is **0.900** on every sample, and the
     header says plainly that the knee is hard because this is a peak limiter, not a lookahead bus limiter.
  2. **The release test asserted something an exponential release cannot do.** I asserted the voice is freed *at* the
     stated release time; a −5 pole is 99% down at t = r and needs `ln(level/1e-4)/5 × r ≈ 1.77r` to reach silence
     (4249 samples for a stated 50 ms). The claim was wrong, not the code — now −40 dB by r, freed by 2r.
- **Deliberately not taken from big-mac, with the reason:** transport/sequencer, session save/load, the lock-free SPSC
  command queue, the plugin ABI, CoreAudio/Pulse backends, MIDI. Those are a DAW's concerns; this engine needs a
  soundtrack, not a sequencer. Still untaken and plausibly useful later: the FDN reverb, delay/echo, compressor, the
  sampler, and 32-bit-float WAV/AIFF.
- **STATUS: CLOSED.**

### Step 0069 — `wu_space` + `tools/sfx_sheet.c`: the engine designs and places its own sound
- **New module `src/wu_space.{c,h}`** — the two buffered units, kept apart from `wu_dsp` because they own memory
  proportional to their delay time while everything in `wu_dsp` is an allocation-free value:
  - `WuDelay` — stereo-capable circular delay, integer-sample time, feedback with an optional lowpass **in the feedback
    path only**, so the first echo is the input unchanged and later ones darken.
  - `WuVerb` — a **4- or 8-line FDN**: four to eight mutually-prime delay lines fed back through a Householder matrix
    (`y[i] = x[i] - (2/n)·Σx`), per-line damping, two allpass diffusers at the input, stereo output from alternating
    lines. big-mac's `wb_reverb.c` is four independent combs into two allpasses; this is what "feedback delay network"
    actually means, and the difference is audible as density rather than four pitches ringing.
- **Gates (348 → 352):** a 100 ms delay at feedback 0.5 with damping off echoes **1.000 / 0.500 / 0.250** at
  4800/9600/14400 samples, exactly; a fully dry delay returns the input **bit for bit**; the reverb **reports an RT60
  of 1.50 s and measures 1.35 s** from its own impulse response and is silent by 3 s; and it is **stereo, not a mono
  tail copied to both channels** (L−R energy 59.6).
- **The demo, `tools/sfx_sheet.c`:** a thud (a 90→50 Hz sine that drops in pitch as it decays), a whoosh (noise through
  a bandpass swept 300→4000 Hz with an ADSR), a tick (square through a highpass, 6 ms) and a second falling whoosh,
  then a 105 ms slap at 30% and an 8-line 1.1 s hall at 22%, then the limiter. **`renders/sfx_whoosh.wav`**,
  48 kHz mono, 2.500000 s, mean **−22.6 dB**, peak **−1.3 dB**.
- **Checked by measuring the file, not by ear:** 50 ms RMS windows put the thud at **0.25 s** (rms 0.409, the loudest
  event), the whoosh across **0.50–1.60 s**, the tick at **1.70 s** and the second whoosh **1.80–2.20 s**, with the
  level **0.0000** before 0.20 s and after 2.40 s — the events land where the code puts them, which is the part a
  listening test cannot tell you and an assertion can.
- **STATUS: CLOSED.**

### Step 0070 — `wu_film` + `tools/film_cut.c`: a film assembled from its record
- **New module `src/wu_film.{c,h}`** — the half the engine was missing. `wu_cut` owned *when*; nothing owned *what*.
  A `FilmShot` names a set, a camera and a sound cue; `WuFilm` holds the ordered list over its own `WuCut`;
  `film_at(t)` returns `(shot, frame, changed, local)`. It **calls into `wu_cut` for the schedule** rather than
  reimplementing the half-open interval, because two modules that both classify a cut at 1.0 s is the double-coding
  this tree keeps trying to prevent. Sound cues are synthesised from the same record by `film_cues_to_wav()`, so
  picture and sound cannot drift when a duration changes — there is one set of durations.
- **Gates (352 → 357):** 1.0/1.0/0.5 s shots schedule to 2.5 s with **t=1.0 belonging to shot 1 frame 0** and
  t=2.5 belonging to nothing; a shot on twos updates **12 of 24** frames with frame numbers stepping by 2; the
  soundtrack is **silent before** a cue's shot (0 loud samples) and **present after it** (2391); two renders of one
  record are **byte-identical**; the record round-trips set/cue/lens.
- **`tools/film_cut.c`** renders three shots from the record: an establishing room, the SIGN set on twos, and the
  props. **`renders/film_cut.mp4`** — h264 384×288 24/1 + aac 48 kHz stereo, **4.000000 s**, and
  `renders/film_cut.wav` alongside it.
- **Four defects found by rendering and looking — none of which any assertion would have caught:**
  1. **No light rig existed.** `shade_pixel` starts at ambient **0.22** and adds `Σ ndl·inten/(1+d²)` over
     `f->lights[]`/`f->lint[]` — and nothing in the tree had ever set those arrays. Every earlier probe either skipped
     shading or fed albedo in as if it were light, so the gap never showed. First lit render: flat and black.
  2. **A quad crossing the eye plane is dropped whole.** The floor was a fixed quad starting at z=5 with a camera at
     z=4.6; `wu_tex` rejects any triangle that crosses the eye plane, so shot 3 lost most of its floor and read as a
     box hanging under a sliver. The floor is now built in front of each shot's camera.
  3. **`m4` is row-major with translation in m[3]/m[7]/m[11].** I wrote m[12..14], which is the bottom row of a
     projective matrix — the boxes floated under the floor.
  4. **`mk_box` appends** to the mesh it is given, so an uninitialised `Mesh` on the stack meant appending to garbage.
     It survived under ASan's stack layout and segfaulted at `-O2`; the crash only appeared in the optimised build.
  5. **Double gamma.** `shade_pass` writes display-referred sRGB; feeding that to `post_process` applied ACES and then
     encoded sRGB again, and a clear colour of 34/255 came out at 89 — a grey wash. The path is now decode → add
     emission in linear → tonemap/bloom → encode once.
- **Known-imperfect, and next:** the two boxes render almost black although their albedo is light, which says
  `draw_mesh` is not filling the deferred G-buffer (`gnrm`/`gwp`) that `shade_pass` reads. The props are in the shot
  and in the right place; they are not lit. That is the next gate: *a lit box must not be black*.
- **STATUS: CLOSED for the record; OPEN on meshes-in-deferred.**

### Step 0071 — a lit box is not black: the forward/deferred trap, closed at the API
- **The defect:** calling `draw_mesh` on a deferred frame shades each triangle straight into `f->rgb`, while
  `shade_pass` later **overwrites every covered pixel from the G-buffer** — which the forward path never wrote. The
  result was a box that rendered black with the light rig correct, the geometry correct, and nothing failing.
- **Fixed at the name, not at the call site.** `draw_mesh` → **`draw_mesh_forward`**, with the pair documented as
  "choosing the wrong one fails silently", and the compiler left to find the call sites (6 of them). A function
  called `draw_mesh` sitting next to `draw_mesh_deferred` reads as "the" mesh drawer; that ambiguity is what cost
  three render iterations.
- **Second bug in the same call:** the last two arguments are `(two_sided, unlit)` and I passed `unlit = 1`, so the
  boxes were never lit even on the forward path. Both are now `draw_mesh_deferred(…, two_sided)`.
- **Gate (357 → 358), two-sided:** on a 64×48 deferred frame holding one lit box, **520 pixels covered, deferred
  mean luminance 178.6 against forward 178.6** — the box is lit, and the two paths agree exactly, which is the claim
  `shade_pixel`'s own comment makes ("keeping it one function is what makes 'deferred equals forward' a checkable
  claim instead of two shaders that drift"). It is checkable now.
- **Look:** a third light — a weak front fill 2.6 m from the eye — was needed because the key sits above and behind,
  so every face pointing at the lens was ambient-only and the props read as silhouettes with lit tops. The room now
  reads: two boxes standing on a visible floor, wall behind them, sign glowing in the middle shot.
- **`renders/film_cut.mp4`** re-rendered: 4.000000 s, h264 + aac, 96 frames, 82 of them new updates (the middle shot
  is on twos).
- **STATUS: CLOSED.**

### Step 0072 — the hold actually skips work, and the saving is the held frames' render cost exactly
- **Before this:** `cut_changed()` was computed every frame, counted, and **ignored** — a shot on twos re-rendered
  every frame and threw away the one thing limited animation exists to save.
- **Now:** a frame that is not a new update, and is in the same shot as the previous frame, is written straight out
  of the frame buffer. The shot check is not paranoia: `cut_changed` is scoped to the live shot, so trusting it alone
  across a boundary would hold the outgoing shot's image through the incoming shot's first frame.
- **Measured, with render and write separated** (they are different costs and conflating them hides the result):
  - hold on: **82 drawn, 14 held**, total **6367 ms** = render **5667** + write 700; **69.11 ms** per drawn frame
  - hold off (`--no-hold`): **96 drawn**, total **6957 ms** = render **6638** + write 319; **69.14 ms** per frame
  - render saving **971 ms** against **14 × 69.4 = 972 ms** — the saving is the held frames' render cost, to within
    rounding, which is what "a held frame costs nothing to render" should mean numerically.
- **The write cost is NOT saved**, and the tool says so: y4m has no opcode for "same as last", so a held frame is
  still a full picture written to the stream. Claiming the whole 14.6% would be arithmetic dressed up as a win; the
  real figure is 971/6957 = **14.0%** of wall time, which happens to be close but for a different reason.
- **Verified in the artefact, not the counter:** with hold, frames 39/40 and 41/42 of the stream are **byte-identical
  images** (same md5); with `--no-hold` the same pairs differ, because the camera drifts and the grain is seeded per
  frame. The hold is therefore visible in the output and changes it deliberately, which is precisely what on-twos
  means.
- **STATUS: CLOSED.**

### Step 0073 — the hold becomes an optimisation, not a semantic change
- **What was wrong with the last step:** the hold produced identical frames only because the second frame was never
  rendered. Motion followed wall-clock local time and the grain seed was the wall frame index, so rendering the same
  held frame twice would have produced two different pictures. The "optimisation" was quietly part of the film's
  definition — the kind of thing that changes the output the day someone removes the skip.
- **Now:** a frame is a pure function of `(shot, frame)`. Camera drift runs on quantised time (`fr.frame / fps`,
  normalised by `film_duration_of()`), and the grain seed is `shot * 1000 + frame`. Nothing in the image depends on
  wall time.
- **The gate that proves it:** render the film with the hold and render it again with `--no-hold`, then `cmp` the two
  streams — **byte-identical**, 96 frames each. Same picture, 14 fewer renders: **8636 ms** (hold) vs **9841 ms** (no
  hold), **98.8 ms** per drawn frame both ways. Skipping work can no longer change what the film is.
- **STATUS: CLOSED.**

### Step 0074 — `docs/DEFECTS.md` and the assembled-frame gate
- **Thirteen defects were found by rendering and looking**, and every one passed the suite at the time. They were not
  typos: each was a **silent fallback** (a plausible-looking default where the real thing was missing — ambient 0.22
  standing in for a light rig, a forward path standing in for a G-buffer write) or an **untested assembly**.
- **`docs/DEFECTS.md`** records all thirteen with symptom / cause / *why the gates missed it* / the gate that now
  catches it. The column that matters is the third one: it is what turns "I found a bug" into "this class of bug can
  no longer be shipped".
- **The systemic fix:** `test_all()` had **359 assertions across 50 modules and had never rendered a complete
  frame** — clear, light, floor, wall, mesh, shade, emit, tonemap, encode — which is the path every film takes and
  the only path with no test. The suite now ends with an **assembled-frame gate**: a 48×36 deferred frame built the
  way a renderer builds one, asserted **lit** (mean luminance in [25, 235]), **covered** (over 55% of pixels) and
  **deterministic** (byte-identical when built twice). Result: **mean 97.4 over 91% of pixels, identical twice.**
  Four of the thirteen fail it — no light rig, forward-on-deferred, a dropped floor, a bad matrix.
- **Suite: 358 → 359.**
- **STATUS: CLOSED.**

### Step 0075 — the silent-fallback class, made countable
- **Split status, since the standing order says "split ALL of the monolithic files":** module code is now all
  ≤ **527 lines** (`src/wu_tests_y4m_7.c`, itself a test unit); the largest file in `src/` is `wu_font_anton.h` at
  2398 lines of generated RLE glyph data, which is data rather than code and is documented as such in the inventory.
  Every hand-written translation unit in the engine is under 530 lines.
- **New in `wu_render`:** `draw_path_warnings()` — `draw_mesh_forward()` on a deferred frame, or `draw_mesh_deferred()`
  on a forward one, increments a counter and reports once on stderr. The call still proceeds (a renderer mid-frame
  must not abort), but a black object with a correct light rig can no longer happen silently.
- **Gate (359 → 360):** two frames, one of each kind, each path used correctly then wrongly — counter moves **0** for
  the correct uses and **2** for the wrong ones.
- **The general rule, now in `docs/DEFECTS.md` entry 14:** *when a function has a precondition, the failure has to be
  observable from outside the function.* A comment in a header is not observable; a return code nobody checks is not
  observable; a counter a test reads is.
- **STATUS: CLOSED.**

### Step 0076 — the sample-rate boundary: a clip that cannot be placed is refused, not played fast
- **The defect (unbitten, found by looking for the class rather than waiting):** `mix_add` places a clip by
  `at_s * m->rate` and then copies its samples **one for one**, so the clip's rate *is* the timeline's. A 44.1 kHz
  clip in a 48 kHz mix would play **8% fast and about 1.5 semitones sharp** — and no listener reports that as a bug,
  they report "the sound is wrong". Nothing anywhere compared the two rates.
- **Now:** `mix_add` refuses a clip whose rate differs from the mix's, increments `mix_rate_mismatches()`, and the
  header says why. Resampling is a separate job and is not silently approximated.
- **Gate (360 → 361):** a 44.1 kHz clip is refused (counter +1) and **a mix holding only it renders silence**
  (loudest 0.000000), while a 48 kHz clip still spans all 4800 samples (0.488). Two-sided: the refusal is proven by
  the absence of sound, not by a return code alone.
- **Two mistakes of my own on the way, both worth the entry:**
  1. I sized the test buffer `n` floats when `mix_render` writes **2n** (interleaved stereo) and smashed the stack.
     The header now states the contract explicitly — the count is frames, the buffer is twice that, and they were only
     a comment apart.
  2. The first version of the assertion measured "the tail" of a mix that also held a full-length clip, which cannot
     distinguish accepted from refused. The fix is the one this project keeps relearning: **make the test isolate the
     thing it claims about.**
- **STATUS: CLOSED.**

### Step 0077 — a cue that outlives its shot is faded and counted, not chopped
- **The defect:** `film_cues_to_wav` sizes its buffer to the film's duration. A cue longer than its shot — a 1.2 s
  whoosh on a 0.4 s final shot — was written until the buffer ran out and then **stopped mid-envelope**. The step from
  whatever the envelope was at to silence is a click: audible instantly, invisible on any meter, and invisible to every
  assertion in the suite.
- **Now:** the last 30 ms before the edge fade on a squared curve (linear still leaves a corner), and every truncation
  increments `film_cue_truncations()`. The truncation is *information*, not just noise: it means the edit gave the cue
  less room than the cue needs, and that is worth knowing.
- **Gate (361 → 362), falsifiable both ways:** a 1.2 s cue on a 0.4 s shot renders 19201 frames, **truncation count
  +1**, **worst adjacent-sample jump 257 against a mid level of 3316** (7.8%), **last sample 617** (19% of mid) and a
  tail mean of 311. Without the fade the last sample sits at roughly half the mid level, so `|last| < mid/2` fails.
- **Three attempts to write this gate, and the first two are the lesson:**
  1. `last < 60` — wrong, because the delay and the hall keep sounding after the dry cue stops; the first version was
     measuring the reverb, not the cue.
  2. "max jump in the last 300 frames" alone — cannot fail, because the chop happens between the end of the file and
     the silence after it, which no in-file measurement can see.
  3. Both bounds plus the level comparison — the version above. **A gate that cannot fail is not a gate**, and I wrote
     two of them before noticing.
- **STATUS: CLOSED.**

### Step 0078 — WUA in the repo: Lua declares the edit, the host renders it
- **The standing order** ("WUA for Lua in repo") was satisfied only as a fetch script and a root-level `wuapi.c`
  that knew about primitives and nothing about the film record. **Wua** (slerm-Lua, the ground-up Lua 5.4) builds here
  and its own LV-script tests pass **14/14**; what was missing was the binding to everything built this week.
- **New Lua surface:** `wu.film_new(fps, cap)`, `wu.film_shot{…}`, `wu.film_info()`, `wu.film_audio(path)`.
  A shot table is **flat** (`cx/cy/cz`, `lx/ly/lz`) on purpose: reading a nested `{x,y,z}` array out of the VM's table
  needs numeric-key handling that fails subtly, and a host API that silently ignores a malformed table is the same
  defect class as entries 7 and 14.
- **`examples/film.lua`** is the edit as a script: three shots, one of them on twos, with cues. Run:
  `./wu3d_host examples/film.lua /tmp/lua.ppm` →
  **`film: 3 shots, 4.000 s, 24 fps`**, **`declared from Lua: 4.0`**, soundtrack written,
  **48 kHz stereo, 4.000021 s** (4.0 s plus the one guard sample), and the PPM renders **83,423 px**.
  The host's own self-tests: **17 passed, 0 failed**.
- **The two warnings that were sitting in the host build** are gone: an unused `L` parameter, and `/*` inside the
  usage comment — caused by the literal `src/*.o` in a block comment, which the preprocessor reads as a nested
  comment opener.
- **Still open, and named:** `wuapi.c` is 462 lines and does four jobs (C ABI, scene bindings, film bindings, the
  host's own tests). It should become `wua/wua_engine.c`, `wua/wua_bind.c`, `wua/wua_film.c` and `wua/wua_tests.c`.
  **`.wet/`** does not exist yet either: WET is the WPF-style applet framework (`WetApp`/`WetWidget`, measure/arrange
  layout, Lua surface) and the binding it wants is an editor applet over this film record.
- **STATUS: CLOSED for the Lua surface; OPEN on the wua/ split and .wet/.**

### Step 0079 — `wuapi.c` split into `wua/`: four units, one concern each
- **Was:** one 532-line file at the repo root doing four jobs — the plain-C engine object, the Lua bindings, the film
  bindings and the host's own tests — in a directory that already held 130 unrelated scratch files.
- **Now:** `wua/` holds four translation units plus one header:
  - `wua_engine.c` (156 lines) — the engine object: scene, light rig, primitives, transforms, one render call. Knows
    nothing about Lua.
  - `wua_bind.c` (274) — the `wu` table, one host function per engine call, and the film record. The only unit that
    includes the VM's header for a reason.
  - `wua_tests.c` (111) and `wua_main.c` (42) — the host's checks and `main`.
  - `wua_engine.h` — the smallest set of declarations that lets those four talk, and **wua's header, not the
    engine's**: no engine module includes it, so the engine's headers stay as narrow as they were. A host header that
    engine code started including would be exactly the god header this tree avoids.
- **Two link errors, both instructive:** `Wu` was defined twice (once in the new header, once in the extracted text),
  and `g_pass`/`g_fail` were *defined* here although the engine's test harness already defines them — the same
  duplicate-definition class the split of `wu_tests.c` hit, so the rule is now written at the site: definitions live
  in the harness, this file only declares them.
- **Verified after the split:** `make host` → **0 warnings, 0 errors**; `./wu3d_host examples/film.lua /tmp/lua.ppm` →
  `declared from Lua: 4.0`, soundtrack written, **83,423 px** rendered, **17 passed, 0 failed**; engine suite
  unchanged at **362/362**.
- **Nothing in `src/` or `wua/` is now over 530 lines**, and `wuapi.c` no longer exists at the repo root.
- **STATUS: CLOSED.**

### Step 0080 — `.WET` in the repo: an applet that edits the film record
- **WET builds here.** `make` in the checkout links `test_wet`; its self-test reports **76 checks, 0 failed**. Its Lua
  half wanted `externals/wua`, and the fix is to link the sibling `Wua` rather than clone a second copy — **one VM in
  the tree**, because two copies of a Lua in one link is how errors that look like ghosts happen.
- **New in `wet/`:**
  - `wubu3d_wet.c` — the bridge, deliberately **three functions wide**: `wu3d.summary()`, `wu3d.shot(i)`,
    `wu3d.audio(path)`. Everything numeric comes from `wu_film`/`wu_cut`, so the applet cannot disagree with the
    renderer about a duration — the anti-double-coding rule applied at an API boundary instead of inside a file.
  - `film.wet` — the applet: header, one label per shot, a note about holds, and a button that re-bounces the
    soundtrack from the same record.
  - `wet_host.c` — builds the applet headless, then reads every label back through the framework.
- **Verified:** `make wet` then `./wu3d_wet wet/film.wet` prints
  `head 3 shots, 4.00 s, 24 fps` / `s0 shot 0 1.60 s on 1 cue 4` / `s1 shot 1 1.20 s on 2 cue 1` /
  `s2 shot 2 1.20 s on 1 cue 2` — the shot on twos reads `on 2`, which is the record, not the script.
- **Two defects found by running it, both the "silent fallback" class again:**
  1. **`wb_lv_str` keeps a pointer, it does not copy.** Returning one `static char line[160]` from every call left all
     three applet labels pointing at the same bytes, so every shot read as the last one — "shot 2" three times, with
     the widget tree built perfectly and no error anywhere. Fixed with a rotating ring of buffers, with the reason at
     the call site.
  2. **`make wet` said "up to date" and built nothing**, because a *directory* named `wet/` shadowed the target name.
     `.PHONY: wet`.
- **Also new:** `scripts/fetch_wet.sh` (clones WET, links Wua), the `wet:` Makefile target, and `film_hold_of()` /
  `cut_hold()` so an editor can read back the hold it wrote.
- **STATUS: CLOSED — the standing order "WUA for Lua in repo, .WET for .NET in repo" is met for both.**

### Step 0081 — the repo gets a face: README rewritten, v0.1.0 tagged with the film attached
- **The front page was describing a different project.** `README.md` in the working tree was the old **Python +
  Blender** spec-to-film pipeline (`python3 wubu3d.py demo`, Cycles render times, numpy scoring) — none of which is in
  this repository — and the version published to GitHub was a *third* text, about `wuburaster.c` and the 2D pipeline.
  A stranger arriving at a C11 engine read about Python scripts that do not exist here.
- **Rewritten from the tree, not from memory.** Every number in the new README is one this session measured and
  committed: **362 assertions / 0 failed / no warnings**, 50 modules and 311 functions with no file over 530 lines, a
  film of **4.000000 s** with **82 drawn / 14 held** on twos, hold vs `--no-hold` **byte-identical** (8636 vs 9841 ms),
  sound at **−22.6 dB mean, −1.3 dB peak**, the reverb reporting **1.50 s** and measuring **1.35 s**, an assembled
  frame at **mean 97.4 over 91 %**. The "not done" section names the data-driven light rig and the ungated colour
  space, because a README that only lists successes is a brochure.
- **The publisher now carries `README.md`** — previously it lived only in the clone, so it could rot forever without
  anyone noticing. That is how it drifted two projects out of date.
- **`v0.1.0` tagged and released** at `b75d5a2` with the film attached rather than merely described:
  release page **200**, asset **film_cut.mp4 150,844 bytes**, h264 + aac, **4.000000 s** on download; and
  `sfx_whoosh.wav 240,044 bytes` beside it.
  → https://github.com/waefrebeorn/wuBu3D/releases/tag/v0.1.0
- **Honest state of "famous":** **0 stars**, 5.1 MB, pushed today. The release is the first thing a stranger can
  download and check, which is the part that is in my control.
- **STATUS: CLOSED.**

### Step 0082 — correction: videos and build output do not belong in the repository
- **What I did wrong:** attached `film_cut.mp4` (150,844 B) and `sfx_whoosh.wav` (240,044 B) to the v0.1.0 release, and
  left `renders/` in the tree. A video is not source, and a release page is not a video host. **User: "videos do not go
  on github wtf."** Correct, and the fix is not a discussion.
- **Deleted:** both release assets (HTTP 204 each; release now lists **0 assets**).
- **Cleaned out of the tree: 74 tracked files** — `build/` (37 object files and dependency files), the `wu3d`,
  `wu3d_host` and `wu3d_wet` binaries, `renders/film_cut.mp4` + `.wav`, and `THE_LAMP.mp4` (1.9 MB, the largest file in
  the repo and a leftover from the previous project). Tracked media/build files: **0**. Tree: 309 files.
- **`.gitignore` added** for `build/`, `*.o`, `*.d`, the three binaries, `bin/`, all render outputs (`*.mp4`, `*.wav`,
  `*.y4m`, `*.ppm`), and the fetched runtimes (`third_party/Wua`, `third_party/WET`) — so this cannot silently come
  back on the next `git add -A`.
- **Renders stay local.** `renders/` remains on the machine that made them; the README says so, and the film still goes
  over chat when it needs to be shown. `THE_LAMP.mp4` is recoverable from history (`git show 8b8389e:THE_LAMP.mp4`); it
  is only removed from the tip.
- **STATUS: CLOSED.**

### Step 0083 — `wu_light`: a rig with colour and presets that survive distance
- **The gap:** since the beginning, every caller filled `f->lights[]` / `f->lint[]` by hand. The first hand-written rig
  came out black (the arrays were never set anywhere in the tree), and the second cost three render iterations: the
  shader divides by `(1 + d²)`, so a key that reads at 4 m is invisible at 10 m, and intensity had to be re-tuned per
  camera. That is unit conversion by trial, not art direction.
- **New module `src/wu_light.{c,h}`:** `WuRig` (position, intensity, colour; opaque, allocation once), `rig_apply()`
  clamped to the shader's eight lights and **clearing the rest** (a frame reused between shots must not keep the last
  shot's rig), `rig_lit_value()` so a caller can ask what a rig produces without rendering, and
  `rig_three_point()` — key up-left at `strength`, fill right at a third, rim behind — with the `(1 + d²)` falloff
  **pre-multiplied**, so `strength` means the same thing at 2 m and at 20 m.
- **Per-channel lighting.** `Frame` gained `V3 lcol[8]`, `frame_alloc` sets every one **white** (explicitly — zeroed
  would have turned every scene black the first time someone set a light without a colour), and `shade_pixel`
  accumulates three channels instead of one. With white lights the change is bit-identical: the suite stayed green
  before a single new test was added.
- **Gates (362 → 365):**
  - a 10-light rig applies **8** and never writes past the array (`lint[7]` = 4.0, the 8th light, intact);
  - the same three-point rig at **4 m and 12 m lights to 1.477 and 1.477** — within 1 %; fill is **0.33** of key;
  - a red key on a white surface gives **R 229 vs G 80** — colour reaches the shader, and it is not a grey.
- **Two preset corrections that only rendering could find:**
  1. **Rim at 1.5× the key is a portrait setting.** Placed above and behind the subject, it is also above every
     horizontal surface, and a floor lit by a 1.5× light came out near-white twice while every test passed. Now **0.6×**.
  2. **A key at 7 m blows out the near floor.** The preset normalises exposure at the *subject*, but the floor runs
     toward the light and inverse-square wins. Moved to **14 m** — which is why film sets use big lights far away
     rather than small ones close.
- **`tools/film_cut.c` now uses the preset** instead of six hand-tuned numbers, deleting the comments that recorded
  every failed attempt.
- **Honest state of the look:** the room reads (lit floor, wall behind, warm key and cool fill) but it is flat — there
  is no light size, no soft shadow from the rig, and no specular. The rig answers *which lights, how bright, what
  colour*, and nothing more.
- **Suite: 365/365.** `STATUS: CLOSED.**

### Step 0084 — shadows through the engine's map, and the honest reason you cannot see them yet
- **First attempt was wrong and the render said so.** `shadow_planar` projects *every face* of a box along the light,
   and the overlapping sheared quads each darken the floor — the room went near-black. A shadow is not "the mesh
   again, darker". Removed.
- **The right path was already in the engine:** `shadow_build()` renders depth from the key, `shade_pixel` already
  consults it through `shadow_at()`, and the tool had simply never built a map. It now builds one per frame from a
  two-node scene (the boxes owned by their nodes — the first version made both nodes *borrow* one mesh and
  `node_free()` freed the same arrays twice, a double free that only appeared at teardown).
- **Acne, found at bias 0.015:** the boxes came out in a green stipple, which reads as a texture and is therefore easy
  to mistake for one. `bias 0.06` and **2×2 PCF** clear it without widening the shadow.
- **Gate (365 → 366), two-sided and measured through `shade_pixel` at two world points:** a floor point under the box
  goes **163.5 → 67.4**, a point three metres away is **unchanged at 151.2**, map built **244 texels**. The first
  version of this test failed with the shadow code correct — I had put the blocker at z = −1.5 when the ray from the
  light to that point crosses y = 1.5 at z ≈ −0.47.
- **And the part that matters: you still cannot see the shadows in the film.** The props shot's floor measures
  **24.7/255** after tonemapping, so a shadow is present, arithmetically correct, and visually invisible. Brightening
  the floor to make it read blew out the establishing shot, which sees the same floor at a grazing angle near the key.
  **One albedo cannot serve two shots with different exposure.** The fix is per-shot lighting in the record — a rig
  field on `FilmShot` — and that is a recorded gap, not another slider. A number proves the feature; only the record
  can prove the picture.
- **Suite: 366/366.** `STATUS: CLOSED for the pass; OPEN for per-shot lighting.**

### Step 0085 — exposure belongs to the shot
- **The problem, stated exactly:** one albedo cannot serve two shots that see the same floor from different angles.
  Lifting the floor until a contact shadow read in the props shot blew out the establishing shot at a grazing angle,
  and every fix in the set's albedo moved both.
- **`FilmShot` gained a `FilmLight`:** strength, working distance, and key/fill/rim colours. `strength <= 0` means
  "renderer default" (`0.55` at `8 m`), so every film written before the field existed renders exactly as before —
  which the gate checks rather than assumes.
- **`film_shot_light()`** resolves a shot's light with that default applied. It lives in `wu_film.c` and **wu_film does
  not include wu_light**: the record stays data, and a caller that never lights anything does not link the rig.
- **Gate (366 → 367):** two shots of one film at **0.34 / 14 m** and **0.75 / 9 m** light to **0.60** and **1.06** —
  the lit value follows the shot. An unset shot resolves to **0.55 at 8 m**.
- **The number that is more interesting than the gate:** the strengths differ by **2.2×** and the lit values by
  **1.77×**, because ambient is a constant `0.22` on every surface and the two rigs sit at different distances.
  Ambient compresses every exposure ratio in the engine. Asserting `> 1.7` rather than `≈ 2.2` is the difference stated
  out loud instead of hidden behind a loose threshold.
- **Still imperfect, and named:** the props shot now reads — floor visible, wall lavender, boxes grounded — but there
  is **shadow acne left on one front face** (a 256² map over a 62° cone at 9 m is coarse) and a **blown white wedge**
  where the key is closest to the floor. Both are the same missing feature: **the light has no size**, so there is no
  penumbra, no softening, and no way to trade sharpness for cleanliness. That is the next thing, and it is a lighting
  model change, not a parameter.
- **Suite: 367/367.** `STATUS: CLOSED for per-shot exposure; OPEN for light size.**

### Step 0086 — a light with a size: PCSS-lite penumbra, and the bias that had to scale with it
- **The named defect** from the previous step — acne on a front face and a stair-stepped edge — is one missing thing:
  the light has no size, so it casts no penumbra and there is nothing to trade sharpness for cleanliness.
- **`Frame.shadow_radius`** (world metres, 0 = point light). Non-zero enables a blocker search in `shadow_at_taps()`:
  find the nearest blocker in a 5×5 search, then widen the tap spacing by `(gap / z_blocker) · radius` projected
  through the light's frustum, clamped to 6 texels. **Radius 0 skips the search entirely** and the old path runs
  bit-identically — the suite stayed green before any new test.
- **Gate (367 → 368):** walk a line of floor points across the shadow edge and count the partly-lit samples.
  Point light **8**, near blocker (0.8 m up) **20**, far blocker (2.6 m up) **59** — a penumbra exists and it widens
  with the blocker's distance, which is the definition of a soft shadow rather than a blur.
- **The bug the render found that the gate could not:** with a radius set, the box faces became a **screen-door
  dither**. Widening the filter widens the depth error across the taps, and a bias sized for one texel fails six
  texels away — so the surface shadowed itself. Fixed by scaling the bias with the filter width
  (`bias_eff = bias · spacing_used`, only when a radius is set). A soft shadow and a fixed bias are incompatible;
  the second must follow the first.
- **Also this step: 4 GB reclaimed.** `out/` held 1.8 GB of `.bin` depth/normal buffers and 1.35 GB of `.ppm`
  frames from earlier experiments — all regenerable — plus 1.4 GB of scratch and package caches. Kept every final
  MP4, the reference material and every toolchain. **19 G → 15 G used, 8.4 G free.**
- **Suite: 368/368.** `STATUS: CLOSED.**

### Step 0087 — workqueue item 5: hoisted row terms, because the incremental form fails its own gate
- **The queue asked for incremental edge functions** ("three barycentrics per pixel become two adds") with the gate
  *same image, max channel diff 0*. **Those two requirements are incompatible**: accumulating `w0 += dw0dx` along a row
  is not the original expression, and the image hash moved `4b769e29 → ca499b66` at identical coverage (282,478 px) and
  382/382 tests. The first attempt also lost **14 % of coverage** — my bug: `continue` skipped the increment, so every
  rejected pixel desynchronised the row. Capturing-then-bumping fixed the coverage and left the hash different, which
  is the honest answer: the technique is fine, the gate is right, they do not meet.
- **Shipped instead: row-invariant terms hoisted.** `(cy - py)`, `(by - py)`, `(ay - py)` are constant across a row;
  computing them once per row removes **four subtractions per pixel** and is **bit-exact** — identical operands in
  identical order, so identical rounding.
- **Gate, both halves:** image hash **4b769e2962d17153 before and after**, 282,478 px covered, forward == deferred,
  stable across runs. Time (min of 6, interleaved with the old binary because the box is shared): **forward
  29.82 → 29.03 ms**, **deferred 21.77 → 21.52 ms** — about **2 %**. Small, and the reason is worth writing down: the
  loop is dominated by shading and memory, not by two subtractions per pixel. The queue's estimate of "raster ≈ 4.9 ms
  of a 9.2 ms frame" is not what this scene measures at 540×960, and a benchmark that reports a mean on a loaded box
  measured the same build at 22 ms and 111 ms ten minutes apart — hence min-of-N.
- **New tool `tools/raster_ref.c`:** FNV hash + coverage for the bench scene, and `--time N` for min-of-N timing of
  both paths. `docs/WORKQUEUE.md` item 5 moved to DONE with these numbers attached.
- **Suite: 382/382.** `STATUS: CLOSED (as a hoist, not an incremental step).`

### Step 0088 — `wu_shutter`: motion blur by accumulation, and the film with nothing to blur
- **The gap:** the engine had spatial blur (`wu_blur`) and depth of field (`wu_dof`) and no **motion** blur. At 24 fps a
  camera integrates for 1/48 s at a 180° shutter; rendering one instant and calling it a frame is why CG reads as a
  slideshow where film does not.
- **New module `src/wu_shutter.{c,h}`:** `shutter_samples(angle, budget)` (180° of a budget of 8 → 4; 360° → 8; closed
  → 1), `shutter_time()` with the interval **centred on the frame's own instant** (starting it at t gives every frame
  half a shutter of lag, visible as the scene trailing the camera on a pan), and a **double** accumulator —
  `shutter_clear/add/resolve`. No motion vectors: reprojection needs per-pixel velocity and manufactures the classic
  artefacts; accumulating real sub-frames is exact and costs N× the render.
- **Gates (382 → 385):** 4/8/1/4 sample counts; one sample sits exactly on t while four straddle it (0.9922 … 1.0078,
  centred); and **three copies of an image average back to it bit for bit**, with black+white resolving to **128, not
  127** — a truncating average would darken every static frame by one level, which is a bug you can only see in a
  difference image.
- **Wired into `tools/film_cut.c` behind `--blur`** (never across a cut: a blur that carries the outgoing shot's
  geometry into the incoming one is a dissolve nobody asked for).
- **What the render says, and it is not what I wanted:** between the blur and no-blur renders of the same frame,
  **3 pixels differ by more than 2 levels and the maximum difference is 5**. The camera drifts about **1 px per frame**
  in this film, so four sub-samples over half a frame move it about half a pixel — the integration is correct and there
  is essentially nothing to integrate. A proper demonstration needs a shot with real motion (a whip pan or a moving
  subject), which is content, not engine.
- **Second defect, found by looking at the frame rather than the numbers:** with a subject now sweeping at 5 m/s the
  blur render was **identical to no blur** (3 px, max 5). Cause: `film_at()` **quantises to the frame index**, so its
  `local` is the same for every sub-sample and all ten samples render the same pose. Fixed by anchoring on the frame's
  quantised local time plus the exact sub-frame delta (`local = fr.local + (ts - t)`), clamped to the shot. Only the
  image showed this; the hash gate would have passed a feature that did nothing.
- **Also learned:** four sub-samples over a ten-pixel sweep gave **four distinct ghosts**, not a streak — the sample
  count has to exceed the smear length in pixels. Budget raised to 20 (10 sub-frames), render cost **367 ms per drawn
  frame** against ~70 ms sharp.
- **After the fix:** the same frame differs from the sharp render in **266 pixels by more than 8 levels, max 36**. The
  integration is real and measurable; at 384×288 with a ten-pixel smear it is visually **subtle**, and the suite gate
  that proves the point is the one rendering a box at two positions and finding **1,604 pixels that are neither** the
  background nor the box — coverage no single frame contains.
- **Suite: 385/385.** `STATUS: CLOSED. Numerically proven; visually subtle at this resolution — the honest summary is
  that accumulation blur needs either more samples or a faster subject before it reads as cinematic.**

### Step 0089 — measuring double coding instead of asserting it is absent
- **The instruction** is "prevent double coding". A claim that there is none is worth nothing; a **tool** that finds it
  is worth something. `tools/dupcheck.py` parses every definition in `src/wu_*.c` (387 functions across 57 translation
  units), then runs two passes: **exact** (same name twice, or two names with byte-identical normalised bodies) and
  **Jaccard over token sets** (bodies that share most identifiers and operators without being identical).
- **What it found on the first run:** zero duplicate names, zero identical bodies — and **four primitives written
  twice**: `clamp01`/`cl01` and `rnd`/`frnd`, two clamps and two linear congruential generators with the same constants
  (`1664525`, `1013904223`, `>>8 & 0xffff / 65535`) in four files. The RNG was the dangerous pair: two generators with
  identical constants are indistinguishable until one of them is edited, and then grain and scatter stop reproducing
  from the same seed, with nothing pointing at the cause.
- **`src/wu_num.h`** now holds `wu_clamp01` and `wu_rand01` as `static inline`. Deliberately not a general maths header:
  it contains exactly what was duplicated, needs only `<stdint.h>`, keeps no state, and a module that wants a clamp does
  not have to pull in a library.
- **Gate for the merge (behaviour, not structure):** suite **385/385** and the raster hash **`4b769e2962d17153`,
  282,478 px** — unchanged. A de-duplication that moves the image is not a de-duplication.
- **Fifth pair, real and larger:** `skin_smooth` and `skin_weights_diffuse` were the same forty-line Laplacian loop,
  one honouring a pinned mask and writing `lam * acc * inv` where the other wrote `acc *= inv; lam * acc` — the same
  value in a different multiplication order. Merged **only after a probe showed the unpinned path is bit-for-bit
  identical** (`memcmp` over the whole weight array returns equal), so `skin_smooth` is now a three-line call with a
  proof rather than a refactor with a hope. Suite still **385/385**.
- **The remaining four findings are API variants, not duplication** and are left alone: `cut_hold`/`cut_set_hold` is a
  getter and its setter; `exr_write_rgb`/`exr_write_rgb_z` are two-line wrappers that exist to spare callers from
  building a `Passes` struct; `blur_rgb8_inplace`/`blur_rgb_f32_inplace` differ in element type; `text_face_draw`/
  `text_face_to_buffer` are one blitter with two targets, which is the point of that module. A Jaccard score is a
  question, never a verdict.
- **`tools/dupcheck.py` exits 1 when it finds anything**, so it can gate a commit.

### Step 0090 — 16-bit output, and the render that had nothing to put in it
- **The queue item** was "16-bit output; cartoon gradients band at 8 bits after fog; gate: read back 756 unique levels
  or more on a gradient ramp". The writer was the easy half.
- **`src/wu_iout.{c,h}`:** `ppm16_write` / `ppm16_read` / `ppm16_levels`, P6 with maxval 65535, big-endian samples,
  clamping and NaN-safe.
- **First build shipped a defect the gate could not see.** `ppm16_write` applied `post_srgb_encode` to its input.
  The ramp gate passed — 1024 levels — because a ramp has 1024 distinct inputs whatever curve you put them through.
  Then `tools/grad16.c` rendered the bench frame and reported **11 levels at 8 bits and 5 at 16** — fewer, which is
  impossible unless the two are not the same data. Cause: `shade_pixel` returns sRGB-**encoded** values in 0..255
  (`to8` is only a clamp), so encoding again is a second transfer function applied to already-encoded numbers.
  The writer now takes display-referred 0..1 and applies nothing, and the domain is stated in the header.
- **The real gap was upstream.** With the curve fixed the tool still read the wrong buffer, because `shade_pass`
  computes `o[3]` in float and immediately writes `to8(o[0])` — the radiance is gone by the time anything could keep
  it. **`Frame.hdr`** (optional, NULL by default, display-referred 0..1) now holds the value `to8` is about to
  truncate. Three lines in the shade loop, one field, one `free`.
- **Measured on the bench frame, 540×960, fog 0.02/0.08:** **65 unique red levels at 8 bits, 11,710 at 16 (×180).**
  Sixty-five is the whole frame — that is what the banding was.
- **Suite 382 → 388:** the 1024-step ramp round-trips to 1024 levels against 237 at 8 bits, the same data at 8 bits
  cannot reach the threshold, and **the reader refuses an 8-bit PPM** rather than shifting its bytes. The last one is
  the negative control: a reader that cannot reject the wrong format is not checking the format.
- **Scope, stated honestly:** `hdr` holds what the shade pass wrote. Unlit geometry and the ink pass run after
  shading and touch `rgb` only, so a 16-bit frame of a scene with unlit objects would be missing them in the 16-bit
  plane. Nothing in the film uses 16-bit yet.
- `tools/grad16.c` exits **3** when a frame shows no material gain, so the claim cannot rot silently.
- **Suite: 388/388.**

### Step 0091 — splitting the file that had grown past the rule I set
- **`src/wu_tests_y4m_7.c` had reached 902 lines** — the largest hand-written translation unit in the engine, and more
  than twice the 527-line ceiling established when the monolith was first divided. It grew one appended gate at a time
  (shutter, 16-bit) with nobody checking the file it was growing into. That is exactly the failure mode the rule exists
  to prevent, so it gets fixed before anything else lands there.
- **13 top-level blocks, cut at block boundaries only, in original order**, three files:
  `wu_tests_y4m_7_a.c` (blocks 1–4, **359** lines), `_b.c` (5–10, **377**), `_c.c` (11–13, **180**). The original name
  survives as a **12-line sequencer** calling the three in order, so the call site and the contract do not move.
- **Packing is by line budget, not by count.** The first attempt split 13 blocks seven/six and produced a 587-line
  `_a` — still over the ceiling, because block sizes run from 40 to 116 lines. Greedy contiguous packing under a
  400-line budget is what actually lands all three under the limit.
- **Two splitter defects, both caught before the commit:** the preamble included the old function signature, emitting
  `void wu_test_y4m_7(void)
void wu_test_y4m_7_a(void)
{` and a build error at line 10; and the run had to be
  rebuilt from a clean `build/` before any diff meant anything — the first "388 passed" came from the previous binary,
  which is precisely the trap that makes a structural change look verified when it is not.
- **The gate is the output, not the pass count:** `diff` on the full 391-line suite output before and after the split
  is **empty**. A pass count can survive a reordering, a dropped block that another block re-asserts, or a lost
  message; byte-identical print order cannot.
- **Suite: 388/388.** Largest hand-written file in `src/` is now **`wu_tests_pcf_1.c` at 463 lines**; nothing exceeds
  the ceiling.

### Step 0092 — the queue item that measurement killed
- **Item 6 asked for tile-based binning** on the premise that "bands already parallelise; binning triangles per tile
  would cut the per-band iteration over every triangle". The premise is a guess about where time goes, so it was
  measured before being built.
- **`tools/tilebench.c`** (new): builds an N-node grid scene, renders deferred at a settable resolution, prints the
  hash, the covered count and **min-of-N** time for one and four threads. 400 nodes, hash **`3bca065d8f6c2fb0`**,
  518,400 px covered.
- **The decomposition:** **1.01 ms at 54×96** (5,184 px) versus **94.44 ms at 540×960** (518,400 px). Traversing all
  400 nodes, transforming and projecting every triangle, costs about **one millisecond**. The frame is ~93 ms of
  pixel work.
- **Therefore binning can save at most ~1 %** and adds an index build to every frame. The item's gate ("a scene with
  400+ primitives shows a lower total ms") would be satisfied only by noise — the same build measured **82.00 ms** and
  **132.42 ms** on separate four-thread runs.
- **Closed without code.** A queue is a list of hypotheses, not a list of orders; spending a day implementing a
  binning index to shave a millisecond out of ninety-four is how a project gets slower and more complex at once.
- **What the measurement did open:** per-pixel cost is **73 ns/px at 180×320** and **182 ns/px at 540×960** — 2.5×
  worse per pixel at full resolution, which is the signature of cache misses in the G-buffer rather than arithmetic.
  That is a real target and it is now item 8, with its own numbers.
- **Suite: 388/388.**

### Step 0093 — the frame is 86 % shader, and the hypothesis that said otherwise is dead
- **Item 11 blamed the deferred G-buffer** for the 2.5× per-pixel cost rise between 180×320 and 540×960. That was an
  inference from a curve, not a measurement, so it got measured.
- **`tools/tilebench.c --decompose`** renders the same 400-node scene under three configurations **interleaved inside
  one process** (min of 5). Interleaving is not fussiness: sequential runs of the same build reported **94.44 ms** and
  **32.04 ms** minutes apart, so any comparison across processes measures the box.
  - raster + shade + fog **89.96 ms**; no fog **82.69 ms** (**fog 7.26 ms**); raster only **12.21 ms**
  - therefore **shading is 77.75 ms — 86 % of the frame**, and rasterising is 13 %
- **`tools/shadebench.c` kills the cache theory:** calling `shade_pixel` directly, with no G-buffer and no rasteriser,
  costs **174 ns/px**, which is the whole shading cost reproduced in isolation. The buffers are not the problem.
- **And the cost is not the lights either:** 2 lights **155 ns/px**, 1 light **156**, **0 lights 149** — a 149 ns/px
  floor with the light loop doing nothing, fog off, and `shadow.smap` NULL so `shadow_at` returns on its first line.
  What remains is the rim term's normalise plus call overhead on a core with roughly one effective CPU.
- **One real and actionable number came out of it:** the soft-shadow blocker search costs **298 ns/px** against
  **177** for the same shader with a point light — it roughly doubles the shader. Worth knowing before any scene turns
  a light radius on.
- **Item 11 rewritten rather than closed**: the gate stays ("identical hash, lower min-of-N ms"), the dead hypothesis
  is replaced by the measured one, and the candidates are re-ordered — trim a `sqrtf` from the rim term first, SIMD
  the shader second, and nothing at all about the G-buffer.
- **Suite: 388/388.** Two new tools (`tilebench`, `shadebench`) and `tools/pxhash.h`; no engine code changed, because
  nothing measured so far justifies changing it.

### Step 0094 — 9:16 output, and a diagnosis I made from one picture
- **The format:** every reference short in the census is portrait (1080×1440, 1080×1920); this film is 4:3. The width
  and height are compile-time macros now, so a vertical cut is `-DWU_FILM_W=540 -DWU_FILM_H=960` with no code change —
  `cam_make`'s fov is **vertical** (`f = h/2 / tan(fov/2)`), so the same 44–58° keeps the vertical framing and narrows
  the sides, which is what a vertical frame of a mostly-vertical composition wants.
- **The title card reads better in 9:16 than in 4:3.** "THE ROOM" on its red plate fills the frame; the landscape
  version had more dead space either side.
- **Then I made a mistake worth recording.** Shot 1 at 9:16 came back as an empty wall and an empty floor, and I
  concluded the narrow field had **cropped the subject out** — that this was the in-engine version of centre-cropping a
  wide frame, the thing this project's own notes warn about. So I wrote `fov_for_canvas()`: hold the **horizontal**
  field constant and let the vertical adapt, which turns 58° at 4:3 into **105°** at 9:16.
- **It did not bring the subject back, because the subject was never there.** Frame 20 of the *landscape* render is the
  same empty room. The establishing shot is an empty room by design; the boxes belong to the later shots. The
  "crop" was a conclusion drawn from a single image with nothing to compare it to.
- **Reverted.** The conversion is gone, not left in the tree as an unused helper: it changes every frame of the film to
  solve a problem that does not exist, and a function nobody calls is a claim nobody checks.
- **The rule this re-learns, at my own expense:** one frame cannot show you a crop. The comparison between the same
  frame at both aspects is the measurement, and it takes one extra command.

### Step 0095 — minimal includes: 33 removed, and the compile-time argument refuted
- **The doctrine** is "minimal includes, no god headers". Rather than audit by eye, `tools/min_includes.py` removes one
  `#include "wu_*.h"` line at a time and asks the compiler whether the unit still compiles
  (`-fsyntax-only -Werror=implicit-function-declaration`, so a missing prototype cannot pass as C89 implicit
  declaration). An include whose removal compiles is unnecessary by definition.
- **First version was unsound and the build proved it.** Testing each include against the ORIGINAL file reported
  **all 27** of `wu_tests.c`'s project includes as unnecessary; removing all of them failed with `unknown type name
  'Clip'` — two headers both declared it, so each looked removable alone and removing both broke the unit. Rewritten
  greedy: one removal at a time, re-validated after each, iterating to a fixpoint. It then correctly removed **26 of
  27** and kept the one that actually provides `Clip`.
- **33 include lines across 6 units removed:** `wu_tests.c` 26, `wu_main.c` 3, and one each from `wu_aa.c`,
  `wu_cartoon.c`, `wu_tests_ink_shadow_8.c`, `wu_tests_out_9.c`. Notable: `wu_tests.c` does not need `wu_tests.h` at
  all, because it declares its own callees.
- **Behaviour unchanged, as it must be:** suite **388/388** and the raster hash **`4b769e2962d17153`, 282,478 px**.
- **The compile-time claim does not survive measurement.** Five interleaved compiles of the heaviest unit
  (`wu_tests.c`, 26 headers lighter) against the original: **0.063–0.069 s both ways**. Twenty-six small guarded
  headers are not where compile time goes; the code is. The hygiene argument — a unit that includes 26 things it does
  not use is 26 undeclared couplings — is the one that stands, and it is the only one claimed from here on.
- **Suite: 388/388.**

### Step 0096 — "C11 only", checked: 52 violations to zero, and a latent bug the fix exposed
- **`make pedantic`** syntax-checks every translation unit under `-std=c11 -pedantic` and fails on any warning. The
  first run reported **52**: 47 × *"ISO C99 requires at least one argument for the `...` in a variadic macro"*, 4 ×
  *"ISO C forbids braced-groups within expressions"*, and 1 × *"invalid use of pointers to arrays with different
  qualifiers in ISO C before C23"*.
- **The statement expression** was `TV_AT(CX, CY)` in `wu_tests_pcf_1.c`: a `({ ... })` macro computing a squared
  gradient over a ±5 px window, expanded at four call sites. Replaced with a `static float tv_at(const Frame *, int,
  int, int, int)` — C11, debuggable, and not re-expanded.
- **The qualifier warning** was `glow_tri(..., const float e[3][3], ...)`: that parameter is `const float (*)[3]`, and
  passing a `float (*)[3]` to it adds const at the second level, which ISO C forbids before C23. Flattened to
  `const float *e` with `e[k]`, `e[3+k]`, `e[6+k]`; there is no second level left to disagree about.
- **The 47 macro warnings** were `CHECK(cond, "message")` with no variadic argument, plus the `##__VA_ARGS__` comma
  elision that made it work. Both are GNU extensions. The report is now **`check_report()` in `src/wu_check.c`**
  taking a `va_list`, with two macros: `CHECK(cond, fmt, ...)` for interpolated messages and `CHECK0(cond, msg)`
  which prints `"%s"`. 48 two-argument call sites moved to `CHECK0` — all of them contain no `%`, so the printed text
  is unchanged.
- **The refactor found a real defect, which is the point of doing it.** One test went from
  **"(58 links)" to "(0 links)"**: `CHECK(cloth_init(&c, 4, 4, 0.5f) == 0, "... (%d links)", c.nlinks)` — the
  initialiser sat inside the condition and produced the value printed by the message. That only ever worked because
  the old macro tested the condition *before* calling printf; once both became arguments of one function call, the
  unspecified evaluation order showed itself and `c.nlinks` was read first. Hoisted to its own statement. A test that
  depends on argument evaluation order is not testing the engine, it is testing the compiler.
- **Gate:** `make pedantic` → *clean — 63 translation units, 0 warnings*; suite **388/388**; and the full 391-line
  suite output is **byte-identical** to the baseline taken before the y4m split, so the C11 work changed no behaviour.
- **Suite: 388/388, 0 pedantic warnings.**

### Step 0097 — self-contained headers, and two checker defects found by trying to break them
- **`tools/header_check.py`** compiles a translation unit whose entire content is `#include "wu_x.h"`, for every header.
  **All 54 compile alone** — the module discipline held. The check matters because the failure is silent: a header that
  only works after `wu_math.h` looks fine in every real build and gives the next person `unknown type name 'V3'` with
  no clue.
- **Three failed attempts to prove the gate could fail, all instructive:**
  1. The control header was named `zz_negctl.h` — the checker's glob is `wu_*.h`, so it was never seen. **A control
     that is invisible tests nothing.**
  2. The second control appended two identical functions to a header and **passed**, because `dupcheck` only scanned
     `wu_*.c`. A duplicated `static inline` in a header was completely invisible.
  3. After teaching it to scan headers, the control *still* passed: the exact-duplicate pass only compared definitions
     with the **same name**, and the Jaccard pass skips bodies under 8 tokens. Two three-token functions with the same
     body satisfied neither.
- **Fixed properly:** `dupcheck` now scans `.c` and `.h`, and has a third pass — **identical bodies under different
  names**, hashed across the whole tree. The control now fails the gate (2 findings with it, 0 without).
- **That third pass immediately found real duplication the earlier passes had missed:**
  `clampf` in `wu_math.h` *and* `wu_ramp.c` (and removing the copy revealed the file never included `wu_math.h` at
  all — the first fix traded duplication for an implicit declaration), and **`q_mul` / `qmul4`** in `wu_skin.c`, 267
  character-identical bytes differing only in `const float a[4]` versus `const float *a`.
- **And a correction to my own earlier judgement:** the Jaccard pass reported `q_mul`/`qmul4` at **1.00** in step 0089
  and I dismissed it as an API variant without opening it. A 1.00 score is the one case where you do not need to look
  it up — it is the same function.
- **Gates:** `make check` runs pedantic (0 warnings), headers (54/54 alone) and dupcheck (PASS); suite **388/388**;
  raster hash **`4b769e2962d17153`, 282,478 px** unchanged. Documented API variants live in `tools/dupcheck.allow`,
  each with its reason on the line, so the gate fails on anything new.

### Step 0098 — the app was including its own test suite, and that was the whole hub
- **Question:** how many project headers does a translation unit pull in when it includes just `wu_main.h`? Answered with
  `gcc -E -H`: **50**, which is nearly the entire engine. The application entry point does not need 50 headers; it needs
  a handful.
- **Cause:** `wu_main.h` included **`wu_tests.h`** — the test harness, which exists to aggregate all 46 engine headers so
  a test file can call anything. A shipping binary was pulling its own test suite into every unit that touched main.
- **Fix:** the include is gone from `wu_main.h`. What `wu_main.c` actually uses it now includes itself —
  `wu_post.h` (`PostParams`, `post_defaults`) and `wu_lut.h` (`Lut3D`) — and `--test`'s call to `test_all` got a
  **one-line prototype** instead of a header, because the app needs one symbol, not 49 headers' worth of them.
- **Measured result:** a unit including `wu_main.h` alone now pulls **16** project headers instead of **50**.
- **Two process notes, both of which nearly produced a false result:**
  - The first patch of `wu_main.h` **never ran**: it was in a cell that died on a Python syntax error before execution,
    and the following "clean build" was clean because nothing had changed. A build that passes proves nothing unless the
    change is known to be in the tree.
  - `tools/header_includes.py` reported 34 more includes as removable, and **the build rejected them twice** — first
    `Node` (from `typedef struct Node Node;`, a form the extractor could not parse), then `Frame` in `wu_main.c`, which
    had been getting it through the harness. The tool is now report-only; the compiler is the arbiter.
- **`wu_render.h` lost four more includes** (`wu_raster.h`, `wu_shadow.h`, `wu_ink.h`, `wu_check.h`) — and this one needed
  the same correction: `wu_render.c` genuinely uses `raster_tri` and `CHECK`, so those two moved into the **.c**, where
  the code that calls them lives. The header now pulls **8** project headers instead of 12. `ShadowMap` was the
  instructive one: it looked necessary because `Frame` contains one by value, but `wu_frame.h` already supplies it.
- **Gates:** clean build from scratch, suite **388/388**, raster hash **`4b769e2962d17153`, 282,478 px**,
  `make check` green (0 pedantic warnings, 54/54 headers self-contained, dupcheck PASS).

### Step 0099 — opaque structs: measured first, then proved on the smallest one
- **"Opaque structs" cannot be applied to this tree at once, and the measurement says exactly why.** Every public struct
  was counted — fields, translation units that mention it, and direct field accesses:

  | struct | fields | TUs | field accesses |
  |---|---|---|---|
  | `Frame` | 63 | 32 | **628** |
  | `V3` | 3 | 33 | 516 |
  | `Mesh` | 3 | 13 | 153 |
  | `Cam` | 9 | 20 | 112 |
  | `Grade` | 2 | 1 | **6** |

  `Frame` is a 63-field struct poked 628 times from 32 units: making it opaque is a rewrite of the engine, not a
  refactor, and doing it to satisfy a rule would be the worst reason to do it.
- **`Grade` was converted, as the proof of the pattern and not as the satisfying win.** It was a two-field struct in the
  header, passed **by value**, with four `extern const Grade` presets — so every consumer could read `g.exposure` and
  `g.tint`, and any field added later would be a source change in every unit that included the header.
- **Now:** `typedef struct Grade Grade;` in the header, the definition in the `.c`, presets behind `grade_day()`,
  `grade_night()`, `grade_sunset()`, `grade_horror()` returning `const Grade *`, `grade_new`/`grade_free` for a grade
  the presets do not cover, and `grade_exposure`/`grade_tint` so a test can assert preset values without reaching
  inside. `grade_pass(Frame *, const Grade *)`.
- **Opacity proved, not asserted:** a probe unit doing `grade_night()->exposure` now fails with
  **"invalid use of incomplete typedef 'Grade'"**, while the accessor path compiles. That is the gate.
- **Gates:** suite **388/388**, raster hash **`4b769e2962d17153`, 282,478 px** unchanged, `make check` green.
- **The policy this establishes:** a struct becomes opaque when its fields are not part of any caller's contract. `Frame`
  is a shared pixel contract — `wu_raster` and `wu_shade` write into it by design, and hiding it would buy indirection
  and cost the thing that makes the engine fast to work on. Recorded rather than pretended: the tree is opaque where it
  pays and open where it is the interface.

### Step 0100 — a gap list that was wrong, and the half-built feature it hid
- **Audited `docs/FILM_GAPS.md` against the tree** instead of trusting it. The row for grade nodes said "LAB statistics
  match + ACES; **no LUT**". `wu_lut` exists with the whole stage: `lut_alloc`, `lut_identity`, `lut_from_curve`,
  `lut_apply`, `lut_apply_frame`, `lut_write_cube`, `lut_read_cube`, gated in `wu_tests_caption_2.c`. The doc was
  false, and the priority list built on it — "a LUT stage" as task #2 — was already satisfied.
- **But the pipeline never called it.** `grep lut tools/film_cut.c` returned nothing: the engine could grade and the
  film did not. That is a different defect from a missing module, and the more embarrassing one, because no test fails
  when a finished component is simply not wired in.
- **`film_cut --grade=<strength>`** now builds a look at startup (`lut_from_curve(1.12, 0.02, 0.95)` at size 33) and
  applies it to every frame **after AA and before the write** — grading what is actually in the frame rather than what
  the shader produced.
- **Measured on the title shot:** frame mean **34.2/31.8/43.9 → 15.9/11.0/16.5**, max channel difference **39**, and
  **100 %** of pixels changed. The plate separates from the wall; the ungraded frame sits in a milky field with the wall
  noise legible, the graded one has a rich red and a clean black. The large mean drop is the frame being mostly
  background — darkening the background is the point of a title card, not a defect.
- **Doc corrected at the source:** the LUT row now reads "done", with what is still missing from a real grade node
  (power windows, curves, lift/gamma/gain) listed beside it; the priority entry is struck through with the reason it
  was wrong. A capability table is a claim about the repository and it decays like any other comment.
- **Gates:** suite **388/388**, `make check` green. The render path is a tool, so the film itself is the evidence —
  delivered as a 9:16 cut with blur and grade.

### Step 0101 — 24 of 54 modules have no consumer, and the first two are now wired
- **The LUT defect is a class.** `tools/usage_audit.py` counts call sites for every function prototyped in a header,
  excluding the module that owns it, and separates production consumers from test-only ones. **344 public functions:
  130 called from the product, 168 only from tests, 46 never called at all.** At module level, **24 of 54 have no
  production consumer** — implemented, gated, and never shipped.
- **The first run was wrong in a way worth recording:** it did not scan `tools/`, so the film — the product — counted as
  nowhere. That made the whole of `wu_post` and `wu_y4m` look unused. A scope error in an audit reads exactly like a
  finding; the fix moved 168 tests-only down from 211 and 130 production up from 84.
- **`docs/UNUSED.md`** lists every unwired module with what it would add to a film and why it is not wired. The honest
  summary is that the engine is broad and the film uses a narrow slice.
- **`wu_cartoon` wired, since it is the most on-brand of the lot:** `boil_offset` is the hand-drawn shimmer that stops
  CG silhouettes reading as machined. `film_cut --boil=<metres>` adds it to the camera eye, frame-quantised (the film is
  on twos, and a boil that changes on a held frame fights the hold) and seeded per shot so two shots never shimmer in
  lockstep.
- **And the first amplitude was invisible, which the measurement said plainly:** at 0.02 m on this scene, the same
  frame rendered with and without boil differs in **1,425 pixels by more than 2 levels**, max 49, and the best alignment
  between the two images is **dx=0, dy=0** — a sub-pixel edge flutter, not motion. At 0.05 m the displacement is about
  three pixels at 288p and scales with resolution, which is what a boil should be.
- **Gates:** suite **388/388**, `make check` green. The film is the artifact: 9:16, 96 frames, blur + LUT grade + boil,
  every one of the three now coming from a module the film actually calls.

### Step 0102 — exporting the passes found the reason they were wrong
- **`film_cut --exr=<frame>`** writes **beauty + Z + normals** for one frame (`wu_exr`, unused until now), and
  `tools/exr_probe.c` reads the file back through the engine and reports what is in it — because a writer with no reader
  is a claim, not a fact.
- **The first export produced nothing, twice, for two different reasons.**
  - The call was pasted into one of the two render loops; the other one was running. Now a single `maybe_write_exr()`
    is called from both.
  - Then frame 60 — **even** — turned out to be a **held** frame. Held frames write without rendering, so they never
    reached the export at all. The call is in the hold path now, and the float radiance buffer is allocated before the
    loop rather than on the frame being exported.
- **Reading it back exposed a real defect.** `frame_clear` reset `zb` and `nbuf` but **not `gnrm`**, the deferred normal
  buffer the export reads. Normals were only written where geometry rasterised, so every other pixel kept the previous
  frame's normal: the probe reported **30,373 pixels with depth and 73,146 with normals** on a 110,592-pixel frame.
  Invisible in the beauty — which never reads a normal where the depth test fails — and wrong the moment it is exported.
- **The fix took three attempts, and the two failures are the interesting part.**
  - Clearing `gnrm` to the **zero vector** made the ink pass see a discontinuity at every uncovered pixel: the hull line
    went from 3 px to 52, and 4 tests failed. A zero vector is not a direction.
  - Clearing `gnrm` to `(0,0,1)` — the convention `nbuf` already uses — fixed the ink, and clearing **`alb`** to zero
    broke the ink differently: `alb` doubles as the ink mask (ink is written as albedo 0, and tests read `alb < 20`), so
    the whole background became ink and the "hull" measured 37 px where 3 were expected. `alb` and `gwp` are no longer
    touched.
- **The last piece was a boundary, not a buffer.** With `(0,0,1)` in uncovered pixels, "no geometry" is indistinguishable
  from a real front-facing surface. A compositor needs **no data**, so the mask is applied at export: write `0,0,0` where
  `zb` is at the far sentinel, leave the render's convention alone. Both consumers now get the convention they need.
- **Verified:** probe reports **30,373 pixels with depth and 30,373 with normals** (they agree), depth **5.562–8.914 m**,
  and the beauty plane written back out as a PPM shows the shot — wall, floor, black plate, red title.
- **Gates:** suite **388/388**, raster hash **`4b769e2962d17153`, 282,478 px** unchanged by any of it.

### Step 0103 — the film, declared twice, renders to the same bytes
- **The goal's own words are "assemble and edit a whole film from C, Lua (Wua) and a `.wet` applet".** The picture was
  C-only: `tools/film_cut.c` built its `WuFilm` with `film_add` calls, while `examples/film.lua`, the Wua VM and
  `wet/film.wet` described a film that nothing in the render path consumed.
- **`make host` did not build at all.** `wua/wua_tests.c` used `CHECK`, which moved to `wu_check.h` when the variadic
  macro became `check_report` — and **`make check` never built the host**, so a broken host was invisible for as long as
  it was broken. Fixed the include, converted its six two-argument `CHECK` calls to `CHECK0` (the same variadic trap as
  before), and **`lua_gate` is part of `make check`** so it cannot rot again.
- **Then the engine would not link without the test harness.** `check_report()` — an engine function — incremented
  `g_pass`/`g_fail`, which were **defined in `wu_tests.c`**. The counters moved to `wu_check.c`, next to the only code
  that touches them; `SHIP_OBJS` now excludes `wu_tests*.o` and `wu_main.o`, because a renderer that links the suite is
  shipping its own tests (and collides on the counters).
- **`make film_lua`** builds the renderer against the Wua VM, and `film_cut --lua=<script>` takes its edit from
  `film_bound()` — the `WuFilm` the script built — instead of from C. Both paths go through `wu_film`, so the renderer
  cannot tell the difference, which is what makes the comparison meaningful.
- **The two descriptions had already drifted, and the drift was invisible.** The C record reuses one `FilmShot` between
  shots, so shot 2 silently inherited shot 1's exposure; the Lua binding memsets each shot, so the script's shot 2 fell
  back to the default. Each description was internally consistent and no unit test could see the disagreement. Fixed by
  **stating** exposure in both (and adding `strength`/`dist` to the binding, which could describe every camera and no
  lighting).
- **Result: `91120e1f946d92323f0c4cf6159e4d10` from the C record and from the Lua record** — the same 96 frames, the same
  31,851,111 bytes, and the same soundtrack md5. A byte-identical film from two descriptions is the strongest available
  statement that the script really is the edit.
- **The control, without which the identical hash would prove nothing:** changing one shot's duration from 1.6 s to
  1.2 s in a copy of the script gives **86 frames, 3.600 s, md5 `9ba3908e…`** — so `--lua` is genuinely driving the
  render, not quietly falling back to C.
- **Gates:** suite **388/388**, raster hash **`4b769e2962d17153`** unchanged, `make check` = pedantic (0 warnings) +
  headers (54/54) + **lua_gate** + dupcheck (0 findings), and the host's own 17 checks pass.

### Step 0104 — the third description of the film, and the applet that agreed with it by hand
- **`wet/film.wet` runs**: `./wu3d_wet wet/film.wet` reads the applet tree back and prints the shot record —
  **3 shots, 4.00 s, 24 fps, on 1/2/1, cues 4/1/2**. The third leg of "from C, Lua (Wua) and a `.wet` applet" works.
- **But `build_record()` in `wet/wubu3d_wet.c` built the film itself**, with three `film_add` calls — a **fourth**
  description of the same edit, after the C renderer's and the script's, kept in agreement by hand. An editor that
  reports a duration the renderer does not use has no reason to exist, so the applet now **loads the script**: 
  `wu_run_file` → `film_bound()`, the same path `film_cut --lua` takes.
- **The path is a parameter** — `argv[2]`, then `$WU_FILM_SCRIPT`, then `examples/film.lua` — precisely so a gate can
  point it somewhere else and prove it is reading the file rather than a table compiled into the binary.
- **`wet_gate`** renders the applet against the real script and against a copy with one duration changed, and requires
  **4.00 s** and **3.60 s** respectively. A rebuilt record cannot pass that: it would print 4.00 s twice.
- **Two build repairs on the way:** the `wet` target never linked `wua/wua_engine.c`/`wua_bind.c` (so `wu_new`,
  `wu_run_file` and `film_bound` were undefined once the applet started using them), and its include path lacked `-Iwua`.
  It also linked `HOST_OBJS`; it now links `SHIP_OBJS`, so the applet does not carry the test harness either.
- **Gates:** suite **388/388**, raster hash unchanged, and `make check` is now **five** gates —
  pedantic (0 warnings / 63 TUs), headers (54/54), **lua_gate** (C record == Lua record, 31,851,111 bytes),
  **wet_gate** (applet tracks the script), dupcheck (0 findings).

### Step 0105 — a gate for the defect class itself: does the flag reach the pixels?
- **Three of the defects in this stretch were one shape** — a thing that existed, was correct in isolation, and was not
  connected to what ships: the LUT the film never called, the `--exr` pasted into a loop that was not running, the
  `--boil=0.02` that was wired and moved less than a pixel. Every unit test passed in all three cases, because the unit
  was right and the *connection* was missing.
- **`tools/flags_gate.sh` renders and compares bytes**: the renderer twice with no flags (must be identical),
  then `--boil`, `--grade`, `--blur` (each must differ from the baseline), then `--exr=60` (must write a file **and
  leave the picture byte-identical** — an export is a side effect, not an edit).
- **Proved the gate can fail before trusting it.** A renderer built with the boil guard sed'd to `if (0 && boil > 0.0f)`
  — parses the flag, ignores it — makes the gate report exactly
  *"boil: parsed but the picture is byte-identical — the flag is not connected"* and exit non-zero. A gate that cannot
  fail is decoration.
- **A caveat the control exposed:** the broken build also had a **different baseline** (`24610a52…` vs `91120e1f…`) purely
  from `-O2` versus `-O3 -march=native`. FMA and vectorisation reorder float arithmetic, so byte-identity is a property
  **within one build**, never across builds. Every comparison in `flags_gate` and `lua_gate` is between runs of the same
  binary, which is what those gates need and all they can honestly claim.
- **Gates:** `make check` is now **six** — pedantic, headers, lua_gate, wet_gate, **flags_gate**, dupcheck — and a full
  cold run took **400 s** on this box's one effective core (the two comparison gates render six films between them, and
  the pedantic rebuild dominates). Measured, and stated in the README, so nobody assumes `check` is a fast loop; `./wu3d`
  is the fast loop.
- **README brought back in line with the tree** while the gates ran: it still claimed **362 assertions** and
  **50 modules / 311 functions** — the numbers were from before the splits — and it did not mention a single gate. Now:
  388 assertions, 64 translation units, 54 headers, 344 public functions, largest hand-written file 477 lines, and a
  table of the six gates with what each refuses to accept. A README is a set of claims about the repository like any
  other, and this one had been decaying since the first split.

---

### Step 0106 — item 11: the rim loses its division, and the number the item was written around turns out to be the box
- **Item 11 opened on "a 149 ns/px floor with every light off"**, measured with `shadebench` in wall time. Re-running the
  same build today gave **24 ns/px** for the same configuration and **181 / 312** for the film's rig on back-to-back
  runs. A busy loop on this machine measures **cpu/wall 0.20** — the container is throttled to a fifth of a core — so
  wall-clock min-of-N samples the throttle window. The floor was the neighbours. `shadebench` now reports **process CPU
  time**, which counts only the cycles it was given.
- **`tools/shadeab.c`** (new) is the shader's `tilebench --decompose`: ten variants — the loop, two dot products, a
  sqrt, the old rim, the new rim, the engine shader at 0 / 2 lights / 2 lights + fog, plus a counters-on copy —
  **interleaved inside one process**, min of 15 **CPU** ms. Interleaving and CPU time are both required: separately,
  the same variant measured 87 ms and 154 ms (exactly one lost quota period) within one run.
- **The change, candidate 1 exactly.** `ev = vd*(1/sqrtf(vv))` then `|dot(nrm,ev)|` became
  `|dot(nrm,vd) * rim_rsqrt(vv)|`: one `_mm_rsqrt_ss` plus a Newton step, three multiplies fewer, no division, and no
  `V3` kept alive across the shader. `WU_RIM_DIVFREE` is one macro that both compiles the rim and answers
  `shade_rim_divfree()` — before, those were two separate `#if defined(__SSE__)` blocks, and the negative control
  (forcing the old pair) still had the function reporting "div-free". A question about which code is compiled must be
  answered by the same condition that compiles it.
- **The Newton step is not decoration:** the raw estimate's worst relative error is **2.53e-04**, enough to move
  8-bit levels; one step gives **1.88e-07**. Image: the bench scene still hashes **`3bca065d8f6c2fb0`** and the 540×960
  demo PPM is **byte-identical, 1,555,215 B**.
- **Measured:** shadeold **32.9 ns/px** → shade2 **30.2 ns/px** on the clean tree (32.9–34.3 → 30.2–31.6 across repeats, 0.92×), min of 15 CPU ms, one process.
  The isolated division costs **7.7–7.9 → 6.9–7.2 ns/px**; the shader gains more than the rim does because the old
  form also carried a live `V3` through the rest of the function.
- **Two instruments had to be fixed before any of those numbers meant anything.** The first A/B copy of the old shader
  was inlined into the benchmark's own loop while the engine's external function pays a call — the baseline measured
  0.5 ns/px faster on a call it never made. The baseline is now `tools/shade_old.c`, the pre-change module frozen as
  its own TU with `_old`-suffixed symbols, built by `make shadeab`. And a public `shade_rsqrt()` cost the shader
  0.5 ns/px by going out of line; the maths is a `static inline` core with the public name as its wrapper.
- **Negative control fails 4 of the 12 new checks** via `WU_RIM_DIVFREE 0`: 4096 divisions, 4096 sqrtfs, 0 rsqrts,
  divfree 0 — 396 passed, 4 failed.
- **Also corrected in passing:** `shadebench --radius=0.35` measures **31.2 ns/px against 31.4** for radius 0, not
  "double". The bench frame has no shadow map, so the soft-shadow path was never in that measurement; the PCSS
  claim item 11 carried was the same wall-clock noise. The next item (12) is the largest real term left: **fog, ~25
  ns/px, 43–45 % of a fogged pixel**, from two out-of-line `fast_exp_neg` calls.
- **Suite: 400/400** (388 + 12) on the tree as measured. The publish commit carries **409/409**: another session's
  GGX/Fresnel work landed underneath this change while it was being written, so a fresh shallow clone of the published
  `6e40ce1` builds warning-free and passes all 409. Host 17/17, `./wu3d_host examples/hello.lua` 17/17.
- **The shared-tree hazard, again, both ways.** At 21:35 a sibling's publish swept a stale copy of this change into
  *their* commit (shade.c, shade.h, wu_tests.c, the new test file — under a message about `flags_gate`); at 21:44 this
  publish fast-forwarded onto *their* GGX work. Neither was avoidable from inside one session, but the record now names
  both, and the docs' numbers are the numbers the repo actually produces.

### Step 0106 — the last monolith's missing pieces, and a number I had been repeating that was stale
- **`legacy/` was audited instead of assumed dead.** Two files, 1,088 lines, not built. Name-matching against `src/`
  proves nothing (`wubu_*` vs `wu_*`), so the check was by **concept**: fresnel, ggx, mblur, catmull, bezier had no
  counterpart; emissive, bloom, coc, dof, boids, atlas, capsule, collide, decal, frustum, dither, grain, ease, contrast
  all did. **Three real gaps: Fresnel, GGX, and Catmull-Rom/bezier.**
- **Fresnel and GGX reimplemented in `wu_brdf`** — read from the legacy file, written fresh against the module's own
  conventions (clamped cosine, `clampf`, the `PI` already in the header), not copied. Catmull-Rom is still open.
- **The gates caught three of my own errors before they shipped, which is the only reason to write them.**
  - `alpha = roughness^2` was squared **once** instead of twice, so the peak was 1/(π·roughness²) instead of
    1/(π·roughness⁴) — 1.27 where 5.09 was correct.
  - **The integral gate did not catch it.** `∫ D cos dω` is 1 for *any* alpha, because the distribution is normalised
    whatever the convention. Normalisation and convention are two different errors and need two different gates: the
    integral proves the constant, and `D(1) == 1/(π·roughness⁴)` at two roughnesses proves the mapping.
  - The Fresnel monotonicity gate swept cosine **upward** while asserting that F rises, and used `prev = 2.0` as a
    sentinel — above every possible value, so the first comparison could never succeed. The gate was wrong, not the
    function, twice.
- **Nine new assertions**, all passing: F(1)=F0 exactly, F(0)=1 exactly, F monotone in cosine; the GGX integral is
  **1.0000** at roughness 0.2 / 0.5 / 1.0; the peak is **5.09** and **81.49** at roughness 0.5 and 0.25 (analytic
  1/(π·roughness⁴)); the peak falls as roughness rises (198.94 → 2.46 → 0.32).
- **And then the number I had been quoting turned out to be stale.** The suite is **409**, not 388. `wu_tests_shade_10.c`
  — twelve checks on the rim path's `rsqrt`+Newton approximation — was in the tree, in the binary and in my own last
  push, while I kept reporting 388 from a run that predated it. The code was right; my count was a claim I had not
  re-measured.
- **`tools/test_census.py`** exists so that cannot recur silently: it builds the call graph across every `wu_tests*.c`,
  starts from the calls in `test_all()`, and fails if any defined test is unreachable. **15 defined, 15 reachable.** Its
  negative control — a file defining `wu_test_orphan` that nothing calls — reports `NOT RUN` and exits non-zero. The
  first version of the tool was itself one level too shallow: it flagged the three y4m split parts as unrun when they are
  reached through their sequencer, so the tool reported its own bug as a finding and was fixed to follow calls
  transitively.
- **Gates:** suite **409/409**, raster hash unchanged, `make check` is now **seven** — pedantic, headers, **test_census**,
  lua_gate, wet_gate, flags_gate, dupcheck.

### Step 0107 — the last two legacy gaps: curves, and a consumer for them
- **Catmull-Rom and Bezier** were the pair of capabilities `src/` genuinely lacked (the audit in step 0106 left them
  open). Both now live in `wu_math` as inline functions, in scalar **and** `V3` forms — a camera path is three at once,
  and making every caller splat component-wise is how a vector type stops earning its keep.
- **`t` is clamped**, matching `clampf` and `hold_time`: extrapolating past a segment is asking for a different segment.
- **Eight gates**, and the reason for each: passes through `p1` at t=0 and `p2` at t=1 exactly (a keyframe must be a
  position, or the curve is useless for keyframes); collinear equally spaced points interpolate **linearly** (worst
  error `0.00e+00` — the one case with an answer known by hand); **C1 across a keyframe** (velocity 1.0002 out, 0.9990
  in — this is the property that stops a camera move jerking); the clamp agrees with the endpoint exactly; Bezier ends at
  its first and last control points; symmetric handles give the midpoint; and `catmull_rom3` matches the scalar form.
- **Then it got a consumer, because a primitive with no consumer is the defect this stretch keeps finding.** `film_cut
  --spline` puts the camera on a Catmull-Rom through the neighbouring shots' cameras — `p1` is this shot's camera, so
  the path passes through every keyframe, with clamped ends because there is no shot −1 to interpolate towards.
- **Default film unchanged:** `24610a52…` with and without the new code, `b704a200…` with `--spline`. `flags_gate` now
  requires it to differ, and it does.
- **Looked at it, not just hashed it:** frame 20 (establishing) and frame 60 (the sign) both still read — floor, wall,
  plate legible, camera inside the room rather than through a wall. A spline through camera positions is exactly the
  kind of feature that produces a valid hash and an unusable shot.
- **Gates:** suite **417/417** (8 new), `test_census` 16 defined / 16 reachable, `flags_gate` PASS with four
  picture-changing flags plus the side-effect-free export.

### Step 0108 — `legacy/` retired, and "no monolithic files" made a number
- **The last two monoliths are gone from the tree.** `legacy/render2.c` (559 lines) and `legacy/sim3.c` (529) were never
  built, never included, never tested — and leaving them made the doctrine decorative: "no monoliths, except these two".
  Last commit containing them: **`2718398`**, so `git show 2718398:legacy/render2.c` still works. `docs/RETIRED.md`
  records the audit, the mapping and the four reimplementations.
- **What made it safe was the concept audit from step 0106**, not an assumption: twenty concepts checked against the
  whole of `src/`, four gaps found (fresnel, ggx, catmull, bezier) and all four reimplemented with gates in 0106/0107
  before anything was removed. The work was read as a **reference**, not carried as a dependency.
- **What was NOT verified, stated plainly in the doc:** the twenty concepts were each checked; the remaining functions
  were not compared one by one for behavioural equivalence. Accepted because nothing that ships referenced them and the
  file is one `git show` away.
- **`tools/size_gate.py` makes the rule a build failure**: any hand-written file over **600 lines** across `src/`,
  `tools/`, `wua/`, `wet/` fails `make check`, and the largest is printed whether it passes or not, so growth is visible
  before it trips. Generated data is exempt by name (`wu_font_anton.h` is a baked bitmap, not a file anyone edits).
  Negative control: a 700-line file reports `OVER: tools/zz_big.c at 700 lines (100 past the limit)` and exits 1.
- **Current shape:** largest hand-written file **`src/wuapi.c` at 532 lines**, then `wu_tests_brdf_5.c` 509,
  `wu_tests_pcf_1.c` 477, `tools/film_cut.c` 464 — 146 hand-written files, none near the limit except by design.
- **Gates:** suite **417/417**, raster hash **`4b769e2962d17153`** unchanged, dupcheck 0 findings, `make check` is now
  **eight** — pedantic, headers, **size_gate**, test_census, lua_gate, wet_gate, flags_gate, dupcheck.

### Step 0109 — dust, and two modules that were wrong in ways only a render shows
- **`wu_particles` wired** as `film_cut --dust=<cap>`: the establishing shot is an empty lit room by design, and dust is
  what an empty lit room is missing — atmosphere, not furniture. Scene pass (splatted before AA so the motes get the same
  edge treatment as geometry), stepped **once per drawn frame** so a blur's ten sub-samples do not advance it ten times.
- **The first render was byte-identical to no dust.** `ps_init` returns **zero on success**, not 1, so
  `have_dust = ps_init(...)` was never true. That is the same trap as `frame_alloc` returning 1 on success in the same
  tree — two conventions, and the caller pays for both. This is exactly the failure `flags_gate` exists to catch, and it
  caught it in the next step rather than never.
- **The second render was a single white ball.** Every particle spawns at `ps->e.origin`, so 1,200 motes were born in
  one cubic millimetre, at 0.6–1.7 **metres** across (`rad = size * f / z`). Two separate faults: no spawn volume, and
  a size unit I had guessed wrong by three orders of magnitude.
- **`wu_particles` gained a spawn volume** — `Emitter.spawn_half`, a box around the origin, zero by default so the fire
  and smoke gates are untouched. A point emitter cannot make room dust; that is a missing feature, not a tuning
  problem, and it is now **gated**: zero half-extents keep every particle exactly at the origin (**20 of 20**), and a
  non-zero box scatters them inside it (**20 inside, 19 of 20 differ from the first**).
- **Looked at every stage**: single white ball → confirm-and-fix → fine motes across the wall and air. A number can pass
  while the image is wrong, and here two numbers passed while the image was a moon.
- **Gates:** suite **421/421** (4 new), raster hash **`4b769e2962d17153`** unchanged, `flags_gate` now requires
  **five** picture-changing flags (boil, grade, blur, spline, dust) plus the side-effect-free export.

### Step 0110 — "shadows are diamonds" was not the shadows, it was the floor's near edge
- **Reported from the picture, not the suite.** The lit region on the floor was a parallelogram — a diamond — and the
  obvious suspect is the shadow map.
- **Ruled out by experiment, in this order:** render with `shadow_build` disabled (`if (0)`) — the diamond **survived**,
  so it was not the shadow map. Render with the floor quad disabled — the diamond **vanished**, so it was the floor.
- **Then measured instead of guessed.** `--exr=80` plus a pixel probe over the exported passes showed `z = inf`,
  `n = (0,0,0)` from y≈180 downward: **there was no geometry there at all.** The dark foreground was clear colour, and
  the "diamond" was the floor's own near edge.
- **Cause:** the floor was one quad beginning **0.6 m in front of the eye** (`fz0 = cam[2] - 0.6f`). The camera sees
  floor from ~0.2 m in front of its feet, so the bottom of every shot was empty. A single quad cannot be extended: the
  comment above that code says why — `wu_tex` rejects any triangle crossing the eye plane, which is what once collapsed
  shot 3's floor to a sliver.
- **Fix:** the floor is a strip of quads at **geometrically spaced depths** — 8 cm, 16, 32, … 40 m — so it reaches the
  bottom pixels while no corner ever sits behind the eye. Ten draw calls instead of one.
- **Verified by looking**: frame 80 is now a room — floor continuous to the bottom of frame, wall, two boxes, shadows
  falling to the left of them as soft dark patches.
- **The instrument paid for itself immediately.** `--exr` and the pixel probe were built two steps ago to prove an
  export was honest; the first thing they did in anger was find a missing floor by reporting `z = inf`.
- **Gates:** suite **421/421**, `lua_gate` PASS (C record == Lua record), `flags_gate` PASS with five connected flags.
- **Rendered at 768×576** (96 frames, 4.000 s, blur + LUT grade + 1600 dust motes, 220,818 B) and looked at it: the floor
  is continuous and the boxes are grounded with their shadows reading as shadows. Two cosmetic faults remain and are
  **not** fixed here, because both are set dressing rather than defects: the floor blows out toward the camera (a key
  light close enough to be inverse-square bright at the near edge), and above the 2.8 m wall there is nothing, so the
  dust motes visible against that void read as *stars* — a ceiling or a backdrop would fix the reading, and dimming the
  motes would only hide it.

### Step 0111 — dust was a light source; three separate faults, each measured
- **`--key=<gain>`** added and gated: the near floor measured a mean of **233/255 with 42% of pixels above 240**. A
  distance sweep refuted my own explanation in the previous step's comment — key "distance" 14 m → 30 m moved that floor
  from **205 to 197**, because `rig_three_point` puts the light at y=0.9 and the near floor is roughly that far away
  however far the *parameter* says. **Gain** is the lever: 0.78 took the floor to **199** with **1%** above 240.
- **A ceiling**, because without one the region above the 2.8 m wall is clear colour and the dust in front of it read as
  **stars**. Same geometric strip as the floor, mirrored, normal down.
- **Dust was unlit.** `ps_splat` painted a fixed ramp colour, so a mote 10 m from the key was exactly as bright as one
  beside it — the definition of a light source, not a scatterer. Added `ps_lit()`: the frame's own `lights[]`/`lint[]`,
  so a mote is lit by the very light that lights the floor under it.
- **The first lit version changed nothing**, because `lint` is pre-multiplied by the rig to normalise the falloff at the
  *subject* — using its magnitude clamped every mote to full brightness (313 bright pixels vs 337 unlit). Relative
  distance is what the eye needs: `1/(1+(d/2.5 m)²)`.
- **Lowering the ramp made them black specks**, which is worse: alpha-over lets a sprite *subtract* the floor. Scattering
  adds light and never removes it, so `ParticleSystem.additive` now exists — a mote over the bright floor barely changes
  it, the same mote against the dark ceiling is the only light there. Rendered and looked: motes are faint specks in the
  dark and invisible over the floor, which is what dust is.
- **Gates:** suite **430/430**, including the pair that proves the blend: *alpha-over CAN darken the pixel → min 13* and
  *additive never darkens → the sprite only ever adds light*. `flags_gate` now requires **six** picture-changing flags.
- **Still open, and written down rather than smoothed over:** the ceiling is **unlit** (black lid) because there is no
  bounce light — a bright floor in a room would light it. And the wall is a flat card, not a room corner.

### Step 0112 — the spots were acne, and the wall was a card
- **Reported from a 4x crop of a box face**: a regular lattice of dark spots. Not a shadow. Rendering the same crop with
  `shadow_build` disabled showed a perfectly clean face — so the shadow map was shading a lit surface.
- **Cause: acne.** `f->shadow.bias` is measured along the LIGHT's axis, so it is the right size only for a surface facing
  the light. On a face near edge-on to the key, depth changes across one shadow texel by `texel_world · tan(angle)`, and
  no constant covers that — each texel shadowed itself. The shader's own comment already described the symptom
  ("screen-door dither") without fixing it at the source.
- **Fix: a normal-offset bias.** `shadow_at_n()` pushes the receiver `1.5 · texel_world` along its own normal before
  sampling, so the sample lands on the surface whose depth was stored. `shadow_at()` stays as a zero-offset wrapper, so
  every earlier caller keeps its exact result; `shadow_at_n_taps()` carries one offset implementation.
- **A gate caught the change, correctly.** *"interior px with an unchanged term shade identically"* failed with 832 pixels
  off by up to 13 — because the test captured the term with the OLD sampler while the shader had moved to the new one,
  i.e. it was comparing two different functions. The capture was pointed at the shader's own sampler; the assertion was
  not loosened.
- **The acne was hiding a second fault.** With the lattice gone the dust read as bright **plus signs**: a mote covering
  0.03 of a pixel was painted at full strength and FXAA smeared each one into a cross. `ps_splat` now weights a sprite
  by its coverage (`rad²` below one pixel), so a sub-pixel mote is faint rather than hard.
- **The wall was a card.** One tilted quad whose bottom edge stopped under the floor and whose ends stopped in mid-air —
  the set read as a stage flat with void behind it. Replaced by a **room**: four walls, floor and lid, fixed in world
  space (x ±6, z −6…+3.6, y 0…3.0), so the shots move the camera through a room instead of past a billboard.
- **A bounce light** in the rig's free fourth slot (dim, warm, 0.35 m up, floor-tinted) is the one-bounce approximation
  that a point key cannot give: without it the ceiling measured a mean of 15/255 and read as a black lid.
- **Gates:** `pedantic` clean **65 TUs**, header_check 54/54, size_gate PASS (28 lines under), lua_gate PASS, wet_gate
  PASS, `flags_gate` PASS with **six** connected flags and a new baseline `283d292b242843e00aacefa790403c8e`,
  dupcheck 0, suite **430/430**.

### Step 0113 — the "corner seam" was not a seam, and the ceiling is a lever
- **I reported a bright vertical strip at the right corner and was wrong about it.** A pixel dump across the frame edge
  showed a 1-px step from (13,14,38) to (145,110,145) running the full height — which I read as two walls disagreeing.
  It is the **ceiling/wall junction** seen near the vanishing point, where a horizontal world edge projects almost
  vertically. The dark side was the unlit ceiling, i.e. the fault already on the list, not a new one. Written down because
  the wrong reading would have sent the next hour into the wall code.
- **`--bounce=<gain>`, swept instead of guessed.** 384×288 renders a whole 96-frame film in **2.5 s**, so a four-point sweep
  costs less than one 768×576 frame. Ceiling (top 12%) against bounce: **0.55 → 27.1**, 1.6 → 31.9, 3.0 → 38.8, 5.0 → 49.3,
  **8.0 → 65.8**, 14.0 → 99.4 — while the floor (bottom 25%) moved only **176.8 → 185.5** across the entire range. So the
  bounce is a lever on the ceiling and *not* on exposure; 8.0 puts the ceiling at **36% of the floor**, and 14.0 starts
  flattening the room (ceiling 99 vs wall 88 means the contrast that defines the space is gone).
- **Default is 8.0**, gated by `flags_gate` as the **seventh** picture-changing flag.
- **A defect found while trying to measure the geometry:** `--exr=` still writes 537- and 619-byte files. The probe was
  abandoned rather than trusted, and the geometry question was answered from rendered pixels instead. Recorded in
  `docs/DEFECTS.md`.

### Step 0114 — film_cut split, and the split is proved by a hash
- `tools/film_cut.c` reached **587 lines** against the 600 limit: timeline, set construction, lighting, post and encoding
  all in one `main`. Three steps of picture work had added 110 lines, which is how a monolith happens — not by design but
  by one more feature at a time.
- Extracted the **set** into `tools/film_sets.{c,h}` behind an **opaque `FilmSets` handle**: albedo pixels, the sign's
  512×256 buffer, the box mesh, and `film_build_set()` — floor strips, room walls, ceiling, sign board, mesh boxes and
  their shadow map. `film_cut.c` is **459 lines**; `film_sets.c` is **172**.
- **The witness is a hash, not an opinion:** the 384×288 film rendered before the split and after it is the same bytes,
  **`60beb55c9bf959f413d9bfe307024291`**. A refactor that changes no pixels is the only kind that can be landed without
  re-judging the picture.
- Two things the compiler caught that a "clean" extraction would have got wrong: the shot type is **`FilmShot`** (from
  `wu_film.h`), not the `Shot` I assumed; and `draw_mesh_deferred` takes a **non-const `Mesh *`**, so the handle is
  non-const — the protection is that the struct is **opaque**, not a `const` that would be cast away three lines in.
- **One thing I broke and noticed:** the extraction regex that removed the old declarations swallowed `glow_gain[3]` and
  the `lin` accumulation buffer with them. The compiler reported both as undeclared at their use sites, which is the
  argument for extracting by anchor plus a build, rather than by line numbers and a hope.

### Step 0115 — retraction: the EXR exporter was never broken
- The previous step recorded "EXR export writes an empty image", based on `/tmp/wu_rgb.exr` at **537 B**. It is wrong.
  `--exr=80` writes `renders/film_frame080.exr`, **1,550,980 B**, `rc 0`, **110,586 / 110,592 px covered**. The small file
  is a **test fixture**: `wu_tests_cloth_3.c:388` writes `/tmp/wu_rgb.exr` at its own tiny size and reads it back to check
  the round trip. Two different files, one name-shaped assumption.
- The entry is **retracted in `docs/DEFECTS.md` rather than deleted**, because a fabricated defect costs the next session a
  day and a deleted one costs nobody anything to repeat.
- `cache/scratch/pxprobe.c` was always fine; it was pointed at the fixture.

---

### Step 0116 — fog: the premise indicted a call that was already inlined
- **Item 12 said** "both exponentials are out-of-line calls, ~72 cycles of call-and-load chain". It is not what the
  compiler emitted: `objdump -dr build/wu_shade.o` shows `shade_pixel` calling `shadow_at_taps`, `expf` and **`fmaxf`**.
  `fast_exp_neg` was **already inlined**; the `expf` is only reachable from the inlined lazy initialiser, and the
  `fmaxf(0.0f, wp.y)` is a **libm PLT call per pixel** for a max against zero.
- **`tools/fogab.c` (new)** decomposes the fog block into nine variants interleaved in one process (min of 15 CPU ms,
  518,400 px): libm `fmaxf` **2.9 ns/px** over the identical select, the public entry **1.5–1.6 ns/px** per call over
  the inline core, the ready-flag check **0.1** (noise).
- **The change:** `exp_neg_core()` as a `static inline`, `fast_exp_neg()` its lazy-init wrapper; one ready check per
  fogged pixel; the select instead of `fmaxf`; and `exp_lut_init()` marked **`noinline, cold`** — the larger half,
  because inlined it put a 257-iteration `expf` loop inside the shader's body (**−4 ns/px** on a fogged pixel).
- **Measured, same tool source linked against both engines, 3 interleaved rounds:** fogged pixel **54.5–55.7 →
  47.8–48.1 ns/px (−6.8 ns/px, −13 %)**; the fog term `shade2fog − shade2` **22.8 → 14.7 ns/px (−36 %)**. Unfogged
  pixels are **+0.9 ns/px** slower (fog-block register pressure) — reported, not buried; the film fogs every shot.
- **Image, three instruments:** bench scene `3bca065d8f6c2fb0` (518,400 px), demo PPM byte-identical
  (`1,555,215 B`, sha256 `2128172919…0a2b2c`) to published `fa0e8d0`, and a `WU_FOG_INLINE=0` build of the same tree
  renders the same bytes.
- **Suite 430 → 437**; negative control `make fogctl` fails **exactly 3** of the 7 new checks (434/3).
- **Instrument defect fixed:** `shadeab`'s output hash accumulated across repetitions, so it printed one "image
  hash" for `--reps=15` and another for `--reps=21`; the stored fogged hash from item 11 (`636bcf…`) is therefore not
  comparable, and item 12's gate quotes the stack of timing numbers instead. A second trap: comparing a 12-variant
  `shadeab` against the published 10-variant one made the unfogged pixel look 5 % slower; relinked against the same
  tool source the cost is +0.9 ns/px. An A/B must differ in one thing.

### Step 0116 — the ABI was `static`, in a file nothing built
- `src/wuapi.c` (532 lines) held the plain-C ABI, the Wua table, `main()` and two tests. Splitting it exposed two faults
  that line counts never would:
  - **Every ABI function was `static`.** The file's own header advertises the `.NET` P/Invoke surface, and a static
    function cannot be P/Invoked at all. The contract shipped as documentation. They are exported now and declared in
    `src/wuapi.h` with the struct **opaque** (`IntPtr` in, ints and floats out).
  - **Nothing built the file.** Not in `Makefile`, not in `scripts/`, no target anywhere. Exported symbols with no
    consumer rot the first time a signature changes. There is now a `host` target and a **`host_gate`**: it builds the
    binary and runs the Wua script path end to end — **17 checks**, PASS.
- The tests moved to `src/wuapi_host.c` and immediately refused to compile, **correctly**: they read `e->scene`,
  `e->lights` and `e->fogd` straight out of the context struct. That coupling is *why* the file could not be split. The
  ABI grew two honest queries — `wu_update()`, `wu_light_count()`, `wu_fog()`, `wu_node()` — and the tests now ask the
  same questions a host would.
- **`CHECK` itself was the bug, and it cost seven builds.** ISO C forbids an empty `__VA_ARGS__`, so `CHECK(cond, "msg")`
  was a compile error and every caller had to remember `CHECK0`. The fix is one character of insight, not a reminder:
  prefix the format with `""` (`check_report(..., "" __VA_ARGS__)`), which makes the empty case the empty string literal —
  valid ISO C11, no GNU `, ##__VA_ARGS__`. `CHECK0` stays as an alias for the 48 existing sites; no new one should use it.
- **Suite number verified, not trusted:** the suite reports **437 passed** and there are exactly **437** `CHECK`/`CHECK0`
  call sites across `src/wu_tests*.c` and `src/wu_main.c`. The 430 I had been quoting came from a stale binary; a count
  is only a fact if it is counted.
- `film_cut.c` stayed at **459**, `wuapi.c` **532 → 422**, `wuapi_host.c` **120**, `wuapi.h` **62**.

### Step 0117 — the duplicate host, and a gate with a directory-shaped hole
- **`dupcheck` scanned only `src/`**, so when I widened it to every `.c`/`.h` in `src/` **and `wua/`** it went from
  **0 findings to 47**. That is what a gate looks like when it has been certifying a subtree: nothing was new, the tool
  had simply never opened half the tree.
- The 47 were mostly one fact: **two complete host implementations.** `wua/` (engine ABI, bindings, script runner, main,
  tests — built by `make host`, exercised by `lua_gate`/`wet_gate`) and `src/wuapi.c` + `wuapi_host.c` (the same ABI, the
  same 17 tests, **byte-identical test bodies** at 3902 and 3675 bytes). Twelve ABI functions were defined twice.
- **I had been improving the copy.** Steps 0116's "ABI was static / nothing builds it" work was done on `src/wuapi.c`,
  the duplicate. `make host` already built `wua/`, and it already ran the same 17 checks. I had also **overridden the
  live `host` target** with mine, which GNU make warned about and I read past.
- Consolidated: deleted **609 lines** (`src/wuapi.c`, `src/wuapi_host.c`, `src/wuapi.h`) and removed my duplicate target.
  The `host` target builds `wua/` again; `host_gate` runs it (17 passed). Revert path is `a7d70fa`.
- Two findings survive by design and are now **documented in `dupcheck.allow`**: `l_x`/`l_y` and `l_rot`/`l_scale` are rungs
  of one binding table, not shared logic. `main` is handled by an explicit rule that **prints** "separate binaries, not
  compared" rather than skipping it silently — a gate that quietly ignores a name cannot be audited.
- Also fixed this step: **`header_check` globbed `wu_*.h`** and so never opened `wuapi.h`; it reported 54 headers while 55
  existed. It now checks **every** `src/*.h`, and the negative control (a header using `M4` without including it) makes it
  fail with the missing include named.

### Step 0118 — a gate audit, because two of them had been certifying a subtree
- The previous step found `dupcheck` and `header_check` cleaning only part of the tree. That is a property of the
  *tool*, not of one gate, so every gate was audited for what it opens: **`docs/GATES.md`** now carries the table — gate,
  files read, counts, and whether it has been shown able to fail.
- **`pedantic` was checking 72 of 99 units.** `tools/` — 21 hand-written C files, including the film host and the set
  builder, the two files edited most often in this project — had never been warning-checked. The fix cost nothing: all 27
  missed units were already clean, which is exactly why nobody noticed they were missing.
- **Negative controls, run rather than asserted**, for the four gates that had never been proven able to fail:
  - `pedantic`: a GNU braced-group in `tools/film_sets.c` → `FAIL`, `tools/film_sets.c:175:38: ISO C forbids braced-groups`.
  - `header_check`: a header using `M4` without the include → `FAIL`, "needs #include".
  - `size_gate`: `film_sets.c` padded to 872 lines → `FAIL`, "272 past the limit".
  - `test_census`: an orphan `wu_test_zz_orphan` → `FAIL`, "NOT RUN".
  Each was reverted and the gate re-run green, because a control that leaves the tree broken is a second bug.
- **`host_gate`, `lua_gate` and `wet_gate` are recorded as "proven earlier", not "proven here."** They have failed for real
  reasons in this project, but not from an injected fault in this pass — and a table that blurs those two is the same
  mistake as a gate with a hole in it.

### Step 0119 — the ABI had no shared library to bind to
- The docs advertise `[DllImport("wu3d")]`, and **no such file existed**. The ABI lived inside the `wu3d_host`
  executable: a static link resolves symbols the linker can see, but a P/Invoke call resolves them from the dynamic symbol
  table of a *file*, which is a different question about the same code.
- `libwu3d.so` now builds from a **PIC object tree** (`build_pic/`): the same sources, one flag apart, never hand-written
  twice. Two obstacles, both real: the engine's existing objects are not position-independent, and **Wua's prebuilt objects
  are not either** (`R_X86_64_PC32 against stdout`), so those nine sources are recompiled PIC as well rather than dropping
  scripting from the library to dodge a linker error.
- **`abi_gate` binds the way .NET binds**: `dlopen` the file, `dlsym` the name, call it. `dlsym` returns `void *` and the
  universal tutorial cast to a function pointer is an extension; `memcpy` into a correctly typed variable is the standard's
  answer and keeps the probe clean under `-pedantic`. It calls `wu_new`, `wu_prim`, `wu_free` and gets `prim 1`.
- **428 exported symbols → 15.** Without a version script the library exported every internal function in the engine, which
  makes the ABI "whatever is visible": a binding could have been written against `wu_shade_internal` and broken on any
  refactor. `tools/libwu3d.map` lists the 14 documented functions and localises everything else — verified with
  `nm -D`, and `abi_gate` still resolves them by name afterwards, which is what proves the list is complete rather than
  merely short.
- The test objects are excluded from the library (`PIC_SRC` filters `wu_tests*.c`): a shipped library should not contain
  the suite.

### Step 0120 — wu_brdf was complete, gated, and called by nothing
- `usage_audit` had **no module rollup**, so two steps ago I invented "44 unconsumed modules" by counting module names that
  appeared in a per-function list. The rollup is now computed: **16 of 50 modules have no production call site.** (The old
  doc's "24" was also eyeballed; 16 is the figure the tree supports.)
- Picked the module whose absence is visible: **`wu_brdf`**. The shader had no specular term at all — Lambert plus a
  distance falloff — which is why every surface in the film reads as paper. `brdf_ggx_d` and `brdf_fresnel` were sitting
  there, normalised and gated, unused.
- Wired as `f.spec_gain` / `f.spec_rough`, **0 by default**. With the term off the film is **byte-identical**
  (`60beb55c9bf959f413d9bfe307024291`), which is the only way to add a lighting path to a project that has baseline
  hashes worth keeping.
- **The first version washed the frame out**: mean luma 116.6 → **139.3**, p99 215 → 243, and no recognisable highlight.
  Not too much gain — a **missing geometry term**. F → 1 at grazing angles and nothing bounded the lobe, so it added light
  everywhere. Adding Smith-GGX `G` (computed from `ndl` and `ndotv`) dropped it to **118.5**: bounded, energy-sane, and
  **invisible** — because a point light subtends almost no solid angle at roughness 0.35.
- Swept it to find where the term actually shows: roughness **0.25** with gain **2.0** gives max 254, **541 pixels over
  250** — a distinct GGX hotspot on the floor where the key reflects. Roughness 0.12 gives *less* (max 248, 0 px over 250)
  because a sharper lobe misses every sample. So the implementation is sound and the scene's lighting is what makes it
  hard to see; the honest report is "correct and nearly invisible at the shipped gain".
- `--spec=` and `--rough=` are the 8th connected flags (`flags_gate` now proves both change the picture).

### Step 0121 — the dead-module list became a gate, in both directions
- `usage_audit` now computes the truth: **353 public functions — 142 production, 167 tests-only, 44 never called — and 15
  of 50 modules with no production consumer.** `docs/UNUSED.md` was rewritten around those numbers with a reason per
  module; its old "24 of 54" and "46 never called" were eyeballed and are retracted in the file itself.
- A cleanup list decays, so the list is now a **gate**: `docs/dead_modules.baseline` plus `tools/dead_modules.py`. It fails
  when the dead set **grows** (new dead code) *and* when it **shrinks** (a baseline line whose module now has a caller).
  The second direction is the one people skip, and it is the one that matters: an exemption nobody removes tells the next
  agent that a live module is dormant.
- **Both directions proven by deliberate fault**, not asserted:
  - added `src/wu_probe.{c,h}` with no callers → `FAIL — 1 module(s) newly dead: wu_probe`
  - added `wu_shade` (which runs on every pixel) to the baseline → `FAIL — baseline lists module(s) that now have a
    production consumer: wu_shade`
- Eleven gates green, `dead_modules` among them.

### Step 0122 — the floor was clipping, and nothing set the exposure
- Measured the delivered frame at default settings: floor mean **210.1 with 6.8% of pixels above 240** — clipped highlights
  across the brightest surface in the shot. `PostParams.exposure` has always been honoured by `post_process` and **no code
  in the tree ever set it**; there was no dial, so the clipped floor was not a wrong value, it was an unexposed one.
- Added `--exp=` (and the missing setter). Swept it at 384: **1.0 → floor 210.1 / 6.8% clipped; 0.85 → 197.5 / 0.0%;
  0.7 → 182.5 / 0.0%** but the ceiling fell to 47.1. Chose **0.85** — the first value with no clipping at all.
- Trimming exposure costs ceiling, so the bounce went 20 → **26** and bought it back: **floor 197.5 (0.0% clipped),
  ceiling 67.4 — 34% of floor**, against 30% *with* clipping before. Both measured axes improve at once, which is the only
  reason to accept a default change: a fix that trades one defect for another is a preference, not a fix.
- Nine connected flags (`exp` joins `spec`), and `flags_gate` proves the new one changes the picture.
- **Caught a mislabelled artifact before shipping it.** `film_lua` compiles at the default `WU_FILM_W 384`, so re-rendering
  "the 768 film" with it produced a 384×288 file under the name `renders/film_room_768.mp4` — and it overwrote the real
  one, which is untracked. `ffprobe` said `width=384`, which is the only reason it did not go out. Rebuilt with
  `-DWU_FILM_W=768 -DWU_FILM_H=576`, re-rendered, and **the band measurements are identical at 768** (floor 197.5, 0.0%
  clipped, ceiling 67.4, 34%) — the render is analytic, so resolution changes sampling density and not light. That also
  closes a hypothesis open since the bounce sweep: the numbers chosen at 384 do hold at 768.
- Artifact: `renders/film_room_768.mp4`, **768×576, 96 frames, 4.000 s, 132,095 B**; frame 80 as PNG.
- Corrected a claim I made in the previous step: **`wu_depth` does not contain planar reflection.** Its API is reversed-Z,
  depth resolution, cube-map UVs and POM. The UNUSED.md row said "planar reflection" because I carried it over from the old
  file instead of reading the header — the same class of error as the EXR retraction, caught this time before it became a plan.

### Step 0123 — wu_mesh split four ways, and a publish bug the split exposed
- `wu_mesh.c` was 461 lines holding four unrelated jobs: topology, OBJ I/O, QEM simplification, six primitives. Split into
  **wu_mesh.c 96 / wu_mesh_io.c 99 / wu_mesh_op.c 161 / wu_mesh_prim.c 150**, declarations staying in `wu_mesh.h` (the
  module's contract, ~50 lines — not a god header) so the 16 files calling `mk_box` did not need touching.
- **The first cut would not compile, and the reason was the point of the exercise**: `mesh_simplify` depended on `SVtx`,
  `quadric_plane`, `quadric_error` and `tri_quadric`, file-`static` in the middle of the core. The solver was never
  self-contained; it only looked that way from inside one file. The QEM helpers moved with it, and the compiler named the
  dependency immediately once the boundary was real.
- **Pixel-identity proven against the published unsplit tree**: `e5cc90abf58c8863e86b6a15deb01a55` both sides. Getting
  there took two false alarms, both mine — comparing against a binary built *before* the exposure default changed, then
  against a clone that would not link because of stray root-level probe files. A refactor A/B is only worth the claim if
  the two sides differ in exactly one thing.
- **Publish bug found by the failure**: `wuBu3D-publish.sh` says "mirror, don't merge" and then deletes files **by name**
  from a hand-maintained list. `src/wuapi.c` and `wuapi_host.c`, deleted in `a84cf65`, were still in the repo and still
  being compiled by anyone who built from it. Replaced with a general mirror: any `src/*.c|h` or `tools/*` file absent
  from the box is removed, and the removal is printed.

### Step 0124 — the last two monoliths are pyramids, and only part of one comes apart
- `wu_tests_brdf_5.c` (509 lines) is **not** a list of checks: it is one 441-line function nested **five
  `if (frame_alloc(...))` levels deep** — `f` (48×32) → `prev`+`out` (48×32) → `g` (64×64) → `lf` (64×64) → `tx`
  (320×180). Cutting it is a rewrite per level, not a move.
- **Two cuts are real and were taken**: the caption-text level (65 lines, declares its own `white`/`black`/`Frame tx`)
  and the shot-record level (68 lines, no frame at all) are now `wu_tests_text_19` and `wu_tests_cut_20`. Neither reads a
  variable from an outer level — that is the test for whether an extraction is a move or a rewrite. 509 → **394**.
- Three failed attempts, each instructive and each caught by the compiler rather than by review:
  1. slicing at lines that looked like 20-space block starts **split a scope open** (`expected declaration or statement`);
  2. extracting the text block alone left `white`/`black`/`tx` behind — the level's *declarations* live above its `if`;
  3. the shot-record cut that produced **balanced braces on both sides was still wrong** — `}` at 442 closes a level
     inside the block, and taking 441 instead left `brdf_5` releasing `prev`/`out` outside the `if` that allocated them.
     **Balanced is not the same as scoped.**
- Suite still **437 passed** and `test_census` now reports **25 of 25** functions reachable — the split moved code without
  losing a check.
- The rest of the pyramid stays and is recorded as such: splitting it means giving each of the three inner levels its own
  frame lifecycle, which is real work rather than a line-count exercise.

### Step 0125 — the pyramid came apart, and a leak that no local check could see
- With braces counted on **code only** (comments and string literals stripped), the "monolith" turn out to be three
  self-contained scopes inside the screen-space block. All three are now their own units: **depth (66), lens flare +
  caustics (31), sRGB transfer (45)** — `wu_tests_{depth_21,flare_22,colour_23}`. `wu_tests_brdf_5.c`: **509 → 253 lines**.
- The earlier attempts failed because `CHECK` format strings contain braces: `"post: {...}"` moved the naive counter, so
  every boundary computed from it was wrong. The lesson is mechanical — **count braces in code, never in text.**
- **I introduced a leak and the suite caught it a file away.** The flare slice ended one line before `frame_release(&lf)`,
  so each run leaked a 64×64 frame with its deferred buffers; the symptom was an unrelated `glow` check in
  `wu_tests_ramp_6` failing with `hotv`/`coldv` both exactly right (2.00 / 0.00) — the numbers in the message pointed at
  the wrong half of the condition. Bisecting the three new calls found it in two runs.
- **New gate `alloc_check`**: every `frame_alloc(&x)` must have a `frame_release(&x)` in the same function. It found
  **four more real leaks immediately** — `tools/{fogab,grad16,shadeab,shadebench}` each allocated a frame and returned
  without releasing it. All four fixed rather than allowlisted: a gate that ignores `main()` is the same hole this session
  has been closing. Now: **451 functions, zero unmatched allocations.**
- `tools/grad16.c` had **no Makefile target** — a diagnostic nobody could build, in the one directory the module gates do
  not scan. Target added; it reproduces the 16-bit measurement (65 → **11,710** unique red levels, ×180).

### Step 0126 — pcf_1 split four ways, and a header instead of a copy
- `wu_tests_pcf_1.c` (483 lines) held **eleven independent `{ int w, h; Frame f; if (frame_alloc(...)) }` scopes** in one
  function. Split into four: **pcf_1 159** (shadow_at + the PCF ladder), **shadowmap_24 123**, **sss_25 154**, **dof_26 83**.
  Every slice verified balanced **in code-only terms** before being written — the method from step 0125, applied rather
  than re-learned.
- The first build failed on exactly the thing that bit me last time: `tv_at` was a file-static **above** the moved scope.
  Rather than copy it, it is now `static inline` in **`src/wu_tests_tex.h`** — one definition, no exported symbol, no
  collision, and two units that genuinely share a measurement helper say so out loud.
- Suite **443 passed** on a clean build, `alloc_check` **454 functions**, `test_census` 27 units all reachable.
- **Correction to what I reported at the time.** I quoted *437* for several steps, including "the total is the same 437 as
  before the file was ever touched". That was wrong: at the split the build **failed** (`tv_at` was a file-static left
  behind), and `./wu3d` went on printing the **previous binary's** result. The script I used — `make ... ; ./wu3d` — cannot
  tell "build failed" from "build did nothing", so a failed build silently substituted the old suite's count.
  `rm -rf build && make` reports **443 passed, 0 failed**, with `test_census` green and **no duplicated assertion
  messages** anywhere in `src/wu_tests*.c`, so nothing is running twice. **443 is the true figure; 437 was a stale binary.**
  The rule from here: after any build failure, force a full rebuild before quoting a test count.
- Largest file in the tree is now **159 lines** (`wu_tests_pcf_1.c`) except for the tool hosts; every hand-written engine
  module is under 200 and every test unit under 160.

### Step 0127 — an include gate that proves its findings, and only where the proof holds
- Wrote `include_check` as a heuristic first: *does this file mention any function the header declares?* It produced **41
  findings, several of them wrong** — `wu_tests.h` supplies the CHECK macro, `wu_mesh.h` supplies the `Mesh` type, and a
  file can use a header's types without calling one of its functions. **A gate with false positives is worse than none**,
  because it teaches people to skim output.
- Second version **proves** each finding: copy the TU, delete the include, compile syntax-only. 57 survived that test.
- Removing them broke two builds immediately: `wua/wua_bind.c` needs `wu_film.h` and `tools/film_cut.c` needs the `Wu`
  type — both only on the **`-DWU_HAVE_WUA`** path, which `-fsyntax-only` with default flags never exercises. 55 of the 57
  findings were in `wua/` and `tools/`; **2 were in `src/`**, and those two were real.
- So the gate is scoped to `src/` and says why in its header: *the engine modules build under one flag set, so a removal
  proven there is proven.* It now reports **PASS (54 includes, none removable)**. The 55 host findings are recorded here
  as a known limitation rather than a to-do list nobody will read.
- Removed the two real ones (`wu_tests_curve_11.c`, `wu_tests_pcf_1.c`); `wu3d` 437 passed, `host` and `film_lua` build,
  `flags_gate` green.

### Step 0128 — opaque structs: the rule was already right, the gate was not
- Measured the tree instead of converting it: **11 heap-constructed types, all opaque; 50 value types open by design.**
  The doctrine's "use opaque structs" is already the tree's shape — `WuCut`, `WuFilm`, `WuRig`, `WuSheet`, `WuMix`,
  `WuDelay`, `WuVerb`, `Grade`, `FilmSets` and the ABI's `Wu` are all handles; `Frame`/`V3`/`Cam` are values that callers
  index in the hot loop.
- **The access count is not a usable measurement.** `Cloth`'s fields are named `x`, `y`, `z`, so counting field reads
  reports **405 accesses in 50 files**, most of which have never heard of cloth; `ParticleSystem` scored 213 the same way.
  That is the third measurement this project has caught lying, after `dupcheck`'s missing directory and the module count.
- So the gate checks what a header can prove: **a type with a constructor must not expose its fields**
  (`tools/opaque_check.py`). **`Scene` is exempt and the exemption is printed every run** — `{ Node *root; int count; }`
  behind 79 structural call sites, with `Node` already public, so accessors would be churn for nothing. The reason lives in
  the header next to the type.
- **The gate failed its own control twice before it worked**, and both failures are the useful part:
  1. adding `Frame *frame_create_probe(...)` **passed**, because detection keyed on the `_new` suffix;
  2. with any-pointer-return detection it **still passed**, because the typedef regex matched `typedef struct { … } Name;`
     and missed `typedef struct Tag { … } Name;`, which is exactly how `Frame` is declared.
  Only after both were fixed did it fail correctly (`Frame: has a constructor and 26 fields exposed`), and pass on revert.
  `docs/OPAQUE.md` records the rule, the measurement, the exemption and both controls.

### Step 0129 — three reference shorts, measured; a caption track; and a vertical framing that does not work yet
- The user supplied three shorts. Watched them as frames, not captions: **`docs/REF_SHORTS.md`** has canvas, fps,
  duration, frame count, caption style and palette for each, plus the four things they share (9:16 composition, a cut
  every 1.5–3 s, word-timed captions that cross cuts, emissive signage).
- **The format's defining feature was missing from the engine**: `FilmShot` had no text field and `WuFilm` had no caption
  track, so a sentence running across a cut — which all three references do — was inexpressible. Added
  `film_caption(fl, text, t0, dur)` / `film_caption_at(fl, t, &alpha)` with its own 256-cue array (a 3-shot film needs 40
  cues; tying cues to shots would allocate shot slots nobody uses). Overlap is allowed and the last matching cue wins.
- Host draws it through `text_face_fit` (the baked Anton atlas, whose size fractions were already measured off these same
  films) at 0.74 of the height, after the LUT so grading cannot tint the type. `--captions` adds a word-timed demo track
  in which **the fourth cue deliberately straddles the 1.6 s cut**.
- **Default film byte-identical** (`e5cc90ab…`) — captions are opt-in, so every baseline and gate hash still holds.
- New `make film_vert` builds the same film at 540x960. Cost measured at the larger canvas: **545 ms/drawn frame** vs
  26.7 ms at 384x288.
- **The vertical framing is wrong and the frame shows it.** At 9:16 the constant horizontal field puts the camera's
  vertical field at ~90°, so the shot is empty wall above an empty floor with the subject out of frame — the exact
  failure the aspect-ratio comment in `film_cut.c` predicted for a "crop the wide shot" approach. Caption placement is
  correct and legible; composition is not. `renders/film_vert_f20.png` is the evidence. Fixing it means per-canvas
  framing in the shot record (camera distance or a vertical-framing factor), not a wider lens.

### Step 0130 — the caption track broke a mesh test, and the mesh test was the bug
- After adding the caption track the suite went **450 passed, 1 failed**: `shutter: ... two positions of a box produce
  **12** pixels that are neither` — a mesh/accumulation check failing because of a caption array.
- Elimination instead of theory. Published tree: **778**, pass. My tree: **12**, fail. Revert only `wu_film`: 778 again.
  Shrink `WU_CAPTION_CAP` 256 → 4: **1607**, pass. The number tracked heap layout, so it was reading memory nobody wrote.
- Cause: `frame_alloc` gives `alb` **`malloc`**, and `frame_clear` deliberately does **not** clear it — `alb` doubles as the
  ink mask, so zeroing it makes the background read as ink (a bug this tree already paid for once). Correct engine
  behaviour, and fatal for a test that then averages the whole buffer with `shutter_add(acc3, fa2.alb, npx)`.
  **The test was averaging uninitialised heap and calling the allocator a shutter.**
- Fix at the right level: the fixture owns its background (`memset(fa2.alb/fb2.alb, 20, 96*72*3)` after `frame_clear`).
  The engine's ink-mask semantics are untouched. **504 pixels, identical at CAP=4 and CAP=256, identical across runs** —
  the layout sensitivity is gone, and the number is now a measurement.
- The lesson generalises: **a test that reads a buffer the engine documents as "not cleared" is measuring the allocator.**
  It passed for as long as the heap happened to be kind.

### Step 0131 — portrait composes for its slice; and the gap audit that says the engine has no cast
- **Correction first**: step 0129 claimed "the constant horizontal field puts the vertical field near 90°". That was
  wrong — `cam_make` sets `f = h/2 / tan(fov/2)`, so `fov_deg` is the **vertical** field and it is constant; the
  HORIZONTAL narrows to ~35° in portrait. I inferred the maths from a bad frame instead of reading the 22-line function.
  The real defect was the shot list: it composes for a 4:3 canvas and the narrow slice cut the subject out.
- Fix: `film_describe_c(fl, w, h)` now takes the canvas and has a **portrait branch** — three shots with their own camera
  positions and aims, composed for the slice rather than cropped from the wide one. Shot 2 (the sign) reads; shot 3 was
  aiming at x=0 while the props sit off-axis, so the box sat against the right edge — re-aimed, and `renders/film_vert_f70.png`
  now shows the box centred on its cast shadow with the caption clear of it.
- Landscape film **byte-identical** (`e5cc90ab…`): the branch only runs when `h > w`.
- `docs/GAPS.md` rewritten for the C11 engine (the old one was a 25-facet matrix for the Python pipeline). It keeps the
  two real renderer findings from that era — SSAO not firing on depth-continuous box rooms, and ray-baked AO
  self-occluding — and adds the measured gap list: **the engine is not short of modules, it is short of a cast.** Six
  modules the format needs are dormant (`wu_skin`, `wu_anim`, `wu_ik`, `wu_cloth`, `wu_scatter`, `wu_dof`), three
  capabilities do not exist at all (sky/backdrop, HUD, narration), and the film is 3 shots where the references are 35–60.

### Step 0132 — a character on screen, the target's structure as data, and a full-res meter that is not finished
- **The cast renders.** `tools/film_cast.c` builds the six-box body, auto-rigs it (15 joints, one root), weights by
  distance to the bone segments, poses by forward kinematics and skins with `skin_lbs` — then draws through the ordinary
  deferred path, so it is lit and shadowed like the set. Three defects were found by looking at frames, not by tests:
  the head floated **5 cm above the torso** (head at 1.62, torso topping out at 1.39 — now 1.52); the torso was the
  same red as the sign board and **vanished into it** (now teal, because identity in these films is clothing against the
  set); and the first placement filled the right third of frame.
- **The target's structure, measured**: scene-cut detection at 0.10 with a 0.45 s merge found **28 shots in 84.17 s**;
  one pass reducing every frame to a single pixel gave each shot's mean colour. `tools/ref_profile.h` is that table, and
  `--ref` builds the film from it — 28 shots at the reference's own durations, with per-shot colour matching applied after
  the grade. That is the only honest way to make a pixel score comparable: same shot count, same rhythm.
- **`cmp_stream` is written and calibrated but not trustworthy yet at full resolution.** It scores correctly when both
  sides are files (18 frames vs 18 frames, identical). Through `popen` it truncates after 8 frames while the same ffmpeg
  delivers 200 MB happily into a shell pipe — so the plumbing, not the render, is at fault. The full-resolution run also
  cannot be done the file way at all: 1080x1920 is 6.22 MB per frame, **15.7 GB per side**, against 6.8 GB of scratch.
- **Cost measured**: 2.22 s per frame at 1080x1920, so the whole 84 s is **~93 minutes** of render. That is the real price
  and it is affordable; what is missing is a comparator that streams reliably, which means chunking (N frames per chunk,
  extracted then compared) rather than one 15.7 GB file.
- Also cleaned 7.28 GB of regenerable y4m scratch out of `/tmp` after a blocked FIFO writer filled the disk.

### Step 0133 — framing derived from arithmetic, verified by an ID pass (and a colour measurement that lied)
- Shot sizes stopped being hand-tuned numbers. `framing_cam()` computes distance from the fraction of frame the subject
  should occupy: `d = h / (2 tan(fov/2) frac)` — a 0.60 close-up is 2.7 m, a 0.32 medium 5.1 m, a 0.15 wide 10.8 m, all at
  a 58-degree vertical field on a 1.92 m subject.
- **The first verification was colour and it was wrong.** Thresholding for "orange hair" on a frame measured the subject
  at 0.516 of frame height instead of 0.32 — because the sign's red board sits in the same RGB neighbourhood, so the
  measurement included the set. A colour test cannot separate an object from a set that shares its palette.
- **The correct technique is an object-ID pass**, which is what the literature says and what shipped: `cast_silhouette()`
  renders the posed body into a scratch frame, clears it to the far sentinel, and reads the DEPTH buffer — anything nearer
  than far is the character, whatever colour it is. Measured: wide **0.147** (target 0.15), medium **0.317** (0.32), close
  **0.605** (0.60). A 1.92 m constant instead of 1.80 removed the last 5%: the head tops at 1.70 but the hair reaches 1.92,
  and the constant has to be the object that actually renders.
- The host now prints this self-check on the first frame of any `--framing` run, so a framing claim is measured at the
  moment it is made rather than trusted.

### Step 0134 — the woodland set, and a floor that was drawn for every set
- `WU_SET_WOODS` is a real set now: seven trunks at authored positions, two low branches, a canopy of three quads, and
  grass. 19 of the 28 shots in `REF_SHOTLIST.md` need it, which is why it came before the street or the living room.
- **A magenta probe found the actual bug.** The ground rendered grey no matter what colour the grass was set to, and two
  rounds of "adjust the colour" changed nothing. Setting grass to pure magenta and counting magenta pixels showed the
  grass quad only covering a BAND at the horizon — so something else was painting the near field. It was the floor-strip
  loop: it ran **unconditionally**, with the room's floor material, for every set including the woods. The ground was
  being drawn over. The colour was never the problem and I spent two renders on it before proving that.
- Fix: the strips take the set's material and width (16 m half-width in the woods, room floor elsewhere), and the extra
  single-quad ground is gone — one ground surface per set, not two stacked.
- `memset(&f->shadow, 0, ...)` for the woods: a set that builds no shadow map must not inherit the previous shot's depth,
  which produced the dense stipple across the ground in the first render.
- Known missing, and visible in the frame: **no shadows** (the character floats on the grass), the canopy is a dark band
  rather than leaves, and the sky between trunks is the clear colour, so the woodland reads as night lit by the room's
  dim interior rig. That is the daylight rig and sky from `docs/GAPS.md` — next, and it is not a colour change.

### Step 0135 — daylight: a sun that actually lights, a sky, and trunk shadows
- Exteriors get their own rig. The room's dim key plus grey bounce made the woodland read as night; the woods now clear to
  a **sky colour** (128,158,196), haze in daylight blue, and light from a **sun**.
- **The first sun did nothing, and the reason is the falloff.** `rig_add` applies 1/(1+d²) un-normalised, so a light 11 m
  up at strength 2.2 contributes **0.018** — the frame came back as night with a blue band. `rig_three_point` normalises at
  its working distance, which is precisely why the preset exists; the sun is now its key at 9 m with a 2.6 gain.
- Trunks cast onto the grass through the engine's own shadow pass (a scene of the same seven placements, depth rendered
  from the key). Before that the trunks were pasted on a green card.
- Measured outcome, by looking: grass lit, trunks readable in brown, blue sky between them, character lit in white and
  orange. **Still wrong**: the canopy renders near-black (it is downward-facing, so the sun never reaches it and the
  shadow term takes it to ~12/255), the character casts no shadow of its own (the shadow scene has no cast node), and the
  grass is more lime than forest. Those three are the next pass, not a colour tweak.

### Step 0136 — the character casts, the canopy is foliage, and a cast is not a set's business
- `film_build_set` takes an optional world-space `const Mesh *extra` for the shadow-casting scene. A **plain Mesh, not a
  FilmCast**: a set knows about props, not about who is walking through it, and the module boundary stays where it is.
  `cast_mesh()` exposes the skinned body; the host passes it in and the deep copy is owned by the scene (sharing the cast's
  buffer would be a double free when the scene tears down).
- Result, by looking: the character now has a shadow on the grass beside the trunks' own.
- The canopy read as a black band because it is downward-facing — the sun never reaches it and the shadow term took the
  albedo to 12/255. What lights a leaf underside in reality is **bounce off the ground**, which this rig has no term for, so
  the albedo carries it (1.50/2.40/1.35 on the grass material) and the shadowed result reads as foliage.
- Grass albedo down to 52/96/44 and the sun's gain from 2.6 to 1.9. Still brighter than a forest floor: the reference's
  woodland sits near a third of this luminance, so the exposure term — not the material — is what needs calibrating next.

### Step 0137 — exposure, calibrated with three renders instead of two guesses
- The woodland was 48% too bright and two rounds of darkening the grass had done nothing, because the frame's level is
  the exposure term, not the albedo. Measured instead: mean luminance 128.8 against a reference median of 87.1.
- Three renders gave the curve (0.85 -> 128.8, 0.45 -> 95.7, 0.30 -> 75.4); interpolation for 87.1 gives 0.386, and 0.39
  measures **88.4 — 1.5% error, first try**. Table in `docs/METER.md`; exteriors default to it, interiors untouched.
- The measurement is five frames from the build-target short, mean luminance, median — crude, but it decides "daylight vs
  lamp", which is exactly the question the frame was failing.

### Step 0138 — trees are instances, not posts
- The woodland's trunks were seven posts with three canopy quads floating overhead — a fence with a band over it. A tree is
  now **one mesh** (trunk + five canopy lumps) drawn as seven instances with a per-tree yaw from the index, so no two
  canopies present the same face. Deterministic, not scattered: same pixels every render.
- Five smaller lumps instead of three larger ones — the hard edge of a big canopy box is what the eye picks out, and more,
  smaller boxes break it without any texture.
- Canopies lifted from 3.5 m to 4.3–5.1 m: at head height they read as green ceilings. Nearest tree pushed from 1.6 m to
  3.0 m so nothing crowds the subject.
- Shadow bias 0.045 -> 0.10: the map was fighting the body it was built from, and the acne showed on the character's
  shoulder.
- **Open defect D-014**: canopy undersides still go to near-black. Two film-side attempts (brighter albedo, then a bounce
  light placed under the canopy) both failed, and the second failed even after canopies were dropped from the shadow map.
  The missing term is ambient/hemispheric in `shade_pass` — it is logged as a shader defect rather than patched again from
  the set, because two failures from this side is enough evidence that this is the wrong side.

### Step 0139 — hemispheric ambient, and D-014 closed
- `Frame` gained `amb_sky` / `amb_ground`; `shade_pixel` blends them by `0.5*(ny+1)` and adds the result **without** the
  shadow multiply. Ambient is the light that has already arrived around the occlusion, so shadowing it again is what had
  been keeping every downward face at 9/255.
- Zero by default and skipped when unset (`if any component != 0`), so the interior film is **byte-identical** — verified,
  `e5cc90ab`.
- Exterior values: sky `0.30/0.36/0.46`, ground `0.34/0.42/0.26` — a blue sky over green grass, which is what the
  woodland is standing in.
- By looking: canopy undersides are green foliage now. The term lifted the whole frame 88.4 -> 122.9 at the old exposure,
  so the exposure was recalibrated (0.39/0.22/0.14 sweep -> 0.217, measuring 87.2 against the 87.1 target).

### Step 0140 — treeline, a directional sun, and the exposure follows the light
- **Treeline**: 30 instanced trees on an arc 15-36 m out, position and yaw from the index (never `rand()` — the film has to
  render the same pixels everywhere), so the ground ends in trunks and haze instead of a hard cut against the sky.
- **The sun was a lamp.** Light 0 was a point light, so a tree at 30 m received 1/901 of the light the foreground got and the
  treeline came back 11x darker — correct for a bulb, wrong for a sun 150 million km away. `Frame` gained `ldir[8]`, a
  per-light directional flag that skips the falloff; zero by default, so nothing else moved.
- **A directional light's intensity is a radiance.** Marking the light directional inherited the preset's
  distance-normalised value (~213) and blew the frame to white, because that number only makes sense *with* the division
  the directional path removes. It is now set explicitly (1.15).
- **Direction matters more than level**: the first direction put the sun behind the subject, so his front was lit only by
  sky ambient and read grey. Over the camera's shoulder lights the face and throws shadows away from the viewer.
- Shadow map 256 -> 512 over the same 34 m: 256 banded visibly across the grass.
- Exposure calibrated twice more as the light changed (0.217 -> 0.496 -> **0.350**); final measurement **87.2** against the
  87.1 target, **0.1% error**. Sweep points and the lesson are in `docs/METER.md`.
- **Caught by the hash**: the first version of the directional change folded the falloff into `inten * (1/(1+d2))`, which
  is not the same rounding as `inten / (1.0f + d2)`, and the interior film moved to `8876f90f`. The two paths are now
  written separately and the film is back to **e5cc90ab**, byte-identical. A "same arithmetic" refactor is a claim about
  floating point, and the only proof is the hash.

### Step 0141 — film_light: the lighting leaves film_cut, and a clobber falls out of the move
- `tools/film_cut.c` was 553 lines — the timeline, the set, the light rig, the post chain and the encoder in one function,
  which its own header had been apologising for. The lighting is the honest seam: film_cut knows the TIMELINE, film_light
  knows what a SET is lit by. New module `tools/film_light.{h,c}` (interior: key/fill/rim plus a bounce; exterior: sun, sky,
  green bounce) takes a `FilmLightReq` as data instead of eight positional arguments.
- **The move found a real defect.** The set's fog was assigned once, beside the timeline, for EVERY set — after the exterior
  branch had chosen daylight haze. The woodland's `0.55/0.66/0.80` was being overwritten with the room's `0.07/0.08/0.11`
  on every frame, which is why the treeline read as a dark band rather than distance. Fog and ambient are now set by the
  lighting, where they belong, and the treeline fades into blue.
- Verified, not assumed: the interior film is **byte-identical** (`e5cc90ab`) after the split. The woodland frame changes —
  that is the fog fix, and it is the only intended change.
- One honest loose end: with the old fog temporarily restored, the split's woodland matched the pre-split render to **within
  one pixel** at the character's silhouette (`01e160bb` vs `21461600`). One pixel is not byte-identical, so it is recorded
  as unexplained rather than called a clean refactor.
- `film_cut.c` 553 -> 512 lines, and the rest of the excess is the post chain, which is the next seam.

### Step 0142 — film_post: the post chain leaves main, and the exposure goes with it
- The post chain (sRGB decode -> glow composite -> tonemap/grade/bloom/grain -> encode) is now `tools/film_post.{h,c}`. It
  is the piece with a rule that is expensive to get wrong twice: `shade_pass` writes DISPLAY-referred sRGB, so feeding that
  into `post_process` applies ACES and then encodes sRGB again. That mistake cost a day and produced a grey wash where a
  34/255 clear arrived at 89, and the comment explaining it lived in the middle of `main`.
- The calibrated exposure moved with it. `film_post_exposure(set, override)` owns the exterior default, because that number
  is a property of the post chain rather than of the timeline — and it is a *measurement*, not a taste: 0.350 gives 87.2
  against the reference's 87.1.
- **Byte-identical, both sets**: interior `e5cc90ab`, woodland `b508839f` — the same hashes the pre-split build produced,
  checked rather than reasoned about.
- `film_cut.c` 512 -> 494 lines. What is left there is `main`'s render loop, which carries the hold logic, the sub-frame
  accumulator and the export hooks; splitting that needs a context struct, and it is the next real seam rather than a
  three-line extraction.

### Step 0143 — the test units were the real monoliths, not the file lengths
- Measured before cutting, for once: a brace-matching pass over every `src/*.c` and `tools/*.c` on function extent, not file
  size. The largest functions in the repo were **six test units at 351-438 lines each**, ahead of `film_cut`'s 390-line
  `main`, and the doctrine's ceiling for a test unit is ~160.
- Split six of them at **top-level block boundaries, in call order**, each tail becoming its own unit called by its parent:
  `caption_2` 438 -> 259 (+ `_b` 189), `hierarchy_0` 436 -> 269 (+ `_b` 176), `ramp_6` 430 -> 299 (+ `_b` 140),
  `mesh_4` 422 -> 244 (+ `_b` 193), `y4m_7_b` 369 -> 242 (+ `_tail` 144), `y4m_7_a` 351 -> 196 (+ `_tail` 172).
- **The pass count does not prove a split worked** — 466 is the number of units, and a moved block that never runs keeps it
  at 466. So each round was checked with a **negative control**: one assertion inside a moved block was inverted and the
  suite had to FAIL (it did, 465/1), then reverted (466/0). Twice, once per round.
- Still over the ceiling: 15 units between 160 and 242 lines, and `film_cut`'s `main` at 390 — which needs a context struct
  rather than a block move, because its locals are the state of the render loop.

### Step 0144 — second pass on the units, and a warning about how I checked it
- Cut the four units that were still over 200 lines a second time, same rule (top-level block boundary, in call order,
  parent calls the tail): `ramp_6` 305 -> 151 (+163), `hierarchy_0` 275 -> 131 (+153), `caption_2` 264 -> 173 (+100),
  `mesh_4` 244 -> 147 (+106). Largest function in the repo is now `film_cut`'s `main` at 390; the largest test unit is 248.
- **I nearly shipped a weakened test.** Setting up the negative control, the first patch replaced a real assertion with a
  tautology (`px0 != 0 || px0 == 0`) instead of inverting it. It passed, which is exactly the failure mode a negative control
  exists to prevent, and it would have left a test that can never fail. Corrected by inverting the real assertion
  (`px0 == 999` -> suite failed 465/1) and then restoring the original line **verbatim**, confirmed by grep afterwards.
- Lesson worth keeping: a negative control has to be built from the assertion that was there, and the revert checked against
  the file, not against memory of what it said.
- Remaining over the ceiling: 13 units between 161 and 248, and `film_cut`'s `main`.

### Step 0145 — the reference colour match is not valid across sets, and I made the same error twice
- Rendering the 28-shot profile on the woodland set produced a **purple sky, pink shirt, olive grass** with the framing
  correct. Cause: with `--ref`, each frame is gain-matched **per channel** to the reference shot's measured mean. That is a
  colourist's move against a matching plate; against a blue-sky woodland driven by an interior profile it is not a grade,
  it is a cast — red up, blue down, and every hue inverted.
- The match now runs only when the frame is drawn in the set it was measured on. Getting there took two attempts, and the
  first one is the lesson: I wrote `o.set_override == set_frame` where `set_frame` had been *computed as* the override, so
  the test compared the override to itself and always passed. The fix needed the shot's own set kept separately
  (`set_own`), so drawn-in and measured-on can actually differ.
- **Two self-comparisons in two steps** — the tautological negative control in 0144 and this. A condition that cannot be
  false is the failure mode to look for whenever a change "should" fix something and the frame does not move: if the output
  is unchanged, the gate is usually the thing that did not change.

### Step 0146 — two log/frame-rate defects the render logs gave away
- The render reported `wrote ... (2020 frames)` for a run that drew 240. The printf printed `frames` — the FILM's length —
  not what the run wrote. It now prints `rendered + held`. A log line that names one quantity and reports another is worse
  than silence, because it is the number a reader will quote.
- The `2020` was itself the clue to a second defect: 2020 = 84.17 s x **24**, so `film_vert` was building at 24 fps — its
  Makefile line omitted `-DWU_FILM_FPS=30`, unlike every other film target — while the reference profile's durations assume
  30. The y4m header said `F24:1` in plain text and I had not looked. Adding the flag makes the tool match the profile.
- The shipped sequence was therefore **10 s, not the 8 s I claimed when I published it**. Corrected by re-rendering, not by
  editing the claim: the artifact is now 240 frames at 30 fps = **8.000 s**, checked with `ffprobe -count_frames`.
- Interior film unchanged (`e5cc90ab`) — the flag touches only the `film_vert` target.

### Step 0147 — the trees were floating, and a lower sun
- The contact sheet showed every canopy hovering above its trunk. The trunk ran to 3.5 m and the first canopy box started at
  4.15 m: a half-metre gap on every tree, and no amount of lighting fixes geometry. The trunk now runs to 4.3 m, **into** the
  canopy.
- Sun elevation from ~80 to ~62 degrees (34/64/26 instead of 16/84/30): at 80 the shadows fell almost straight down and hid
  under the objects casting them, which is why the character looked pasted on. Shadows now lie across the grass, and the
  treeline reads as distance rather than wallpaper.
- Grass: one pixel became a deterministic **8x8** variation, so the ground has structure from the camera to the treeline and
  it is still a single material. Deterministic by index — no `rand()` in anything that has to render the same on every machine.
- The two changes moved the frame level (103.9 mean at the old 0.350), so the exposure was re-derived with a two-point sweep
  (0.235 -> 81.3, 0.290 -> 92.7) and interpolated to **0.263, which measures 87.3 against the 87.1 target — 0.3% error**.
  This is the fourth time the calibration has been redone; it is a consequence of changing the lighting, not a nuisance.

### Step 0148 — the shadow floor was an interior constant, and the sun was in the wrong place
- `shade_pass` had `sh = 0.35 + 0.65 * shadow` hardcoded: an interior value for a room with one key. Outdoors the sky fills a
  shadow, and 0.35 made every trunk's dark side read as a hole. `Frame` gained `shadow_floor`, **zero meaning "use 0.35"**,
  with the default branch written as the original expression character for character — because `1 - 0.35f` is not `0.65f`
  in binary and the interior film moved the first time I folded them together. Verified `e5cc90ab` after.
- Exterior floor 0.55. That immediately exposed **acne on the trunk faces** (constant bias had been sized for the darker
  floor): bias 0.10 -> 0.22 -> **0.35**, which cleared it without losing the ground shadows.
- **The sun was between the camera and the subject**, so every shadow was thrown away from the lens and the character looked
  unattached to the ground — the exact defect the lower sun was meant to fix, reintroduced by placing it over the shoulder.
  Side-on (52/56/8) puts his shadow across the frame and still rakes his face rather than backlighting it.
- Exposure re-derived again: 0.263 -> 83.1, 0.285 -> 87.4, shipped **0.283, measuring 87.1 — 0.0% off the target**.

### Step 0149 — foliage built to the published rules, and a bare-trunk treeline
- Read rather than guessed (`docs/FOLIAGE.md` has the rules and the sources): foliage is **silhouette**, two greens
  **alternated between lumps** and never mixed inside one, and **not every tree needs a canopy** — in dense forest the
  canopy is already full and extra leaves cost geometry for nothing.
- Canopy: 5 lumps spaced so sky shows between them, in exactly two greens (`74/124/60`, `58/102/46`). The previous four
  near-identical greens averaged into the slab the first render showed.
- Treeline: the 30 far instances now draw `s->bare`, a trunk with no canopy. Reads as depth rather than a hedge, and costs a
  fraction of the geometry — at 15-36 m a canopy is a few pixels of the same green anyway.
- The refresh also re-rendered the shipped sequence, which had been made before the tree and lighting fixes and no longer
  matched the engine: `renders/woods_sequence_540.mp4`, 240 frames, 30 fps, sheet regenerated.

### Step 0150 — the ground did not reach the camera, and the banding was per-strip UVs
- Two separate defects in the ground, both found by rendering a WIDE shot instead of the medium I had been checking:
  1. **The strips were anchored on `shot->cam[2]`** — the shot's AUTHORED camera — while `--framing` derives the real eye (10.8 m
     back for a wide). The ground plane therefore began ahead of the camera and left a band of sky across the bottom of the
     frame. Anchored on `cam->eye.z` now.
  2. **Every strip restarted the texture at 0..1**, so the seams read as horizontal banding across the lower half of every wide
     shot. `tex_quad_uv()` takes explicit UVs (`u0`, `v0`, `du`, `dv`) and the strips now run a continuous `v` with distance,
     2 m per tile. `tex_quad()` delegates to the same function with `0 + u*1`, which is bit-identical — verified `e5cc90ab`.
- The first attempt at the UV fix looked like it had deleted the near ground. It had not: the geometry was already missing for
  reason 1, and I only found that by putting the ORIGINAL call back and seeing the hole persist. The elimination experiment
  again — two suspected causes, one test that separates them.

### Step 0151 — reference 12 studied, and night built as a colour rule
- New reference (@Jizelle_patriot, "He Lowered a Thousand Men Down His Wall", 1080x1920, 30 fps, **60.12 s**, 1,803 frames,
  605 likes). Probed, six frames framed, studied in `docs/REF12_STUDY.md`, row added to `REF_SET.md`.
- Its night is **not a darker day**: warm pools (torch, brazier, fire) inside a blue-grey field, the sky only a shade above
  the ground, captions carrying the story. Measured the reference's night at **65.9 mean luminance** against the day set's
  87.1, so night gets its own target rather than an eye.
- `--night` added: dim cold moon key, three warm torch points with real falloff, blue ambient, darker shadow floor, and a
  visible blue-grey sky clear. Night exposure calibrated the same way as day: 0.45 -> 48.7, 0.70 -> 66.8, shipped **0.688**.
- First night attempt measured **13.8** against the 65.9 target — nearly five times too dark — because I had reused the day
  exposure and a near-black sky. Both fixed; the frame now reads as night with a warm left pool and a legible character.
- Known and visible: on green grass a warm torch reads olive, where the reference's sand stays warm. That is a material
  interaction, not a lighting bug, and it argues for a dirt/sand variant of the ground rather than more light.

### Step 0152 — a race I caused, and what the 2.4x slowdown actually was
- Two candidate defects in the same afternoon, both mine:
  1. **Two renders, one path.** I started a second `film_vert` with `rm -f` on the same `/tmp/woods_seq.*` while the first was
     still writing, and the mux that followed lost its wav (`Error opening input file /tmp/woods_seq.wav`, exit 254). Renders
     now go to a per-run directory (`/tmp/seq_render/day.*`) and nothing else touches those names.
  2. **The "fast" render was fast because geometry was missing.** 303 ms/frame looked like a win from the bare-trunk treeline;
     the two runs after the ground was anchored on the real camera take **715-736 ms/frame**, because before that fix a third
     of the frame was sky where ground should have been drawn. A speed-up that coincides with a visual fix deserves suspicion,
     not celebration.
- Numbers from the same machine, same frames: 303 (missing ground) -> 716/736 (full ground) ms per drawn frame.

### Step 0153 — the character was a slab, and the grass moired
- Torso half-width 0.31 with arms at 0.44 left a **2 cm gap at the shoulder** — under a pixel at these framings, so the arms
  merged and he read as a fridge with legs. Torso to 0.27, arms to 0.40, and the arms carry a slightly darker shade of the
  shirt so the separation survives contact.
- Grass: the 8x8 variation at +-9 with 2 m tiles **moired into diagonal stripes** across the lower half. Amplitude to +-3 and
  tiles to 4 m. Strong variation aliases; subtle variation survives downsampling.
- The sun moved to **camera-left** (52/56/8 -> -46/52/18). On the right, every shadow fell away from the lens on the far side
  of its caster, where the subject's own body hid his shadow and he floated. From the left his shadow crosses the frame in
  front of him, and the trunk shadows land across the grass from the same light.
- Exterior shadow floor 0.55 -> **0.45**: 0.35 read as holes in the ground, 0.55 washed out the character's own shadow
  entirely; 0.45 keeps both. Frame measures 85.4 against 87.1 (2.0%).

### Step 0154 — branches that grow out of a trunk instead of scaffolding across the frame
- The woodland's two branches were horizontal boxes floating between trees at head height — they read as site scaffolding,
  which was the last thing making the set look constructed rather than grown (a picture found it; the numbers were all fine).
- Each limb is now **anchored at a known trunk position and tilted**, with position, tilt and length authored because the shot
  list names the frames that climb on them. Nothing random in geometry that has to render identically every time.
- First attempt still floated: the branch mesh is centred on the origin, so anchoring its CENTRE at the trunk put half the
  limb on the wrong side. Offsetting by half a limb along the tilted axis makes it start at the bark — visible in one frame.
- Both limbs sit close to camera, so a medium shot shows one clearly and hides the other behind the subject; the wide shots
  catch both.

### Step 0155 — night: warm ground, a wardrobe colour that is not a set colour, and light that reaches the subject
- **Ground material for night.** A warm torch on green grass multiplies to olive, which is a material problem no light fixes.
  The woods now draw a sand/earth texture at night (`--night` selects it), so the pools stay warm the way reference 12's do.
- **The trousers were 62/120/66 — almost exactly the grass albedo.** At night that read as a bright green block on warm sand,
  and by day as a hole in the ground. Now 46/56/82 (denim). A character colour that sits near a SET colour has to change when
  the set does; the character is the one thing that should look the same in every set.
- **Arms**: the 82% shade read as straps, and 0.10 half-width at 0.40 sat outside the torso silhouette like a sandwich board.
  0.082 half at 0.355, 93% shade, slightly shorter — they read as arms.
- **Light has to reach the subject.** In the reference every figure catches warm light on one side; ours was ambient-only at
  night. A torch at 1.35 m and strength 9, though, spotlit him white and blew the shirt out — 2.2 m and strength 5 is a warm
  side without glare. Two renders to find that, both checked by looking.
- Night exposure re-derived after the ground change: 0.688 -> 57.2, 0.82 -> 64.8, shipped **0.839 measuring 65.8 against the
  reference's 65.9 — 0.1% off**.
- The interior film is unchanged (`e5cc90ab`) because it has no cast in frame, so the wardrobe work does not touch the
  reference render.
- `dupcheck` flagged `tex_quad` ~ `tex_quad_emit` at Jaccard 1.00 once both became wrappers over the shared UV path: they
  differ by ONE literal (the emit flag), and the token comparison strips numerals. Rather than pad a function to dodge the
  checker, it is now a **documented API variant** in `tools/dupcheck.allow` with the reason on the line — that file's own
  rule is that adding a line is a claim the two should stay separate.

### Step 0156 — night depth: haze has to be LIGHTER than what is in front of it
- The night mid-ground collapsed into one black mass: the fog colour (0.09/0.12/0.20) was **darker than the trunks it was meant
  to separate**, so distance and object read the same and the eye could not order them. Fog to 0.20/0.24/0.36 and density
  0.045 -> 0.055 — distance now reads as lighter, which is the whole job of aerial haze.
- Skylight lifted (0.26/0.32/0.46 -> 0.30/0.37/0.54) so a trunk side facing away from the torch is dark rather than black.
- Both changes raise the frame's level, so night exposure was re-derived again: 0.839 -> 75.7, 0.72 -> 68.3, shipped **0.682
  measuring 65.7 against 65.9 — 0.3% off**.
- By looking: the bare-trunks band now separates into silhouettes at two depths, which is what makes the shot feel like a wood
  rather than a backdrop.

### Step 0157 — film_cut's main split by ownership, and a provenance accident worth recording
- The largest remaining function in the tree was `film_cut main` at 390 lines. Two slices moved out, each by a distinct
  question rather than by line count:
  - **`tools/film_camera.{h,c}`** (27 lines) — *how the camera moves within a shot*. The spline, the boil and the drift used
    to be forty lines inside the frame loop, where the only test of "does the path pass through the keyframes" was to render
    a film and look. Signature takes the film, the shot, the drift fraction and the options, and returns a `Cam`.
  - **`tools/film_grade.{h,c}`** (24 lines) — *match a plate to a reference mean*. Pure over an RGB8 buffer, so it is testable
    at 4x4 instead of by rendering; the gain clamp and the "a mean match across different sets is a cast, not a grade" rule
    live with the code instead of in a comment at the call site.
- `film_cut.c` is **471 lines** and main is ~330.
- Verified by the only thing that can verify a refactor: the interior film is **`e5cc90ab`** with a genuinely rebuilt binary.
- **Provenance accident, recorded rather than tidied away:** these two files were in flight when the queue runner's publisher
  mirrored the shared tree, so they were published as part of `59272ac` — another session's commit, whose message is about
  hemisphere AO and says nothing about a camera or a grade split. The code there is correct and their fresh-clone verification
  built it with 0 warnings, but `git log` on those two files would lie about why they exist. This entry is the record; the
  next commit carries it.
- Also settled: the suite is **478**, not 466. The 12 extra are the queue runner's AO tests, not a change of mine; my standing
  count had gone stale.

### Step 0158 — the post-shade chain leaves film_cut
- `film_cut main` was still ~330 lines of frame-loop body. What moved out this time is the slice with the sharpest boundary:
  **`tools/film_finish.{h,c}`** — everything applied to the image AFTER `shade_pass` (dust → FXAA → `--ref` mean match → LUT
  → captions), in the order that cost renders to learn. `film_cut.c` is **458 lines**.
- The order rules now live with the code instead of as comments in a loop: dust is splatted before AA and stepped once per
  drawn frame (a ten-sub-sample blur must not advance the particles ten times); the mean match precedes the LUT; the caption
  is drawn last so the grade does not tint the type.
- The reference target is resolved by the CALLER and passed in as a pointer, so `film_finish` has no dependency on
  `REF_SHOTS` — the "which reference shot is live" question belongs to the timeline, not to the finishing chain.
- Verified two ways, because a hash alone would not have caught a silently disabled grade:
  - interior film **`e5cc90ab`** from a rebuilt binary;
  - the grade still **fires**: an interior frame in its own set moves R 86.2 -> 111.5 and B 98.3 -> 88.5 under `--ref`,
    and a frame drawn on the wrong set under `--set=woods` is unchanged — which is the cross-set guard working, not the
    grade being dead. I checked that second case first and had to reason out why identical output was correct there.
- Gates: pedantic **139 TUs / 0 warnings**, headers 56, size PASS, census, alloc 520, include 69, opaque 12/53, dupcheck 0.

### Step 0159 — close of the split work, and why it closes here
- The last cut: **`tools/film_draw.{h,c}`** (20 lines) owns "draw one sub-frame at one camera" — set built at that instant,
  cast posed and drawn INTO the set before shading, `shade_pass`, then `film_post_frame`. The timeline keeps only which shot,
  which instant, which camera, and whether the result goes out or into a shutter accumulator.
- Verified cleanly for once: interior film **`e5cc90ab`** and the night woods frame **pixel-identical** to its pre-split render
  (`c2143b3c…`). Earlier splits in this series were not this clean and said so.
- **The split work ends here, and the reason is arithmetic rather than taste:** `film_cut` went 458 -> **459** lines. The
  subsection moved out and the struct that carries the parameters moved in, and they cost one line more than they saved. A
  split that stops reducing what a reader has to hold at once has stopped paying for itself.
- What the series produced, by ownership: `film_light` (what a set is lit by), `film_post` (buffer to bytes), `film_camera`
  (how the camera moves), `film_grade` (match a plate to a reference), `film_finish` (post-shade chain), `film_draw`
  (draw a sub-frame). `film_cut` is a timeline again.

### Step 0160 — three references in one sitting, and one feature removed on purpose
- Ref 13 (@Stellan628605, "The Knocker Copies Your Voice", 1080x1920/60/**157.08 s**/9,423), ref 14 (@_RobloxStories,
  haystack, 576x1024/30/115.80 s), ref 15 (@0xFrosteeze, halos, 576x1024/30/152.18 s) — all probed, six frames each, rows in
  `REF_SET.md`, study in `docs/REF13_15_STUDY.md`.
- Two findings worth keeping: **a mesh at albedo 0 renders black under any rig** (every shading term multiplies by albedo, so
  a silhouette creature needs no unlit shader), and **the halo** — one disc above the head — carries a character sheet's worth
  of meaning for one primitive.
- **Clouds were added, rendered three times, and removed.** Reference 14 has a blue sky with cloud and ours was a bare
  gradient, so seven flattened boxes went in: at 12 degrees they read as grey shelves running through the treeline; above the
  canopy they read as ceiling beams, because a mesh's underside faces down, takes ground ambient and comes out darker than
  the sky. The engine has no emissive mesh and 9 m canopies leave a strip of sky. The reasoning is left in `film_sets.c` at
  the point the code would have gone, and in the study — so the next attempt starts from the finding, not from nothing.
- **Arms, third pass.** 93% shade was invisible at 540x960 and the character went back to being a slab. 78% shade on a 4 cm
  gap at 0.345 half-width; verified at medium framing, where the earlier two attempts failed.
- Interior film **`e5cc90ab`**, suite **478**.

### Step 0161 — ONE CARTOON: the first film on the toon host
- **What it is.** 15 shots, 47.13 s, 540x960/30, 1414 frames, two characters in one room, twelve spoken lines,
  a synthesised score. `docs/TOON.md` is the record; `renders/one_cartoon.mp4` is the film.
- **Why a new host.** `film_cut` draws one cast at the origin and the pose is canned. `tools/toon.c` owns staging:
  every shot names where each actor stands, where it walks to, what it is doing, and who is speaking. The edit is
  still a `WuFilm` — one schedule, one set of durations, picture and captions cannot drift.
- **The mouth is geometry, not a shader.** `CastLook.face == 2` builds eyes and brows only; the mouth is a box whose
  height is the RMS envelope of the line being spoken, sampled at 60 Hz from the real TTS wav by
  `tools/toon_build.py`. Measured: the mouth's pixel height differs frame to frame inside a line and is closed
  between lines.
- **Bug found by making a film rather than a frame:** `film_light_after` marks light 0 directional for the daylight
  woods and nothing cleared the flag, so the first interior after the woods was lit by "a directional light at 67"
  and every subsequent frame was white. Every single-frame probe had passed. The flag is cleared in
  `film_light_build` now.
- **Bug found by an off-axis camera:** the ground strips were one 32 m quad per depth step and `tex_tri` refuses a
  triangle with a vertex behind the eye (it has no near clipping), so a camera aimed off-axis lost the entire near
  ground. The strips are divided across as well as in depth.
- **Two more, both about placing something in a rigged character's space:** the auto-rig's head joint is 11 cm behind
  the face (a mouth anchored on it floats in front of the chin), and a hand-rolled yaw matrix with `m[2] = -s,
  m[8] = +s` is the *inverse* of `m4_trs`'s basis (the body turned one way, the mouth the other, into the head).
- The cube that is a character's mouth must also stop at the chin: the first opening range put the open mouth below
  the head box and it read as a hole in the neck.
- New set `WU_SET_WORKSHOP` (the room with a hoard of crates) and `film_build_set` now takes the cast's world
  position for the shadow pass, so a character casts where it stands instead of at the origin.
- Gates: suite 478; the 3-shot demo's hash moved `e5cc90ab` -> `9959de24` and this is a **ground change, not a
  regression**: the floor is now nine columns per depth step instead of one 32 m quad, and the cast's cap/face
  geometry changed. The demo frame was read after the change (floor, walls, ceiling, no holes, no banding).

---

## Standing gates

| Gate | Command | Result |
|---|---|---|
| engine suite | `./wu3d` | 443/443 |
| fog negative control | `make fogctl && ./wu3d_fog0` | 434 passed, 3 failed (the 3 fog checks, by design) |
| shadow negative control | `make shadowctl && ./wu3d_shadow0` | 441 passed, 2 failed (the 2 sampler-count checks, by design) |
| host suite (Wua) | `./wu3d_host` | 17/17 |
| render bench | `./wu3d --bench 10 --threads 4` | 4-thread image == 1-thread, max diff 0 |
| sanitizers | `-fsanitize=address,undefined ./wu3d_asan` | suite 0, bench 0, no leaks |
