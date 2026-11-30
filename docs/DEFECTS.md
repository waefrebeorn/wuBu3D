# Defects

## D-014 — a surface facing away from every light goes to black (RESOLVED, step 0139)

`shade_pass` has no ambient or hemispheric term: a quad is lit by the lights that reach it, multiplied by the shadow term,
and nothing else. Consequences seen in the woodland: canopy undersides read as black even with a bounce light placed
underneath, because the canopy was in the shadow map and shadowed itself — dropping the canopy from the cast (film_sets)
lifted them only to a very dark green, which says the bounce contribution is too small to survive the multiply.

**Fixed in the shader**, where the diagnosis said it belonged: `Frame` gained `amb_sky` and `amb_ground`, and `shade_pixel`
blends them by `0.5*(ny+1)` — downward faces take the ground colour, upward faces the sky's — and the result is **not**
multiplied by the shadow term, because ambient is the light that has already arrived around the occlusion.

Both default to zero and the block is skipped entirely when unset, so the interior film is byte-identical (`e5cc90ab`).

Confirmed by looking: canopy undersides read as green foliage, where two film-side attempts had left them black. The
ambient lifted the whole frame (mean luminance 88.4 -> 122.9 at the old exposure), which is expected and was recalibrated
rather than ignored — see the exposure table in `docs/METER.md`.


## RETRACTED: "EXR export writes an empty image"
This entry was wrong and is recorded as wrong rather than deleted, because I wrote it by reading a filename instead of
running the exporter. `--exr=80` writes `renders/film_frame080.exr` at **1,550,980 B** with `rc 0` and **110,586 of
110,592 px covered**. The 537-byte `/tmp/wu_rgb.exr` I based the claim on is a *test fixture* written by
`wu_tests_cloth_3.c:388` with its own tiny dimensions — a correct file for what it is.
The lesson is not "check the EXR code", it is: **a path in /tmp that I did not write this session belongs to whoever did**,
and naming it as evidence is how a non-bug turns into a task. found by looking — and the gates that now catch them

Every defect on this page passed the test suite at the time it was shipped. None of them was a typo; each was a
**silent fallback** — code that did something reasonable-looking when the real thing was missing — or an
**untested assembly** — a whole frame built from modules that were each individually correct.

The rule this page exists to enforce:

> **A gate that passes with and without the fix is not a gate.** And: **a number can pass while the image is wrong.**

Both halves matter. The first is why each entry below names the gate that would have failed *before* the fix. The
second is why the assembled-frame gate exists at all — the modules were right and the picture was black.

---

## 1. `mk_box` carried the wrong normal on 4 of its 6 faces
**Symptom:** culling and shading wrong on faces that usually point away, so nothing looked broken until a hull test
expected a 3 px ring and got 27.
**Cause:** `nn[6]` was ordered `{(0,-1,0),(0,1,0),(0,0,-1),(0,0,1),…}` against a face list ordered z−,z+,y−,y+,x−,x+.
**Why the gates missed it:** every mesh tested used the box as a *bounding* shape; nothing sampled a face normal.
**Gate now:** `tools/probe_box.c` prints quad centroid · stored normal for all six faces; the hull tests assert a ring
width that changes with distance (27/27 → 3/3).

## 2. The split generator overwrote `src/wu_tests.h` and lost `CHECK` and `wu_text`
**Symptom:** two build errors, in files that had compiled minutes earlier.
**Cause:** the header already existed; the generator rewrote it from the .c file's include block, which had grown by
appending modules ad hoc inside the test body.
**Why the gates missed it:** the gate was "the suite prints the same lines", which is checked *after* a successful
build — and the build never got there.
**Gate now:** the header is written as a hand-maintained list, and the split is proven by a build **and** an identical
PASS/FAIL stream, in that order.

## 3. One test was silently dropped by the split (341 → 340)
**Symptom:** the suite passed, one test shorter.
**Cause:** `fog: exp table initialises on first use` was a bare `CHECK` at the top of `test_all`, not inside a `{ }`
block, so the block-boundary splitter skipped it.
**Why the gates missed it:** a pass count that goes *down* still prints "0 failed".
**Gate now:** the split's contract is a byte-identical stdout diff, which caught it immediately; the check is restored
as the first statement with a comment saying why it must run first.

