# Render pitfalls, learned the hard way

Short list of failures that cost a render each. Each one is a rule now.

## The binary's audio argument is an OUTPUT and it overwrites

`./thegreen out.y4m mix.wav` writes its **own** (silent) wav to the second argument. Passing the
real mix there replaces the mix with silence, and the master comes out at `mean_volume: -91.0 dB`
— the exact signature of a silent track (`-91` is digital silence, not a quiet mix).

The rule: the binary gets a scratch path for audio, and the mux uses the mix built separately.

```
ffmpeg -i voice.wav -i bed.wav -filter_complex \
  "[0:a]aresample=48000,aformat=channel_layouts=stereo,volume=1.0[a];\
   [1:a]aresample=48000,volume=0.40[b];\
   [a][b]amix=inputs=2:duration=first:normalize=0,alimiter=limit=0.92" \
  -t 28.11 mix_good.wav          # keep this name; nothing writes to it again
ffmpeg -i out.y4m -i mix_good.wav -map 0:v -map 1:a ... -af loudnorm=I=-14.8:TP=-2.1:LRA=11 out.mp4
```

Check the mix **before** the master: `mean_volume` around −20 dB, `max_volume` around −3 dB.
Verify the master afterwards too (this film: −19.1 dB mean, −2.1 dB peak).

`amix` weights must never be written as bare `weights=1 0.42` in a shell string — the space splits
into two filters and the mix comes out silent. Use `volume=` per leg and `normalize=0`.

## A new column at the end of the shot row breaks the tools

`plancheck` reads `want` as "the last number in the row". Appending a weather int made it read
`want = 0` and it reclassified eight correct cutaways as "behind the lens". Anything that adds a
field to `TOON_SHOT` must either insert it where the struct defines it **and** teach every
positional parser, or live in a parallel array. Weather lives in `TOON_RAIN[]`.

## A cutaway is not about the actor

An insert aims the lens at the object and inherits the previous shot's mark so story position
survives the cut. The actor is then off-axis by design. `plancheck` now skips the actor-in-frame
test when the look point is more than 1.5 m from the mark, and prints `cutaway`.

## Props in front of the actor are not props

The platform furniture was first placed on the camera side of the mark (fence at z 3.62 with the
lens at z ~6): the fence crossed the character's legs in every shot. Everything on the platform
sits at the track edge (fence z 1.34, board 1.86, bench 1.92) so it frames him instead of
hiding him. The camera side of a mark stays empty.

## The engine writes the film; /tmp writes the frames

A 720x1280 film y4m is ~2.33 GB (843 x 2,764,800 B). Render intermediates belong in `/tmp`;
masters belong in `/opt/data/work/renders/`. A `/tmp` at 98 % shows up as
`Error opening output files: Numerical result out of range`, which reads like a codec bug and is not.

Render cost with rain and props: 272 ms/frame when the box is idle, 480 ms/frame with one other
ffmpeg alongside, 1106 ms/frame with two. This box has one effective core; do not run two renders.

## Identifying what is in frame: subtraction, not speculation

A large dark mass behind the actor's head in the wides survived four guesses (shelter canopy, shelter wall,
timetable board, locomotive) and one honest conclusion: it is none of them, and it is still not identified.
The method that got there is worth keeping, because guessing cost four renders:

- render the frame once with default settings, then once per candidate with that piece suppressed
- compare the two frames; if the mass survives, the candidate is exonerated
- the gates used are `WU_HIDE_SHELTER`, `WU_HIDE_BOARD`, `WU_HIDE_TRAIN` (env, default 0, no effect on a
  normal render)

Next time: gate every set builder at once behind one `WU_HIDE_ALL` to confirm the mass is set geometry at
all, then bisect. Four sequential guesses is slower than one bisection.

Also: the caption is placed by `y0`, which is the **top of the text box**, not its baseline. A 0.545 lane
renders glyph centres at ~0.62 — the reference band. Reading a rendered frame and calling it "too low"
without that in mind produced three changes that altered nothing.

## The dark mass was the locomotive cab, and the test that "cleared" it was broken

