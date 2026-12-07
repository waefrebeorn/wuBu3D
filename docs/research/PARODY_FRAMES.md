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

## Backlog (the rest of the corpus)

370 sampled frames, 2218 total. Next archetypes visible in the sheets: upside-down/rolled
action (16.4 s — `roll` field now exists), poster-in-hand insert (60.1 s — grasp + card),
logo bumper joins (circular vignette ×6 — title device gap), name/location cards on
introductions (Dalton, Brulee — titles device gap), deep-corridor toward-camera charge
(40.7 s), crowd-behind wide (29.5 s — `crowd` field exists), underwater bubble ECU (38.4 s
block — `uw` exists). Each batch: pick refs, author the shot through the devices above,
render side by side, keep what passes by eye, gate the bands.
