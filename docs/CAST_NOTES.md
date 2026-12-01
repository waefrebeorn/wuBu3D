# Cast: what was wrong, and how each fix was proven

Written after a run of five wrong diagnoses in one sitting. Every entry names the
instrument that settled it, because the instrument is the part that was missing.

## 1. The lead had no face

`build_face` pushed 90 quads on every build — confirmed by instrumenting the call
and printing `m->n` before and after (`WU_FACE_DEBUG=1`). The quads were real and
were being drawn. The actor was staged at **yaw −143°** with the camera at +z, so
his local +z — the face — pointed away from the lens, and every frame showed the
back of a blank skull.

Fixed in `tools/toon.c`: if the actor's facing disagrees with the direction to the
eye by more than a right angle, turn him to the lens and log the turn.

**The wrong instrument:** an earlier test set `WU_CAST_YAW0=1` and saw no change,
which "ruled out" yaw. That env hook is not wired into this path, so the test
proved nothing. A test that cannot fail is not a test.

## 2. The head was wider than the chest

`cast_build_body` declared its **own** `hw/hh/hdp` at 0.352/0.30/0.178 while the
hair and face builders used 0.280/0.235/0.150. Two sizes of head, one figure: the
features were drawn 2.8 cm inside the skull. Three builders now share one set of
constants.

Head width is the dimension that made it read as a bobblehead — 0.704 u skull
against a 0.68 u torso. Height and depth stay at 0.30 / 0.178 because the animated
mouth in `toon_actor.c` and the jaw anchors are authored against them; shrinking
the height silently moved the drawn mouth off the face.

## 3. Arms rendered as posts, or not at all

- At `2.62 hd` with a torso-height capsule: invisible. The inner edge cleared the
  torso by 7 mm — under a pixel at phone size.
- At `2.98 hd` with a shoulder-to-mid-thigh arm: visible, but floating 8 cm off
  the body.
- At `2.62 hd` with the same long arm: attaches, separates below the shoulder.
- Slimmed to `0.38 hd`: the same 2.62 offset now reads as two posts beside him.
- At **`2.25 hd`** the arm overlaps the torso by a quarter hd — the only value
  that both connects at the shoulder and shows a separate limb.

Arm width and arm x are coupled: change one and the other must be re-checked.

## 4. The chest patch

Three tints (cream, tan, 70 % shade) all landed as a light rectangle on the chest
at 1x. At this key light with saturation 1.5 a light decal does not survive the
tonemap and becomes the loudest mark on the character. Removed. The references'
shirts are plain; the sash line alone gives the torso a seam.

## 5. Misidentified props (twice)

A hard-edged green box behind the lead's head was called a "tree canopy", then a
"green shop sign", then a "floating hair mass" — and the hair styles were disabled
on that last false premise before it was reverted. It is a box prop; the defect is
**alignment**, not the object: the box sits dead behind his head and the two
silhouettes merge.

Rule: identify a prop from the code (position, size, colour constant) or from a
render that changes its colour, never from how it looks in one crop. A crop has
already moved a mast and hidden a backing board in this project.

## Instruments that would have saved all of this

- A pixel picker: for screen (x, y), print every quad that wrote there with its
  tint and world centroid, nearest first. `tex_quad` (`src/wu_tex.c:178`) and
  `glow_quad` (`src/wu_glow.c:64`) are the two choke points.
- A staging dump per shot: actor yaw, position, camera position, and the angle
  between the actor's facing and the lens.
- `WU_FACE_DEBUG=1` already counts face quads and reports turns-to-lens.

## The picker's known limitation

`WU_PICK=x,y` reports a quad if the pixel falls inside the quad's **screen bounding
box**, not if that quad won the depth test at that pixel. For a near prop this is
accurate; for a big backdrop quad covering half the frame it produces false hits,
and the z it prints is the centroid depth of the quad, not the fragment.

Two picks that show the trap:

- `180,392` → tint `0.16 0.16 0.18`, centroid `(-5.30, 1.75, -0.98)`: a dark iron
  post at head height, 5 m away. Plausible and probably correct.
- `227,392` → tint `0.30 0.44 0.62`, centroid `(-1.77, 8.67, -24.90)`, box
  `194..297 x 81..480`: a backdrop panel 25 m back, 8.7 m up, whose box happens to
  cover the pixel. Almost certainly *not* what painted there.

So the second reading is not evidence, and the "red handrail crossing the crowd at
brow height" that I reported is not established: on this street a distant facade,
a near post and a real rail all land in the same band of pixels. Until the picker
reads the depth buffer, treat its output as a candidate list, not an answer.
