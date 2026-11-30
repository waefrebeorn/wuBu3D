# The character model — what the platform this genre imitates actually specifies

Researched 2026-11-30, after the user reported "bad shadows, bad clipping, weird lines over everything" and asked for
actual research instead of another guess.

## Primary sources

- Roblox **character specifications** (`create.roblox.com/docs/art/characters/specifications`): the blocky rig is
  torso **2 x 2 x 1 studs**, each arm **1 x 2 x 1**, each leg **1 x 2 x 1**, head 2 x 2 x 2 at the blocky maximum,
  limbs sitting flush. `Humanoid.RigType` = R6 is documented as "a basic character rig that uses 6 parts for limbs".
- The platform's own blocky style notes are explicit that arms end in *"solid chamfered 1x2x1 rectangular block
  tips … zero human fingers, zero Lego C-shaped hook claws"*, that the legs sit *"flush side-by-side directly under
  the torso with zero thigh gap"*, and that there are *"no separate protruding sneakers"*.

## What that means for `film_cast.c`

Every defect the user named came from adding parts the specification does not have:

| what I had added | what it rendered as |
|---|---|
| forearm + hand + shoulder cap per arm | bright 1-pixel seams at every joint; a cap 1 cm wider than its arm drew a line along the top of both arms |
| shoes hung off each leg | a detached dark block with a visible gap at the ankle |
| a 4 cm shoulder gap | limbs floating beside the body instead of attached to it |
| plaid drawn as 2 mm-proud boxes | thin vertical lines down the torso and hard bars across it, plus self-shadowed streaks |
| one big quad per surface, adjacent quads overlapping 1 cm | shimmering bright seams where two coplanar quads fight for the same pixels |

The model is now **one box per limb, flush**: torso 2x2x1, arms 1x2x1 at the torso's sides, legs 1x2x1 touching at
x = 0, head 2 wide. Stud = 0.34 units, so the figure is 5.8 studs / 1.97 units tall, and the width-to-height ratio is
1.36 / 1.85 = 0.73, which is what the specification implies.

Two colour rules, learned by looking at renders rather than at code:

- **A flush sleeve in the shirt's own colour disappears.** Arms in the shirt colour merged into the torso and the
  character became a 1.36 m slab. Arms are bare skin below a short sleeve, which is also how the reference shorts
  draw them.
- **Two identical flush boxes merge.** The legs are 3% apart in tint so the centre seam reads without a drawn line.

## The rendering lessons

1. **Never let a detail box meet or exceed its parent's cross-section.** A 0.086 x 0.096 cap on a 0.062 x 0.080 arm
   pokes out by a centimetre on each axis; at 540x960 that is a bright 1-pixel line, and the eye reads it as a
   glitch, not a detail.
2. **Coplanar quads must share an edge exactly, never overlap.** Stepping 1.53 m and drawing 1.54 m leaves 1 cm of
   two-quads-at-the-same-depth per seam: every pixel in it fights, and the result is a shimmering line across the
   road. Adjacent tiles share the edge (`z1` of one = `z0` of the next).
3. **`mk_box` takes HALF extents.** Passing full sizes doubled every dimension and produced a 2.30 m wide figure
   whose legs extended below the floor — measured, not guessed, with `WU_ACTOR_DEBUG=1`, which prints the posed
   mesh's world bounding box.
4. **Decorating cloth needs a texture or a banded mesh, not decals.** 2 mm-proud geometry on a surface is a line at
   these framings, and it self-shadows.

## Still open

The near ground still renders at the frame's clear colour (`docs/FILM9_BUSYELLOW.md` carries the per-quad debug
numbers). That is a separate bug from the model, and it is the last thing standing between these frames and a
dressed street that reads.

## The ground bug, resolved (2026-11-30)

The near ground rendered at the frame's clear colour for three sessions. The cause was **not** lighting, albedo, fog
or exposure — it was that the ground quads were never rasterised, and the instrumentation that proved it is now
permanent:

```
road 36/96  walkN 0/48  eye=(-0.24,1.57,-0.31)
  tile(1,3) y=0.01 z -3.13..-4.67 -> 76366 px  viewz 3.75 2.73 4.16 5.18
  tile(1,3) y=0.22 z -0.34..-0.97 ->     0 px  viewz 1.12 0.10 0.68 1.70
```

`tex_tri` refuses a triangle if **any** corner has view `z <= 0.05`, and this rasteriser has no near clipping. A ground
quad 24 m wide always has a corner behind the view plane once the camera is yawed more than ~15 degrees — which is
every street lens. So the road and both pavements were absent, the clear colour showed through, and the yellow centre
line (a narrow quad, always in front) drew fine, which made it look like a lighting problem.

The tile at view `z = 0.10` is a second failure mode: a 3 m-wide tile half a metre from the lens projects to enormous
screen coordinates, the edge functions lose precision, and all pixels fail the barycentric test.

**The fix is the one the generic floor strips already used**: geometrically spaced rows from 8 cm out, nine columns
across. Street sets now reuse that pass with an asphalt tint instead of hand-rolling their own grid, and the set's
kerb and pavements paint over it. One ground routine, proven, instead of two where one silently drew nothing.

Lesson: when a surface is missing, print the per-quad pixel count before touching a single light value. Three sessions
of lighting work were spent on geometry that was never drawn.

## Open artefact: the 1-px bright edge at the torso's top face

Visible at the left and right of the head as a thin cyan rim, exactly along the torso's top-front edge.

Ruled out by experiment, not by reasoning:

| ruled out | test |
|---|---|
| coplanar arm/torso tops | arm dropped 1.2 cm and shortened 1.2 cm so the torso top overhangs it — line unchanged |
| lighting contrast (bright top face vs front) | key cut 5.2 -> 3.1, fill 1.75 -> 1.15, ambient flattened 0.34/0.26 -> 0.46/0.40 — line unchanged and the SAME colour, so it is not a lit surface |
| a coplanar leg/torso seam | head and hip junctions both overhang now and both other seams are gone |

Because the colour does not move with the light, the remaining candidates are an unlit/emissive path or a
post-process edge (the finish/AA pass or the glow term) writing one row where the mesh silhouette meets the sky.
The next probe should read the pixel's provenance rather than its value: render with the glow pass disabled, then
with `film_finish_frame` disabled, and see which one removes the line.