Four suppression renders said the mass behind the actor's head was not the shelter, not the board, not the
train. It was the locomotive cab. `WU_HIDE_TRAIN` only wrapped the **two-train** branch
(`if (g_rail_two) { ... }`); shot 6 takes the single-train branch, which called `rail_train()` unconditionally.
A gate that covers one of two branches produces a confident false negative.

The fix that worked was not more detail but placement: the cab sat at the actor's own x, so it was always
directly behind his face. Moved 2.2 m along the platform (`tx + 2.20f`) the train still reads as "at the
platform" and the head is clear. The boiler tint also went from (0.52, 0.48, 0.44) to (0.66, 0.62, 0.56) so
it reads as painted metal in shade rather than mud.

Two more lessons from the same hunt:

- **A lit window is not a bright window.** The cab windows as `tex_quad_emit` at (0.62, 0.55, 0.34) rendered
  as a glaring yellow panel. `emis` is an accumulation buffer; window glass at night is *shaded* warm glass
  and belongs in `tex_quad`.
- **Count the draws before bisecting geometry.** `WU_DRAW_LOG=1` prints every `film_street_box_quads` call
  with its index and centre. Measured by differencing run lengths: **1 frame = 296 draws, 2 = 370, 4 = 518**,
  i.e. a *marginal* 74 draws per frame and a fixed ~222 before the loop — the startup reframe previews
  ("autofix shot N") build the set to evaluate candidate angles, then the film renders it once per frame.
  So the set is built **once per frame**; there is no per-frame 4x to reclaim. The 222 startup draws are
  wasted geometry work, not wasted frames, and they cost seconds, not minutes.

## Where the caption actually gets placed

`toon_titles.c` sets `y0 = 0.545` (the reference band) and then, if the figure overlaps that band, **overwrites
it**: below the feet (`subj_bot + 0.06`) or above the head. Editing the 0.545 or the 0.815 default therefore
does nothing on any shot with a body in it — `WU_CAP_DEBUG` printed `y0 0.835 (final)` on frame 760 while the
default was still 0.545. Two "fixes" were wasted on the wrong line for exactly this reason.

Measured consequence: on a full-body two-shot the word landed at y0 0.83, i.e. a burn-in at the bottom edge.
Every measured reference short keeps one band across the body at 0.62-0.72 and lets the outline do the
legibility work. The rule now holds the band when the figure fills the frame (`subj_bot - subj_top > 0.55`),
and still steps aside for a figure that occupies only part of the height.

Print the **final** value when debugging placement, not the default.

## Tints above 1.0 clip, and an insert is where you find out

Two surfaces sat at **2.6** (timetable paper) and **2.4** (canopy pendant glass) — values above 1.0 in a shaded
format. In a wide they looked like "bright", which is why they survived; the moment an insert framed them they
became flat orange rectangles filling a third of the screen. The contact sheet is what caught it: four tiles of
solid orange with a caption on top.

Rules that came out of it:
- paper is ~0.70, not 1.02 and never 2.6; the lamp does the brightening
- a visible source is ~0.8-0.9, not 2.4; anything above 1.0 in an accumulation buffer is a light, not a surface
- **judge tints at insert distance, not at wide distance** — that is where the film actually cuts to them

Two inserts also aimed at empty air over the track (`look (-3.3, 1.4..1.5, -0.72)`, where a train would be if
one existed in that shot). They now point at the bench slats and the timetable board, so every insert has an
object in it.

## Captions: two words, and the file the builder wants

- `--words` expects **timed** words (`0.000 0.199 THE`), i.e. `work/<film>/words.txt`. Passing the plain word
  list (`words_plain.txt`) makes `load_words_file` return 0 and prints "gave no words to any line". Measured:
  the generated word table is byte-identical either way, so the warning was cosmetic — but pass the timed file.
- Captions were one word at a time, which reads staccato. `film_word_window()` now returns the word being
  said **plus the next one** when they are spoken back to back (< 0.20 s apart), so the screen holds a phrase
  ("wait on", "got on") and advances it, which is what the reference shorts do.
- Debug the caption with `WU_CAP_DEBUG=1`: it prints `word_n`, the time, and the exact string handed to the
  title drawer. Without that print I edited two other functions that never run for this caption path.

