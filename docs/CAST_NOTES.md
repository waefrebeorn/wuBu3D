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

## The picker ladder: four versions, three of them lied

A red rectangle behind the lead's mitten got six names in one session: tree canopy,
green shop sign, floating hair mass, awning, distant pedestrian, and finally **the
car**. Only the last was true, and only the last came from a coordinate.

| version | what it read | what it got right | what it got wrong |
|---|---|---|---|
| 1 | quad screen **bounding box** | near props | a 25 m backdrop "covered" every pixel asked about |
| 2 | fragment that **won the depth test** (textured path) | props, ground | blind to characters — they are drawn deferred |
| 3 | same, **mesh path** (`shade_tri_x`) | forward meshes | still blind to `draw_mesh_deferred` |
| 4 | **resolved G-buffer** after the frame (`f->alb`, `f->zb`, `f->gwp`) | everything | — |

The lesson is not "build a picker". It is that a probe which reports a *colour*
invites interpretation, and interpretation produced six wrong answers. A probe that
reports a **world position** ends the argument in one grep:

```
PICK gbuf alb 168 40 36 z 9.591 world -2.00 0.21 -5.05
```

Height 0.21 m rules out an awning (2.58 m) and a torso (1.1 m). z −5.05 with the car
drawn at `m4_trs(v3(carx, 0.0f, -7.10), ...)` and a body half-depth around 2 m names
it: the car, mid-crossing, seen through the gap between the lead and actor B.

**Rule:** any new probe prints a world position or it is not finished.

## Offsets smaller than the body draw nothing

Three separate "the limbs are missing" bugs had one cause:

- hero arms at `2.62 hd` against a torso face at `2.0 hd` → 7 mm of clearance, under a
  pixel at phone size
- crowd arms at `x 0.37` with a `0.15` half-width inside a torso of `0.58` → entirely
  inside the shirt box; every background figure was a coloured rectangle
- seated eyes at `0.16` grey on `0.72` skin → the same value once the key light fell
  off, so the eye was absent from the image

Before moving anything, compute the two edges and subtract. If the difference is
smaller than a pixel, the object is not drawn, whatever the code says.

## Staging collisions, not broken props

The canopy behind the lead's head, the red rail at crowd eye height, the bench
backrest across his hips: none of those objects were wrong. Each was correct
geometry placed where the camera sees it cut. The fix is placement — clearance
around the subject — not more detail on the prop.

## Value that survives falling light

A face is not contrast on dark. Eyes, mouths and brows must keep their value when
the key light falls away, which means light sclera with a dark pupil, not a dark
feature on mid skin. Learned three times: lead, standing crowd, seated crowd.

## The torso: seven fixes, one rule

The "hollow chest" was chased through a loft, a top cap, a bottom cap, a strap
quad, a patch quad, a hip loft and a crotch plug. Each piece existed to hide a
face the previous one had exposed, and each left its own defect on screen — a
lit ledge, a dark band, a bright bib, a strip of pavement. The rule that ended
it:

**A closed convex solid cannot be seen through from any camera position.** Not
because its faces are lucky, but because no line of sight from outside a convex
body enters and exits it. The loft's hole was not a bad cap; it was that the
camera could look *under* the hem and out through the back wall's culled
interior. A solid has no interior to look through.

Everything that followed from that rule:

- A taper needs a *closed* loft with both caps and outward normals. Stacked
  boxes always draw a ledge where they meet, and a ledge at the waist is a belt.
  Four builds produced four different belts before this was accepted.
- Bury a joint by at least 0.3 of the smaller radius. A 0.16 hd overlap is a
  grazing intersection and leaves a visible strip of background.
- Separate coplanar faces by at least 2 cm at street distance. 5 mm is inside
  the depth buffer's precision: the hub fought the tyre and the sole fought the
  shoe, and both read as white speckle.
- When a limb overlaps a flat wall there is no geometric separation left, so a
  value split is the separation (sleeve 88% of the shirt).
- If a hand has to be wider than the wrist to read, the arm is what is wrong.

## Open defect: thin boxes crash the rasteriser

A box with a 1.4 cm half-height added to the head crashed `film2` with SIGSEGV
immediately, while the same box at 2.0 cm was fine. There are no `isnan` guards
anywhere in `src/`, and clipping is per-pass and ad-hoc, so the likely path is a
degenerate quad producing inf through a `w` division and then a wild scanline.
Not yet fixed, and worth fixing: any authored prop can hit it.

## Framing: the solver measures visibility, not composition

The reframe solver scores a shot by how much of the subject survives the
foreground, and it scores every sampled shot 1.00 — correctly, the subject is
never hidden. But two of eight sampled frames from the full render are cropped
at the knee with the head near the top edge, which reads as an accident even
though nothing is occluded.

Visibility and composition are different tests. A shot can have 1.00 of its
subject visible and still be framed like a phone dropped on the pavement. The
next change to the solver should score the subject's bounding box against the
frame (head clearance at top, no crop through a joint) and not only the fraction
of body pixels that survive.
