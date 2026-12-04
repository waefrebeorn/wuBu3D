# An insert of the mark drew the mark nowhere

THE MARK is a film about three lines of chalk on a trunk. For several renders the shot that is supposed to show them was
a wall of bark with no mark on it, and the film shipped that way. This is what was wrong, in the order the wrongness
became visible.

## 1. The mark was placed by a ray from the lens

The chalk was positioned by casting `cam->fwd` at the trunk mesh and hanging the box on the first hit. That makes the
mark's *existence* a property of where the camera happens to point. On the insert, `WU_CHALKDBG` printed

    chalk: trunk 6 -- forward ray misses, no mark

and the plot object was simply not drawn. A magenta probe counted **0 px across fifty frames** of the shot that is about
the mark.

Fixed by placing the chalk from the trunk table (`tr[i][0..2]`: centre and half-width) on the face that looks at the
lenses. Geometry that only exists when a ray happens to pass is not geometry.

## 2. There were two marked trees, and the wrong one ran

A second block, "the hero tree", drew a tree at `eye + fwd * 2.6 m` — recomputed every frame — with its own chalk, on
exactly the shots whose `TOON_CHALK` is 2. So the close shot showed a trunk two and a half metres in front of the lens
with nothing on it, while the real chalked trunk stood behind it or outside the frame. Two systems for one object and the
one that ran on the close shots was the wrong one. The block is deleted; the film has one marked trunk.

## 3. `film_insert_aim()` knew one set

The function returned a point only for `WU_SET_SIGN`. A woods insert therefore had no aim and fell back to the document's
look point — which, on this shot, was right, so a WOODS case added "for completeness" made things worse by aiming at the
far side of the wood. It was removed. **An override that is not measured is a guess with a wider blast radius.**

## 4. The insert stood 0.84 m from a 0.68 m trunk

`filmc` solves an insert's distance as `insert_h / (2 * tan(20 deg) * size)`. The document said `insert_h: 0.55` (a
0.55 m "object") and `size: 0.9` (fill 90 % of the frame), which is **0.84 m**. At 0.84 m, in a 40-degree vertical field,
a 0.68 m wide trunk subtends about 98 degrees: bark floor to ceiling, no edges, no ground, no sky, and the 0.38 m mark
0.45 m below the lens axis — outside the frame. `FILMC_EMIT_DBG` prints the solved distance and the subtended angle for
every insert, which is how this was found rather than guessed.

The four insert shots are now `insert_h: 1.5`, `size: 0.62` — **3.3 m** — and their look point is the mark itself
(-2.60, 1.15, -2.83) rather than eye level, so the mark is centred and the trunk has edges, ground and sky around it.

## The rule

Every number in this file came out of a tool: the ray-miss line, the magenta count, the solved distance, the subtended
angle. The one thing the eye added was the composition judgement at the end — and the eye was only worth consulting once
the probe said the mark was in the frame at all.
