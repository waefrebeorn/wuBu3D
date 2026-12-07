# Parody frames — learning framing from the whole-series recap corpus (2026-12-07)

Source skill: the user-supplied recap (`video_08c886115eaf.mp4`, 74 s, 2218 frames, 915 cuts
at scene>0.15 — see BLOCKING.md). Working assumption, per the user: **every frame in the file
is a good frame** — it survived a series' worth of episodes into a recap. So the file is a
framing corpus: slowly reconstruct its frames in our renderer ("parody frames"), compare
side by side, and keep the parameters that reproduce the archetype. Style/likeness is not the
test; camera height, distance, crop and subject placement are.

Corpus extraction: frames at 5 fps (370 frames) in `/opt/data/cache/scratch/onepiece_blocking/frames5/`
(scratch, not repo); reference thumbnails below cite those indices. The full 2218-frame set is
the backlog — batch 1 covers the eight archetypes the recap repeats most.

## Batch 1 — eight archetypes (`tools/parody_script.h`, host `parodyfilm`)

| # | Archetype | Reference (t, what) | Our device | Verdict (by eye, side-by-side) |
|---|---|---|---|---|
| A1 | Face-fill ECU, direct address | ~18.2 s, face fills frame cropped forehead/chin | `head_frame=1, head_fill=0.80` (native head solve, last writer) | **PASS** — face fills frame, cropped top/bottom |
| A2 | Worm's-eye, subject small high vs sky | ~13.9 s, figure atop crow's nest, sky dominates | insert (`want=-1`), low lens (y0.18) pitched up 30° | **PARTIAL** — sky-dominant small subject ✓; the mast/structure and tiny-on-top scale don't exist in the city set (no elevated staging surface in the record) |
| A3 | Over-shoulder FG + subject beyond | ~50.0 s, FG figure right, face beyond | two-shot (`pose_b=1` skips solver) + insert; B back-to-lens FG | **PASS** — cropped FG right, subject beyond left (wider than the ref close-up) |
| A4 | Torso fragment, no head | ~21.6 s, chained torso fills frame | insert, chest-height lens | **PASS** — headless torso fills frame |
| A5 | Eye-band extreme fragment | ~68.6 s, eyes cropped at both edges, nose centre | insert lens on the eye line (y1.76), 0.41 m out | **PASS** — white eye shapes cropped at both edges flanking the nose |
| A6 | Wide establishing, subject tiny | ~39.6 s, volcano facility wide | insert wide | **PASS** — environment dominates, subject tiny centre |
| A7 | Profile duo facing, cropped by edges | ~34.4 s, two profiles meet eye-to-eye | two-shot + insert, duo ±0.38 m | **PARTIAL** — both profiles present facing, heads visible; wider/looser than the ref's intimate crop |
| A8 | Back-of-head FG + subject beyond | ~19.2 s, back FG bottom, looming figure beyond | two-shot + insert; A back to lens FG, B beyond shoulder | **PASS** — back-of-head FG (hair visible), second subject beyond the shoulder |

`parody_gate` (in `make check`) renders all eight and measures framing bands on the shipped
pixels: A1 centre skin 0.659, A2 top-third sky 1.000, A3 FG-red 0.887 / beyond-teal 0.386,
A4 top torso 0.833, A5 edge whites 0.963 / nose 0.708, A6 subject fraction 0.163,
A7 duo edges 0.571/0.875, A8 hair 1.000 / corners 0.537. Bands set from measured values with
margin; a camera-solver change that reframes a shot fails the gate.

## What batch 1 taught (the actual framing lessons, as parameters)

- **The solver is the enemy of authored fragments.** Aim-by-measurement, feet-descent, autofix
  and the size ladder all pull toward whole-subject framing. The escapes are native devices:
  `head_frame` solves (last writer wins), `want<0` inserts (aim/autofix/descent all skip),
  `pose_b>0` two-shots (reframe solver skips). A fragment shot must declare itself one of
  these or the lens system will "fix" it back to a portrait.
- **Mark semantics bite:** A walks (ax,az)→(bx,bz); B stands at (cx,cz); (40,40) is a
  placeholder that snaps B a shoulder-width from A *in frame*. Parked B = an authored mark
  past the set edge (-12,-12). (Measured: wrong semantics put A at (-4.4,-4.4) and B on the
  look point in every shot.)
- **Portrait width is the constraint:** at 2 m with fov 42 the frame is ~0.9 m wide. The
  recap's landscape crops (duo at ±0.85 m, torso filling width with background corners)
  need the subjects pulled in or the lens pulled back — the crop *edges* are what carry the
  archetype, and in portrait they arrive sooner.
