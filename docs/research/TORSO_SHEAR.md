# The torso shears because the arms are flush

Seen, not measured. A single frame of twobit, crop on both men (hands-in-pockets pose, `/tmp/wu/pose2.png`):

- the left man reads correctly: square torso, arms hanging as their own boxes at its sides;
- the right man's torso is a **parallelogram** — its top edge slopes up to the left, it extends past the line of his
  head, and his left arm is welded into it. His legs are straight and narrow and face the lens.

A rotated box still has square corners, so this is not a pose: it is a **shear**, which in linear-blend skinning means
one vertex is being pulled by two bones that disagree.

## Why only the second man

`cast_new` binds every vertex by distance to every bone segment (`skin_weights_by_distance`, inverse power). The rig
follows Roblox's own spec — arms 1x2x1 sitting **flush** against a 2x2x1 torso, zero gap. Flush means the arm bone is
*closer* to the torso's outer columns than the spine bone is. So a band of chest vertices along each side belongs to the
arm, and when that arm swings — or when the held pose rotates it — the chest is dragged with it and the box shears into a
parallelogram.

Pruning the weights (0.42, then 0.70 of the strongest bone) changed nothing visible, and neither did stiffening the
falloff to the 7th power. That is the tell: the arm is not a weak second influence on those vertices, it is the
**dominant** one. No threshold on a distance field can fix a binding that is confidently wrong.

## What will fix it

Distance cannot separate two parts that touch. The mesh has to say which part each vertex belongs to:

1. tag quads as they are built in `film_cast_body.c` (head, torso, each arm, each leg, shoe) — `mk_box` already knows,
   it just does not record it;
2. bind each vertex rigidly to its part's bone (weight 1.0), and blend only within the few centimetres either side of a
   joint;
3. then the arm can swing, cross the chest, or go behind the back and the torso cannot follow it.

That is also what the reference does: their characters' arms are thin, clear of the body, and nothing deforms anywhere,
because each limb is a brick on one bone.

## Ruled out along the way

- **Spine rotation** as the cause: zeroing pose 3's spine turn produced a byte-identical frame (same PNG size, same
  silhouette). The spine was never the problem.
- **Falloff radius and pruning**: both changed nothing visible across six consecutive frames.