## The rain was silent, and the fix was measured rather than heard

Measured on the mastered mix: the wet half carried **less** high-frequency energy than the dry half
(-38.1 dB above 4 kHz against -37.0). The streaks were drawn and nothing was under them.

`tools/rain_synth.c` (C11) synthesises the bed: band-limited noise (400 Hz .. 5 kHz), two slow gusts, and
sparse droplet transients on a 0.087 s grid, all driven by an xorshift seeded from the sample index so a
re-render is byte-identical. It is mixed in only from the first rainy shot (t = 17.90 s, the start of shot 11
in this cut) with a 1 s fade.

After: **dry -36.6 dB / wet -29.8 dB above 4 kHz** on the master, i.e. +6.8 dB of rain where there was none,
with the dry half unchanged. That is the check to repeat on any weather cue: a weather key that only changes
the picture is half a cue.

## Loudness: single pass misses the true-peak target, two-pass linear holds it

Single-pass `loudnorm=I=-14.8:TP=-2.1:LRA=11` mastered at **-1.8 dB peak** — 0.3 dB over its own target,
because one pass has to guess the gain before it has measured the material.

Two-pass, feeding the measured numbers back and asking for linear gain:
`loudnorm=I=-14.8:TP=-2.1:LRA=11:measured_I=-14.42:measured_TP=-0.36:measured_LRA=2.40:measured_thresh=-25.32:offset=0.17:linear=true`

Result on the same y4m+audio: **I = -14.9 LUFS, peak -2.0 dB** (both within 0.1 of target), rain still +6.8 dB
above 4 kHz in the wet half. The measure pass is one cheap ffmpeg run over the mix; always do it.

## The yellow square was a window drawn into the emissive buffer

A hard saturated yellow rectangle (measured **(255, 204, 0)**, ~77 px at 180 px wide) appeared beside the actor in
about half the shots, at different screen positions. Four guesses were wrong: the pendant glass, the lamp glass, the
bench arms, the timetable paper -- changing each tint left the pixel count unchanged.

What found it, in this order:

1. `WU_HIDE_A_PROPS` and `WU_HIDE_A_SIG` both cleared it, but every early `return` in the set function cleared it
   too, including probes placed *before* the object. That pattern means "a later pass", not "this object".
2. `WU_NO_GLOW=1` (gate on `glow_add` in `film_post.c`) cleared it: **77 px with glow, 0 without.** So it was
   bloom, not geometry, and no amount of retinting geometry would have moved it.
3. Then the emitter list shrank to one: gating the shelter window quad gave **77 -> 0**.

Cause: the window was drawn with `tex_quad_emit`, which writes into the emissive accumulation buffer only. It never
rendered as a window; it rendered as a bloom slab. A lit window is a *surface*: `tex_quad` with a warm tint
(0.62, 0.50, 0.30) now.

Rule: **`tex_quad_emit` is for things that emit light, and anything drawn with it that has no matching glow will be
seen as a floating slab of its own colour.** Glow gain also dropped from {1.5, 0.95, 0.92} to {1.10, 0.80, 0.82},
which keeps a lens halo without clipping warm surfaces to flat amber.

Debug gates now in `film_street.c`: `WU_HIDE_A_WIN`, `WU_HIDE_A_LAMPS`, `WU_NO_GLOW`, plus the earlier subtraction
gates. Keep them; they are what turns a five-guess hunt into a two-step one.

## `#ifdef` on an array is testing a variable, and it bit twice

The rain never compiled in because `#ifdef TOON_RAIN` tested a variable. The chalk mark then did the same thing:
the header contained `static const int TOON_CHALK[15] = {...}`, the renderer's `#ifdef TOON_CHALK` was false, and
the whole feature compiled out **silently** -- the only symptom was a frame with no mark in it.

Rules that came out of it:

- Emit a MACRO (`#define TOON_HAS_X 1`) beside any `#ifdef`-tested array, and test the macro.
- A property call must not be nested inside another feature's guard. `film_set_mark` was inside
  `#ifdef TOON_HAS_RAIN`, so a dry film could never set it. Order: one guard per feature, never nested.