- **Screen side is world -x on a -z lens** (measured on A3): FG-right means +x here... no —
  measured: B at world -x rendered screen-left on the v4 lens; v6 put FG at +x and it landed
  screen-right. Trust the still, not the intuition.
- **Feet-descent crops heads** on any non-insert two-shot: it lowers the aim until feet enter
  the frame, pushing heads out the top (measured on A7/A8 v5). Inserts (want<0) skip it.

## Batch 2 — roll, corridor stack, crowd ranks, underwater, boots (2026-12-07)

| # | Archetype | Reference | Our device | Verdict (by eye vs true ref frame) |
|---|---|---|---|---|
| B1 | Inverted falling figure | ~16.37 s (frame 491), tumbling against white | `roll=165` insert | **PASS** — whole frame inverted, head-down figure |
| B2 | Corridor charge, telephoto stack | ~40.7 s, faces stacked charging the lens | far lens (fov 24 at 12 m) + `crowd=48` ranks behind walker (P_WALK toward camera); batch 5 surge, batch 9 walk cycle | **PASS** — stacked ranks surge and walk (0.45–0.70 m/s, phase-matched stride; debug wph verified charged vs static) |
| B3 | Elevated ranks from behind | ~29.1 s (frame 873), fortress ranks over-the-shoulder | `crowd=64`, elevated wide | **PASS** — ranks recede in ordered lines under the lens |
| B4 | Underwater bubble-helmet scream | ~35.1 s (frame 1054), screaming faces in bubbles | `uw=1` + head solve ECU + bubble stream | **PARTIAL** — uw murk + bubbles + ECU compose ✓; no helmet dome, no scream expression (cast/prop gaps) |
| B5 | Dangling fur-trim boots | ~5.3 s (frame 158), legs only toes-down over grass | insert low lens on legs | **PARTIAL** — legs-only crop ✓; planted not dangling, white shoes not fur-cuff boots |

Gate bands (measured): B1 bottom sky .273, B2 walker .190 / crowd .414, B3 ranks .331,
B4 teal murk .299, B5 no-skin-top .004 / dark legs .788.

**Crowd field was dead — fixed.** `film_set_crowd(sh->crowd)` sat under `#ifdef TOON_HAS_CROWD`,
a macro no script header in the tree defines, so the authored `crowd` field compiled out in
every film and only the `WU_CROWD_N` env override ever drew ranks (crowd_gate measured the env
path). Same silent-ifdef class as `TOON_VIS_INS`. The call is unconditional now (zero draws
nothing; twobit regress byte-identical after the fix — no shipped table sets crowd>0), and
`film_set_crowd` moved to the public door in `film_sets.h`.

Research sequestered: telephoto compression is a *distance* effect — walk the lens far back
and crop long; layers along the axis stack (screenweaver/melies/toolsforfilm). Dutch roll is
a rare, motivated energy marker (Auteur arXiv: DA axis none/±10°/±25°; productions warn a
tiny tilt reads as a levelling mistake) — our `roll` field + corpus B1 (165°, the anime
extreme) bound the range.


## Batch 3 — location/name cards (2026-12-07)

Research: broadcast lower-thirds sit in the bottom third inside the 5% title-safe margin,
hold ~3 s (read twice; +0.6 s/word past five), arrive in <1 s and leave faster, name 20–30%
larger than the subtitle, never cover a face. Anime cards (TitleCardMaker): unobtrusive
lower-left/corner text over a subtle gradient plate for legibility.

Device built: `loc` / `loc_t0` / `loc_dur` shot fields (canonical append, all headers +
builders), `toon_hud_loccard` (dark plate, gold rule, white name + smaller subtitle, bottom
edge at 92% of frame height, fade-blended), routed through `toon_titles_draw` with the
fast-in/slower-out timing above. Default hold 3.0 s when `loc_dur` is 0.

| # | Archetype | Reference | Verdict |
|---|---|---|---|
| C1 | Location card on a wide | frame 1602, Brûlée's Mirror World: thin ornate light box, bottom-centre, over an establishing shot | **PARTIAL-PASS** — boxed two-line card bottom-centre on a wide ✓; ours is a dark plate where the ref is a light ornate box |
| C2 | Name card on an ECU introduction | frame 1554, Dalton: bare white two-line text at the very bottom edge over a shouting close-up | **PASS (device)** — ECU + two-line name/title card low ✓; ours boxed where the ref is bare text (legibility trade, documented) |

Gate (measured): C1 plate-dark .798 / text-white .140; C2 .749 / .070; no-card control (A6
bottom band) .031 — clean separation.

## Batch 4 — logo bumper joins (2026-12-07)

