# THE FIFTY CRITICS — every frame, every time

A single broad question gets a broad answer, and broad answers are compliments. This is fifty narrow questions with
FAIL conditions and a measurement demand, so a frame review cannot end in "looks good" without fifty verdicts behind it.

Origins: critics 1–25 are lifted from domains that already have hostile checklists — game art and silhouette theory,
cinematography continuity, photography, colour theory, typography, animation's twelve principles, character-design
proportion canons, industrial visual-inspection defect taxonomy, medical/rigging joint QC, UX heuristic evaluation,
comics legibility. Critics 26–50 are derived from the skills in this library, one lens per skill, so the whole skill set
is applied to a still.

## Protocol

Run in **five batches of ten**, in order. For each critic answer exactly one of:

- `PASS` — and the measurement that proves it.
- `FAIL n` — where n is the severity 1 (cosmetic) to 5 (the frame cannot ship).
- `N/A — reason` — never blank.

Then: rank by severity, name the single worst, fix only that, re-render ONE frame, re-run the ten critics in that batch.
A batch is closed when every critic in it passes or is honestly N/A. Fifty verdicts per frame, five batches, one frame
at a time.

---

## Batch A — reads and reads wrongly (1–10)

1. **Silhouette (game art).** Fill the figure black on white. Ask: is the pose readable as a pose with no interior
   detail? FAIL if two limbs merge into one shape or the action cannot be named.
2. **Value grouping (game art).** Count the distinct values in the figure. FAIL if more than four, or if the shirt and
   trousers sit within 8% of each other in luma.
3. **Focal hierarchy (photography).** Where does the eye land first, second, third? FAIL if the first is not the face or
   the story prop, or if a background element is brighter than the subject.
4. **Edge control (illustration).** Walk the silhouette edge. FAIL on any hard 90° corner the design does not intend, any
   stair-step from too few segments, any 1-px fringe of background inside a body.
5. **Texture density (game art).** Is detail distributed by importance? FAIL if the pavement carries more variation than
   the face, or if any surface has noise where the others are flat.
6. **Scale cue (architecture).** Measure one known prop (door, bin, kerb, bench) against the figure. FAIL if the figure
   is more than 15% off the height that prop implies.
7. **Ground contact (industrial inspection: seating).** Is every touching object within 2 px of its surface, with a
   contact shadow? FAIL on any float, sink, or shadow without a caster.
8. **Light direction (cinematography).** Name the key's azimuth from the shadows. FAIL if two shadows in frame disagree by
   more than 10°, or a face is lit from two directions at once.
9. **Continuity (continuity checklist).** Against the previous frame of the same shot: wardrobe, props, crowd positions,
   light. FAIL on any change that is not authored motion.
10. **Screen direction and eyeline (cinematography).** FAIL if a figure looks off the frame edge it entered from without
    a cut, or crosses the 180° line inside a shot.

## Batch B — the body (11–20)

11. **Headroom and thirds (photography).** Measure space above the head. FAIL if under 2% or over 25% of frame height.
12. **Depth layering (cinematography).** Name foreground, mid, background. FAIL if any two layers share the same value,
    colour family and edge sharpness — they will fuse.
13. **Colour harmony (colour theory).** Count hues over 5% of the frame. FAIL above five, or if the subject's hue is
    absent from the environment and vice versa.
14. **Temperature consistency (cinematography).** FAIL if warm key and cool fill are mixed without a motivated source in
    frame (window, lamp, sign).
15. **Typography and captions (graphic design).** Contrast of caption against every background it crosses; safe area.
    FAIL under 4.5:1 against the worst patch, or if the caption's baseline cuts a knee, a hand or a face.
16. **Pose line of action (animation).** Trace the spine-to-limb line. FAIL if it is perfectly vertical and the shot is
    not a deliberate hold.
17. **Squash and stretch (animation).** FAIL on any limb that is dead straight through a moment of weight, or a contact
    pose with no compression anywhere in the body.
18. **Anticipation and follow-through (animation).** FAIL if the pose is a perfectly static neutral in a shot that has
    motion, or if secondary elements (coat, hair, bag) are frozen.
19. **Appeal (animation, principle 12).** Would a viewer draw this character from memory? FAIL if yes is not immediate.
20. **Proportion canon (character design).** State head fraction, limb-to-torso ratios, hand-to-head ratio. FAIL if any is
    more than 20% off the chosen canon for this style — and name the canon.

## Batch C — what is broken (21–30)

21. **Joint integrity (rigging QC).** Check shoulder, elbow, hip, knee, neck. FAIL on any gap, any interpenetration deeper
    than 20% of the joint's radius, or any cap visible through a body.
22. **Defect taxonomy sweep (industrial inspection).** Walk the ten classes: missing part, extra part, wrong part,
    misalignment, deformation, surface defect, colour defect, contamination, occlusion, dimensional error. One FAIL line
    per class found.