- Prove the flag reaches the renderer with a debug print (`WU_MARK_DEBUG` prints `set 3 g_woods_mark 1`) before
  judging the picture; "not visible" and "not executing" look identical in a frame.
- A prop drawn in world axes on a **rotated** instanced mesh ends up half inside the geometry. The trunks are yawed
  per index, so the mark has to be placed in the trunk's own basis; axis-aligned quads gave a single hairline.
- Judge a prop at the distance the film actually cuts to it: a 24 mm slash was three pixels and invisible, 45 mm
  reads. Same lesson as tint clipping, different axis.

## Every body in every shot faced the lens, because the yaw was a literal

`filmc` wrote the shot table with `0.050f` typed directly into the format string, so `ayaw` was 2.9 degrees for
every actor in every shot of every film. Body orientation was not authored, it was a constant -- and the complaint
"it's just panning around a face" is the visible consequence: the camera moves, the actor does not.

Now: a `"yaw"` key in degrees on a shot, emitted as radians (the 0.050 default keeps existing films byte-identical,
which was verified by regenerating `thegreen_script.h` and diffing: only the chalk array was added).

Measured, one frame of THE MARK, three forced yaws through `WU_FORCE_YAW`:

- 0 deg -- frontal, both eyes and the whole face plate
- 90 deg -- profile, the body is a narrow edge and the face is gone
- 180 deg -- the back of the head, no face

So the rig really does turn, and a shot can be staged as a profile. Two constraints on authored yaw:

- `toon_yaw_to_lens` flips any body more than ~99 degrees off the lens back to facing it (it exists because a
  talking back-of-head reads as a blank skull), so authored yaw lives inside +-95 deg.
- The correction is applied per frame *after* the shot's yaw, so it will silently undo a staging that points away.
  If a shot must show his back, he must not be the talker -- or the rule has to learn about intent.

### Yaw had to become lens-relative

Authoring yaw as a **world** azimuth did not survive `toon_yaw_to_lens`: the correction flips a body back to facing
the camera whenever it points more than ~99 deg away, so with the camera orbiting per shot, a world yaw of 68 deg
was away from one lens and toward another. Rendered and read: fourteen of fifteen tiles identical, one profile.

The first fix attempt (author the world angle) produced what looked like a bug in the rig. The rig was fine:
`WU_FORCE_YAW=0/90/180` on one frame gave frontal, profile, back-of-head. What was wrong was the **frame of
reference**. Yaw is now an offset from the direction of the lens:

```
lens_yaw = atan2(eye.x - mark.x, eye.z - mark.z);
ayaw     = toon_yaw_to_lens(lens_yaw + shot->ayaw, ...);
```

0 = facing the camera, 90 = profile, -60 = three-quarters away. Old films are unaffected in intent (their 0.050 rad
now means "0.050 rad off the lens" instead of "0.050 rad off world +z", which is what the correction was already
trying to force).

Craft note for the document: a three-quarter (25-45 deg) reads as a character who is *in* a place. A true profile
(90) flattens the body to an edge and, on this rig, hides the face -- it is a shot for walking out of frame, not for
a line.

### The lens could not go above or below eye level

`cam_at` derives the eye height from the lens distance (`1.02 + 0.10 * d`, capped at 1.55 m), so **every character
shot in every film sat between 1.1 and 1.55 m** -- the camera orbited the subject and never went over or under him.
That is why a film could have fifteen different angles and still feel like one shot.

An authored `eye_y` now overrides the derived height on character shots (it already existed for inserts). Measured
on four frames of THE MARK: 2.10 m reads as a down-angle with ground behind him, 0.95 reads as a kid-level low,
1.50 is eye level, 2.50 is a steep high wide.

House rule that survived: `plancheck` still vetoes a figure under ~1/3 of frame height, so "wide" has a floor --
express a wide by height and angle, not by shrinking him out of the frame.

## The mark: proven by baking the colour red, not by looking at it

Six versions of a chalk mark on a trunk produced frames with no mark in them, and each time the fix was a guess:
world axes, the trunk's own basis, four faces, staggered depths, a texture swap, a quad-to-mesh rewrite.