Research: an iris boundary *travels* (silent-era mask opening/closing on a point); a vignette
*holds still* and darkens corners. The recap's bumper is the second: measured on frames
630/668/698/700 — picture inside a circular mask cropped by the frame edges, black only in
the corners, small gold logo in the top-left black corner. Anime title cards likewise sit on
clean background space (sky/wall) added as a text layer in post.

Device built: `bump` / `bump_t0` / `bump_dur` fields; `toon_hud_bumper` darkens outside a
soft-edged circle (R from frame width ×0.62 so the circle crops at portrait edges, as in the
wide refs) and screens the title in by luminance mask, small at top-left (5%, 4.5%). Default
hold 2.0 s. D1 verdict **PASS**: circular mask cropped by edges + top-left title vs frame 668;
deltas: plain white type vs the gold logo lettering, our circle's soft edge wider.

Gate (measured): corners-dark 1.000, title-whites .053, no-bumper control corners .002.

## Batch 5 — crowd charge motion (2026-12-07, B2 upgrade)

Research: free-flow walking speed 1.2–1.5 m/s; at crowd densities of 4 people/m² speed
collapses below 0.5 m/s (NPTEL pedestrian studies; WA event guidelines). A packed charge
sits between: implemented 0.45–0.70 m/s per figure (hash-jittered), capped at 2.4 m of
travel, queue mode exempt, `WU_CROWD_STATIC=1` freezes for measurement renders. Figures
the surge carries through the lens plane (view z < 0.9 m) are skipped, not drawn.

Evidence: debug depths at B2 local 0.9 s — fig0 depth 1.00 static → 0.60 surged (≈0.45 m
at 0.5 m/s × 0.9 s); early→late stills show walker + ranks advancing and occluding the
midground car by shot end. B2 verdict upgraded PARTIAL → **PASS with note**: the charge
reads; the crowd still stands (massing figures have sway/breathing, no walk-cycle legs —
a cast-level gap, not a placement one). `crowd_gate` still passes (its renders sit early
in their shots).


## Batch 6 — held-poster insert (2026-12-07)