## 4. The limiter did not limit
**Symptom:** a 2.0 sine came out at **1.112** against a 0.90 threshold.
**Cause:** a 0.5 ms attack coefficient meant the peak follower lagged the waveform; the first peak went through
untouched. And `limiter_gain()` returned 1.0 whenever the follower was below threshold, so nothing was applied.
**Why the gates missed it:** the first version of the test asserted only that the gain was *doing something*.
**Gate now:** "a 2.0 sine is held at 0.900 on every sample, with gain 0.46" — an exact output bound, not a gesture.

## 5. A test asserted something an exponential release cannot do
**Symptom:** a stated 50 ms release took 4249 samples to free the voice.
**Cause:** the code was right and the claim was wrong. A −5 pole is 99% down at t = r and needs `ln(level/1e-4)/5 × r
≈ 1.77r` to reach silence.
**Why the gates missed it:** the expectation was written from the parameter, not from the maths.
**Gate now:** "−40 dB by r, freed by 2r", which is what an exponential release actually promises.

## 6. There was no light rig at all
**Symptom:** every rendered room was flat and black; a wall and a box were the same value.
**Cause:** `shade_pixel` starts at ambient **0.22** and adds `Σ ndl·inten/(1+d²)` over `f->lights[]`/`f->lint[]` —
and **nothing in the tree had ever set those arrays**. Earlier probes either skipped shading or fed albedo in as if it
were light, so the gap never surfaced.
**Why the gates missed it:** no test rendered a lit surface; shading was only ever tested at the `shade_pixel` level
with the light passed in.
**Gate now:** the assembled-frame gate requires a **mean luminance in [25, 235]** over covered pixels. Black fails it;
blown-out fails it.

## 7. A forward-drawn mesh on a deferred frame renders black
**Symptom:** boxes present, correctly placed, black. The light rig was correct and so was the geometry.
**Cause:** `draw_mesh` shaded into `f->rgb`; `shade_pass` then **overwrote every covered pixel from the G-buffer**,
which the forward path never wrote.
**Why the gates missed it:** the function was called `draw_mesh` and sat next to `draw_mesh_deferred`. The name reads
as "the mesh drawer".
**Gate now:** renamed **`draw_mesh_forward`**, with the pair documented as "choosing the wrong one fails silently" and
the compiler sent after all 6 call sites; and a two-sided test — *deferred mean 178.6 vs forward 178.6* — which is the
"deferred equals forward" claim the shader makes in its own comment, made checkable.

## 8. The same call passed `unlit = 1`
**Symptom:** boxes never lit even on the forward path.
**Cause:** the last two parameters are `(two_sided, unlit)` and the call read `draw_mesh(…, 0, 1)`.
**Gate now:** the assembled-frame gate; and the parameter list is spelled out at the call site.

## 9. A quad that crosses the eye plane is dropped whole
**Symptom:** shot 3's floor collapsed to a sliver with a box hanging under it.
**Cause:** the floor was a fixed quad starting at z = 5 with the camera at z = 4.6; `wu_tex` rejects any triangle
crossing the eye plane, so most of the floor vanished.
**Why the gates missed it:** `wu_tex`'s own tests place quads comfortably in front of the eye — correctly, since that
is the case it supports.
**Gate now:** coverage — the assembled frame must be **over 55% covered**. A dropped floor fails it. The floor is also
built relative to each shot's camera in `tools/film_cut.c`.

## 10. `m4` is row-major and I wrote the bottom row
**Symptom:** boxes floated under the floor, one of two visible.
**Cause:** translation lives in `m[3], m[7], m[11]`; writing `m[12..14]` writes the bottom row of a projective matrix.
**Why the gates missed it:** the maths was never wrong — `m4_point` did exactly what it was told.
**Gate now:** the assembled-frame gate includes a translated mesh; a projective transform fails coverage and mean.