23. **Raster precision (industrial vision).** FAIL on any speckle, z-fight, dither cloud or aliased edge that is not part
    of the design — state the class and the pixel patch.
24. **Occlusion logic (3D).** Does everything that should be behind be behind? FAIL on any prop that renders over an
    object nearer to the lens.
25. **Narrative legibility (comics).** Cover the caption. Can a stranger say what is happening? FAIL if not.
26. **AI tells (skill: unslop).** Default gradients, symmetrical blandness, uncanny smoothness, placeholder geometry,
    three-tone shading used everywhere. FAIL once per tell found.
27. **Craft polish (skill: charles-polish).** Optical centring, consistent spacing, alignment of every prop edge to
    something. FAIL on any edge that is nearly-but-not-quite aligned.
28. **Motion plausibility (skill: ux-animation).** FAIL if the visible pose implies linear motion, a cut-off arc, or a
    hold with drift.
29. **Composition weight (skill: 2d-generalist).** Is negative space doing work? FAIL if the frame is centred and
    symmetrical without reason, or the subject is boxed in by props.
30. **Deformation quality (skill: pro-3d-animator).** FAIL on collapsed shoulders, candy-wrapper twists, or a hip that
    has lost volume in the pose.

## Batch D — the process (31–40)

31. **Identity at distance (skill: character-forge).** Downscale to 32 px. FAIL if the character is not identifiable by
    silhouette and colour alone.
32. **Voice (skill: humanizer).** Read the caption as writing: any phrase a machine would choose? FAIL on one.
33. **Token consistency (skill: design-md).** Are colours, spacings and stroke widths from a scale, or ad hoc? FAIL on any
    value that appears once.
34. **Exploratory QA (skill: dogfood).** Zoom 3×, crop each corner, flip the frame horizontally. FAIL if a defect appears
    under any of those three transforms that was invisible before.
35. **Negative controls (skill: devils-advocate-c-review).** Name the test that would FAIL if this change had done
    nothing. FAIL if no such test exists or it was not run.
36. **Evidence discipline (skill: systematic-debugging).** For every claim made about this frame, is there a measurement
    or a probe? FAIL on any claim that is an adjective.
37. **Regression (skill: test-driven-development).** List the defects fixed in the last five commits. FAIL if any is
    visible again in this frame.
38. **Asset hygiene (skill: codebase-inspection).** FAIL on any geometry drawn that cannot be seen, any prop scaled to
    zero and still submitted, any unused material.
39. **Rasteriser correctness (skill: cpu-renderer-engineering).** FAIL on any incorrect cull, sub-pixel crack, or
    degenerate triangle reaching the frame.
40. **Temporal continuity (skill: watch-video).** Same rig, same scale, same colour between adjacent frames of the shot.
    FAIL on any pop.

## Batch E — the whole thing (41–50)

41. **Cut rhythm (skill: songsee / audio).** Does the pose change land on the beat the cut implies? FAIL if every cut
    lands mid-motion with no punctuation.
42. **Reference fidelity (skill: media-fetch-and-deliver).** Against the reference image for this shot, name three
    specific matches. FAIL on fewer than three, or on any claim of fidelity without the reference open.
43. **Grounding (skill: grounded-citations).** Every claim about the outside world (how a car looks, how a door hangs) is
    cited or measured. FAIL on any remembered fact.
44. **Spatial plausibility (skill: maps).** Street width versus figure, kerb height, sightline to the horizon. FAIL if the
    street is under 4 m or over 20 m wide for this camera, or the horizon disagrees with the ground plane.
45. **Instrumentation (skill: hermes-agent).** When a pixel is ambiguous, can it be probed? FAIL if a verdict rests on
    guessing what a surface is when `WU_PICK` would say.
46. **Deliverable readiness (skill: powerpoint).** Could this frame carry a slide, a thumbnail, a poster? FAIL if it needs
    a caption to be understood.
47. **Notes captured (skill: obsidian).** Is the lesson from this fix written where the next run will find it? FAIL if the
    fix exists only in a commit message.
48. **Failure loudness (skill: blocked-page-recovery).** If this frame's pipeline broke, would it say so? FAIL if any stage
    can fail silently — a zero-byte file, an empty log, a NaN that reaches the framebuffer.
49. **Artifact hygiene (skill: disk-space-management).** FAIL if the loop left a file behind that is not a final image.
50. **Calibration (skill: baseline-benchmarking).** Against the previous accepted frame of the same shot, name the
    improvement and the regression. FAIL if the answer is "better overall" with nothing to point at.

---

## After the fifty

Only then: rank, name the worst, fix one thing, re-render one frame, re-run the affected batch. The fifty are not a
scorecard to complete; they are a search pattern for the next defect. A frame that passes all fifty is a frame that has
nothing left to find *by these questions* — which means it is time to write five harder ones.
