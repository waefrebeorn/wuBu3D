# Night, measured

The night street was a black frame with a floating face. Not a tuning taste -- a number: across the fifteen night shots of
STREETLIGHT the mean luma measured **10, 13, 15, 18, 19, 20, 21, 23, 25, 26, 26, 11, 10, 19, 25**, against a genre band of
75-136 measured off the references. A phone at arm's length in a lit room cannot read a 15.

## What was actually wrong

The rig was not weak, it was *incomplete*. Two street lamps stood in the set as **emissive props**: geometry whose albedo
is bright, drawn through the emissive path, contributing nothing to the lighting of anything around them. The pavement the
lamp stands on was lit by the moon alone at 0.34 of the key's output. The night look was therefore "moonlight plus a few
white pixels", which is what a night looks like through a camera with no exposure control -- and not what the references
do, where lamps cast pools and the sky still fills the shadow side.

## What fixed it

- the two crosswalk beacons (x +-3.60, z -1.70, globes at 2.32 m) became **lights** at strength 8, warm sodium;
- moon key 0.34 -> 0.78, sky fill 0.28 -> 0.38, rim 0.50 -> 0.56;
- ambient sky 0.24/0.28/0.42 -> 0.38/0.42/0.56, ambient ground 0.14/0.14/0.18 -> 0.26/0.26/0.31;
- asphalt bounce 0.22 -> 0.24.

Measured on the same frame of shot 1: **23 (master) -> 30.7 (practicals only) -> 37.8 (practicals + ambient)**.

## The honest part

37.8 is still well under the 75-136 band, and it should be: that band was measured on daylight and dusk references. A night
lane needs its own band, measured off night references, and this box has not done that yet. What is defensible now is the
weaker claim: the frame is *readable* -- the figure is lit, the pavement is lit, the buildings separate from the sky, and it
still reads as night rather than as an underexposed day.

**A prop that emits is not a lamp.** That is the general lesson, and it is the second time it has bitten: the sign in THE
CLOSED emitted without lighting its own board's surroundings, and the fix there was the same shape.