## 11. `mk_box` appends, so an uninitialised `Mesh` appends to stack garbage
**Symptom:** segfault at `-O2`, none at `-O0`, none under ASan.
**Cause:** `Mesh box;` then `mk_box(&box, …)` — the function appends to the mesh it is given.
**Why the gates missed it:** the optimisation level is not part of any assertion, and ASan's stack layout happened to
survive.
**Gate now:** `memset` before `mk_box` at every call site, with the reason at the call site. The general lesson is in
the header: a constructor that appends must say so in its name or its comment.

## 12. Double gamma: sRGB → ACES → sRGB
**Symptom:** a clear colour of 34/255 came out at 89. Everything looked like fog.
**Cause:** `shade_pass` writes display-referred sRGB; `post_process` expects linear and applies ACES; `post_encode`
then encoded sRGB again.
**Why the gates missed it:** each stage is correct in isolation, and "the frame is a bit washed" is not an assertion.
**Gate now:** the assembled frame decodes to linear → adds emission → tonemaps → encodes once, and the mean-luminance
band would fail on a wash only if gross — so the real gate here is the eye. Recorded, not solved in general.

## 13. The hold was a semantic change dressed as an optimisation
**Symptom:** the on-twos hold produced identical frames only because the second frame was never rendered.
**Cause:** camera drift followed wall-clock local time and the grain seed was the wall frame index, so rendering the
same held frame twice gave two different pictures.
**Why the gates missed it:** the test compared a *skipped* frame to nothing.
**Gate now:** a frame is a pure function of `(shot, frame)` — quantised time and a `shot * 1000 + frame` seed — and
the proof is that **hold and `--no-hold` renders are byte-identical files** (same md5, 96 frames), while costing
8636 ms vs 9841 ms.

## 14. The forward/deferred misuse was silent — now it is counted

**Symptom:** defect 7, three render iterations, a black object with a correct light rig and correct geometry.
**Cause:** the wrong entry point was a legal call. Nothing threw, nothing printed, and the frame looked *plausible* —
a dark scene with props that could have been silhouettes.

**Fixed twice.** First by naming (`draw_mesh_forward` vs `draw_mesh_deferred`) and a two-sided test. Then, because a
name is a hint and hints get ignored at 3 a.m., by making the misuse **countable**:

- `draw_mesh_forward()` on a frame with `f->deferred` set, or `draw_mesh_deferred()` on a frame without it, increments
  `draw_path_warnings()` and prints once to stderr naming the function and the reason. The call still proceeds — a
  renderer mid-frame should not abort — but it can no longer happen in silence.
- **Gate:** two frames, one of each kind; each path used correctly then wrongly. Counter moves **0** for the correct
  uses and **2** for the wrong ones.

This is the general answer to the class: **when a function has a precondition, the failure has to be observable from
outside the function.** A comment in the header is not observable. A return code nobody checks is not observable.
A counter that a test reads is.

## 15. The gate never read its own line, so nobody saw the camera standing inside the actor

**Symptom:** `make check` said `vis_gate: PASS (worst sampled frame 1.0 visible)` for as long as the gate has existed.
1.0 was the variable's initialiser: the `sed` that parses `vis frame N shot K actor A: 0.90 visible (...)` required
`shot K:` and the renderer writes `shot K actor A:`, so it matched nothing, every sample fell through, and the only
verdict the gate could ever act on was the WARN it ignored.

**What was behind it,** measured one frame from the middle of each of `./toon`'s 15 shots: 6 shots rendered no cast at
all, 3 measured the cast over **518400 of 518400 px** — the whole frame, the exact case the renderer's own comment calls
"a degenerate mesh, not a body" — and 9 of 15 had the lens **0.27-0.39 m from the subject's head**.

**Cause, in two parts.** `film_set_stand_blocks` was one box 5.8 x 4.2 m and unbounded below, around a stand 1.8 m wide,
so it contained the actor's own marks; and the loop that clears a camera from the stand stepped the eye **toward** the
look point, twenty times, which cannot leave a box that contains both ends. Two plausible-looking fallbacks (a big
collision volume, a "move closer to see better" guard) that were each individually reasonable and together put the lens
in the character's face. It also had no `set` argument: a rail camera near those coordinates was blocked by a stand that
is not drawn there.