Research: a hand insert is a legibility-first ECU on hand+object, typically faceless,
framed tight with the prop cropped by the frame; wanted posters stack WANTED (largest,
top) / DEAD OR ALIVE / framed portrait / name / REWARD (large, foot) inside a double border
on aged paper (#F4E4C1 family).

Device: `poster_on` field + `film_gag_poster` (painted tile: aged paper, double border,
silhouette-plate portrait with hair/eyes/mouth cues) staged upright in the lead's cradled
hands (P_CARRY), `WU_POSTER_TEST` override. E1 vs frame 1801 **PASS with notes**: poster
fills ~95% tilted 12° (camera roll), cropped on all sides, headline/portrait/name/REWARD
in frame — the half-cropped reward amount mirrors the ref's own bottom crop. Deltas: the
portrait is a minimal icon plate against the ref's painted portrait, and the red fingertip
over the front edge is absent (fingers sit behind the card; fingertip-over needs the grasp
solver on a card collider).

Gate (measured, predicate from sampled pixels — paper (255,255,166), plate (205,169,0)):
fill .700 vs no-poster control .099; headline ink .307.

**Corpus backlog cleared**: batches 1–6 built every queued archetype from the recap study
(fragments, roll/flash/FG, crowd + charge, underwater, cards, bumper, poster). Remaining
work is refinement of the noted deltas, not new devices.

## Batch 7 — poster grasp refinement (2026-12-07)

Research: holding a thin card is a precision pinch / lateral prehension (grasp taxonomy
#9/#23, CMU): thumb pad opposed on the front face, fingers behind. The poster now registers
as a yawed GRASP_BOX before actors draw, so the cradling fingers solve against the paper
instead of through it.

Measured while placing it: CARRY hand joints sit at (pa.x, world y≈0.92, pa.z) — inside the
torso depth. The card therefore stages at the torso front surface (pa + fd*0.14, y+1.12):
at fd*0.34 it floated a hand's-width in front of the fingers; at fd*0.04 the torso mesh
occludes it. At the surface the solver reaches contact (thumb curl 0.06 at fd*0.04,
measured) but fingertip-over-the-front-edge still does not read with the symmetric
two-hand cradle — recorded as a measured negative; a one-hand lateral grip pose is the
remaining step. E1 gate unchanged PASS (paper .506, headline ink .201).

## Batch 8 — one-hand hold pose (2026-12-07)

Research: displaying a flat card one-handed is the lateral/key pinch (taxonomy #16:
adducted thumb against the index side, thin card) or extension grip (#18: flat piece
between thumb and finger pads, all five touching).

Built `P_HOLD` (enum append): static insert pose, right arm pitched forward-up, held
still (the prop carries the beat). Measured traps worth sequestering:
- `cast_joint_centroid` AND `cast_joint_now` both report bind-pose positions for arm
  joints (identical at pitch −0.95/−1.30/−1.90) — the drawn sleeve follows the
  `arm_pitch` drives, so FK prints cannot locate the drawn hand; measure by eye + gate.
- The rig overlay snaps dots to the visible surface (zb−0.03), so overlay spheres over
  the poster never proved the hand was in front of it.
- Drawn hand lands at waist height (world y≈0.92 at pa): the card staging lowered to
  pa + fd*0.09, y+0.90 so its bottom edge rests at the fingers, front face behind the
  fingertip reach. Fingers behind the card is the lateral grip's correct anatomy from
  the front; thumb-over-front still does not read at insert scale (measured negative,
  unchanged). E1 framing now headline+portrait full, reward cropped at the bottom edge
  exactly as the ref crops its own lower text. Gate: paper .680, headline ink .070.

**Addendum (same day, pose_a fix)**: E1 originally used `.post` (the post field) instead
of `.pose_a`, so batches 6–8's poster shots actually ran STAND — the framing/gate numbers
above are STAND numbers. With `.pose_a = P_HOLD` corrected, the raised blocky sleeve
crosses the insert centre at every pitch tried (−0.55/−0.85/−1.30: paper .352–.487 vs
.680 standing) — a measured tradeoff: the sleeve is too large for this insert. E1 stays
STAND (gate .680/.070 restored); P_HOLD remains available for wider framings where the
arm does not occlude the prop.

## Batch 9 — crowd walk cycle (2026-12-07, B2 note resolved)

Research: comfortable gait cycle ≈1.03 s, 117 steps/min, stride 70–82 cm (Murray et al.
via VA gait monograph); cadence scales with speed (94 steps/min slow → 127 fast, children
gait study). The massing figures' leg boxes already support a phase (`walk_ph`: ±0.17 m
alternating offset = a drawn 0.68 m stride); they were called with phase 0.

Wired: each surging figure's phase now runs at its own surge speed (ω = 2πv/0.68, so feet
match ground speed instead of skating), hash-offset per figure; arms counter-swing in
antiphase inside `npc_at` (zero effect when standing, so static figures are unchanged).
Static/queue figures keep phase 0. Verified numerically (debug print): charged wph
2.08/5.61/9.17 at spd .45/.57/.69 vs static 0.00/0.00/0.00. Honest limit: at crowd
distance the fore-aft swing foreshortens in front/elevated stills — it reads in motion,
not in single frames (same class as the batch-5 surge). B2 note resolved: the ranks now
walk their charge.

## Batch 10 — dangling-boots seat

Built toward B5's remaining delta (dangling, fur-cuff boots): `P_SIT` pose (90-90 seat via
`cast_leg_ik` ankle target — the gait solver's own path; manual hip/knee pitches left the
drawn legs straight), `sit_on` root raise + ledge box, fur-cuff boot boxes at the drawn tips.

Measured negatives on the way (sequestered):
- Shot field is `pose_a`, not `post` (E1/E2 silently ran STAND through batches 6–10 until
  a dump print proved no pose=9 ever reached the pose function).
- Manual hip/knee pitches do not pose the drawn legs (both sign conventions, dump-verified
  joint pitches, legs straight); `cast_leg_ik` (segment-ending-at-joint topology, offsets
  not cumulative) is the working path.
- FK ankle/sole ≠ drawn tip when seated (FK at ledge-top height, drawn shin hangs 0.45
  below it — bootdbg print). Boots are therefore staged pa-relative at the measured drawn
  tip (same lesson as the poster's hand staging): dark boot + pale cuff boxes just in front
  of the ledge face, feet free above the ground shadow.

Verdict vs ref frame 158 (pair by eye): seated dangle ✓, knees at ledge edge ✓, dark boots
at the tips with pale cuffs above ✓, feet free ✓ — **PASS as device** (blocky boxes vs
rounded fur boots is the style delta, not the test). Gate: `E2 boot dark at tips > 0.22`,
A6 control `< 0.20`, in `parody_gate`.
## Backlog (the rest of the corpus)

370 sampled frames, 2218 total. Built: batches 1–6 (2026-12-07) — archetype fragments,
roll/crowd/underwater/boots, surge, location/name cards, logo bumper, held poster. The
queued backlog is cleared; what remains is refinement of documented deltas (portrait
painting, fingertip-over-edge grasp, walk-cycle crowd legs). Each batch: pick refs, author
the shot through the devices above, render side by side, keep what passes by eye, gate the bands.