What ended it was a probe that cannot be misread. The chalk colour was baked **red** in the mesh and the frame
scanned for red pixels: 50 pixels in one run at x 209-258 -- the mark had been drawing all along, and the pale bar
being read as "the mark" was mostly a bark highlight plus, at some settings, one of the slashes.

Two consequences, both measured:

- `tex_quad` is inert in this set's draw path. A magenta probe quad two metres across, straight in front of the
  lens, produced **zero** magenta pixels at frame 400 while the block was provably executing (`WU_MARK_DEBUG`
  printed `g_woods_mark 1`). The mark had to become a mesh drawn beside the trunks.
- Placement matters more than size. The same 60 mm box renders at local x -0.13 and draws **nothing** at x 0, at
  z 0.341/0.352 either side of the bark face. Until that is understood, the mark is authored where it is known to
  land and the value is left with a comment saying so.

Rule for the next prop: prove the object exists in the frame by pixel count of an impossible colour, then judge how
it looks. Looking first cost more renders than every other defect in this document combined.

## The aim solver does not know what a cutaway is

The camera is corrected after it is placed: if the subject is outside the middle
band of the frame, the lens is yawed about its eye until he is inside it. An insert
has no subject in frame *by construction*, so that solver is guaranteed to fire on
it — it turned the sign board's cutaway from 6 m onto the boy standing between the
lens and the wall, at the cutaway's own distance. The eye was right in the header
(`plancheck` printed `aim (-0.60 1.15 -3.50) from 2.47 m`) and the frame was a
portrait of him 2.47 m away.

`toon_lens.h` already refuses to reframe an insert (`if (insert) return 0.0f;`,
with the tag-insert chest crop as the evidence). The aim solver in `toon.c` needed
the same guard and did not have it: `if (!ins && !(aim && aim[0] == '0'))`.

Two consequences worth writing down:

- A cutaway's framing is entirely the writer's. Nothing downstream rescues it, so
  `insert_h` and `ang` must be solved together: at 3.6 m from a 2.8 m board the
  word is cut off, at 6 m it is legible, and the angle has to put the lens on the
  same side of the room as the board — 40 deg put the lens 0.8 m from the wall,
  14 deg put it 5.8 m inside the room where the actor is behind it, not in front.
- `plancheck`'s "from N m" is the eye-to-look distance, not the distance to the
  board's surface, so it reads 0.11 m for a shot that draws a full-frame board.

## Three motion sources in one camera path, and how each was found

A still shot of THE LONG WAY, actor and set hidden (`WU_HIDE_ACTOR=1`, `WU_HIDE_ALL=1`), rendered at 10% and 90%
of its length, differed by 22,411 of 25,600 bytes in a 160x160 corner. Three separate causes, in order of size:

1. `toon_motion_dial()` returned **5.0** by default: a truck of `0.12 * 5 * distance * (u - 0.5)` on every shot --
   half the camera-to-subject distance -- plus a 2.7 s and a 3.9 s sway. Now **0**: the camera is locked unless a
   shot asks for it. `WU_MOTION=<n>` restores the old behaviour exactly.
2. `toon_lens_at()` pushed `0.02 * distance * u` forward on **every** shot, not scaled by the dial at all. A push is
   a move; it now rides the same dial.
3. What was left is not the lens. Measured by row profile: with set and actor hidden the steepest gradient sits at
   row **993** at 50% and row **993** at 98% of the shot -- identical -- while at 2% it sits at row 754 with three
   times the strength. The frame is locked from mid-shot on; the early difference is the shot's own fade/ramp.

### The lesson

The dial had been raised to move a frame-difference statistic toward the references. That bought the metric with the
one kind of motion the references do not have: what moves in them is the performance, not the lens. A drifting camera
over a statue scores higher than a locked camera over a walking actor, which is why the films looked like "a camera
panning around a guy talking" while the numbers said they matched.

### Diagnostics this added

`WU_HIDE_ACTOR=1` renders the film with no figure. Without it every motion question was a guess: a still shot moved,
and nothing could say whether the camera or the actor was responsible.
`tools/wubu_selftest.sh` compares rendered frames for STATIC / WALK / WORLD / RAIN. Its header parse was wrong at
first (splitting rows on `{` reported all 16 shots as walking); flatten the braces and index the fields instead.