**Gate now:** boxes taken from the draw calls plus 10 cm, the guard backing away along the view ray, derived framing
only when the authored lens does not already hold the subject (`toon_framing_holds`), and a `vis_gate` that fails
`SUBJECT NOT IN FRAME`, fails a cast covering 95%+ of the frame, and fails a film with no measured samples. Pre-fix
binaries: **FAIL**, 4 of 4 sampled `toon` frames (2 full-frame, 2 no-subject). Post-fix: **PASS**, worst 0.65, all 15
shots 0.83-1.00.

The lesson is the page's own rule turned on the tooling: **a gate that reports a number it never measured is not a gate.**
`1.0` was not a suspicious *value*, it was the absence of one, and the four previous "worst 1.0" passes in the workqueue
were the tell.

---

## 16. The gate measured a body that was not in the frame — twice

**Symptom:** every number `vis_gate` has ever printed came from a silhouette rasterised at **yaw 0** while the host drew
the character at `sh->ayaw` / `sh->byaw`, and the second actor was measured **before he was drawn**.

**Measured, before the fix** (one frame from the middle of each shot, `./toon`): shot 14 read 0.67 visible with 3152 px
hidden, and the mask it read that from covered **9511 px of which 5801 sat on the drawn body**. The 3152 "hidden" pixels
were the actor's own arm and torso counted as scenery in front of a phantom. From the body the lens actually drew, the
same frame is **14260/14260 = 1.00** (the frame moves a little between builds as the set changes; the published tree
reads 1.00 over 95705 px at frame 1340 with the reframe off).

**The second half:** the measurement block ran between `toon_actor_draw(A)` and `toon_actor_draw(B)`. A mask drawn from a
body that is not in the depth buffer can only be "seen" — the scene behind him is always further away — so every `actor B`
reading was `1.00 visible, 0 hidden`, by construction. Twelve of the fifteen sampled frames of `./toon` reported exactly
that.

**Fix:** the yaw is an argument to `cast_visibility` and `cast_boundary_clutter`; the report runs after both draws; and a
mask that does not land on the drawn body's own depth is **rejected rather than believed**. The fit number is the check:
of the mask's unoccluded pixels, how many are within 10 cm of the depth buffer's surface. It reads **1.00 on all 32
sampled frames** after the fix, against 0.61 and 0.01 in the failing cases; the yaw-0 control is rejected outright on 4
of 5 sampled frames and, where it still clears the floor (fit 0.93), the number it prints is 0.90 with 12890 hidden
pixels the drawn body does not have. Fit is a veto, not a correction.

**What the corrected instrument then found, and had been hiding:** `why` shots 1 and 5 — both rows that carry the
`(40,40)` placeholder, so the snap put the cast at the look point — stood the character **behind a building** (0.28
visible, 1942 and 13682 hidden pixels, best of five orbit angles 0.27). `vis_gate` had passed them for months because the
old code skipped placeholder rows with `NO CAST STAGED` while the renderer drew a character there anyway. The renderer now
gives a placeholder mark **standing room**: when no angle clears 0.90 it walks the mark toward the lens in half-metre
steps and takes the first spot it can see, refusing anything past 95% of frame height and never touching an authored
mark. Shot 1: 0.28 → **0.98**; shot 5: 0.28 → **1.00**.

The lesson is the one item 15 taught, in a different place: **a number is only a measurement if the thing it measures is
in the frame.** An instrument that rasterises its own reference cannot tell you what it was pointed at.

## The systemic fix

One gate was missing, and nine of the thirteen defects above sit behind it:

**Test the assembly, not only the parts.** `test_all()` had 359 assertions across 50 modules and had never once
rendered a complete frame: clear, light, floor, wall, mesh, shade, emit, tonemap, encode. That is the path every film
goes through, and it was the only path with no test.

`src/wu_tests_y4m_7.c` now ends with the assembled-frame gate: a 48×36 deferred frame built exactly the way a
renderer builds one, asserted to be **lit** (mean in [25, 235]), **covered** (over 55%), and **deterministic**
(byte-identical when built twice). Four of the defects above — no light rig, forward/deferred, dropped floor, bad
matrix — fail it.

The remaining rule, learned the hard way and cheap to repeat:

> Render it and look at it. Every one of these was invisible in the numbers and obvious in the picture.
