# The cast body — the stack, the language, and what is forbidden

Everything below was settled by measuring a frame, not by taste. Each rule names the failure that produced it.

## The vertical stack (u = 1 m, the rig's unit)

| landmark | y (u) | what sets it |
|---|---|---|
| ground / capsule bottom | 0.000 | the leg is built from here **up** |
| hem of the shirt | 0.890 | `mk_torso`'s `c.y - half.y`; the leg capsule's top is set from this, so the two cannot separate |
| hip / torso centre | 1.190 | `hy` |
| shoulder line (torso top) | 1.490 | `hy + tst` |
| chin | 1.430 | head box bottom, sunk 6 cm into the collar |
| head centre | 1.710 | `4*st + hh - 0.01u + LIFT - (st - tst)` |
| crown of the head | 1.990 | |

Legs 45 %, torso 30 %, head 25 % of the figure. The legs and the hem are **derived from each other**: for two sessions the
leg capsule stopped at 0.740 while the shirt hem started at 1.124 — a 38 cm hole straight through the character, invisible
only because the old full-width torso and its arms happened to sit in front of it.

Probe: `TORSO_DEBUG=1 ./film2 out.y4m /dev/null --from=590 --to=590` prints the torso's top/hem and the leg's top/centre
for every actor. Use it before changing either.

## The language: boxes

The character is built from `mk_box`, `mk_rbox` (only where a curve is wanted, and only for the cap and the shoes) and
nothing else. What this cost to learn:

- **A flat face must be one quad.** `mk_rbox` subdivides each face into `seg x seg` quads and averages a normal per quad.
  The toon ramp is a step function, so the face flips value along whichever quad row crosses the threshold — a hard line
  down the middle of the chest, half bright, half dark. That single mechanism is the "bib / breastplate / panel" this film
  grew and deleted **five times**. Not the corner radius, not a shadow, not depth bias (0.130 changed nothing, and the band
  survives a sun at 96° of elevation).
- **A limb is a tube or a tube is not.** Capsule arms on a box torso read as puff sleeves — a dome bolted to the shoulder,
  merging into the flat chest with no edge anywhere. Box arms hang straight off a box torso, which is the reference rig.
  Box legs followed once the shoe existed to end the limb.
- **Two legs need a gap, not a seam.** At 1.02/0.97 hd they read as one navy column with a line drawn on it. 1.20/1.15
  opens 0.20 m and the pavement shows through.

## Forbidden, with the reason

- **No neck.** A capsule under the chin is in the jaw's own shadow and renders as a dark band, a scarf; 18 % more albedo
  only moved it from black to grey. The reference rigs have no neck: the jaw line does the work.
- **No stacked torso boxes for a "waist".** Two boxes give a real step and a fake bib — the upper box stands proud, so the
  lower box's front face gets a lit lip around it. The waist is in the silhouette instead: full-width shirt over legs at
  0.60 hd, so the outline steps in at the hem.
- **No torso lofts.** Five builds grew the garment down to the hands. `mk_torso` takes the shoulder line and the hem and
  builds exactly one box between them; a taper, if it is ever wanted, needs a quad strip whose width varies with height,
  which this renderer does not have yet.
- **Delete geometry to disable it.** A strap "disabled" by multiplying its width by zero still rasterised a quad, and its
  tan albedo drew a bright biscuit slab across the neckline.

## Face

Eyes at `+0.18 hh` (was 0.08 — the forehead was the height of the whole face), brow `+0.26 hh` above the eyes, nose bridge
at `+0.085 hh` and 0.078 of the head's half-width (a beak at 0.135), nostril shadow under it, mouth at `-0.34 hh`. The face
is drawn on `+z`; features are one box each — two boxes per brow and three per mouth read as dashed lines at 540 px.

## Cap

A shell, not a slab: centred 3 cm **below** the head's top, 2 % larger than the skull in both spans, 0.09 u tall, 10
segments, brim 0.030 u thick in front. The hair tufts used to be authored 0.10–0.34 hh **above** the skull and floated over
the crown; they hug it now.

## Hands

A fist hangs **below** the sleeve's end, never at it: the capsule tapered to nothing exactly where the mitt was placed, so
the mitt stuck out sideways and read as a cuff on five separate attempts. Sleeve bottom 0.89, fist 0.73–0.94, 0.80 of the
sleeve's radius wide by 1.10 tall.
