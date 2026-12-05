# Rigid bind: one bone holds a limb

## The report
"when people move their limbs, they should not deform everything deformed when it moves for some reason" — with a
screenshot of the tall man whose left arm ran from his shoulder to below his hip as a curved, tapering plate, and whose
torso read as two colours split down the middle.

## What was wrong
Every vertex already had exactly one bone — `skin_rigidize()` is an argmax, and the bind is part-classified by position
(head / arm / leg / torso). So the earlier theory of "blended skin weights" was wrong for the *torso*.

The arm was the culprit, and it was the mask: the arm branch put **all three arm-chain bones** (upper arm, forearm, hand)
in the mask, and the argmax then handed the box's top corners to the shoulder and its bottom corners to the forearm. A
pose that bends both — arms-crossed is 0.95 rad at the shoulder and 1.15 rad at the elbow — pulled a single 1×2×1 box
into two different places. A box with its top on one transform and its bottom on another *is* a shear: the limb bends,
the silhouette curves, and the part stops reading as a block.

## The rule
Rigid binding, in the textbook sense: **one bone per vertex, and one bone per part.** A blocky character has no elbow in
the mesh. Each limb is a single rigid box that can only rotate at the shoulder or the hip.

- arms  → `c->arm[s][0]` (shoulder) only
- legs  → `c->leg[s][0]` (hip) only
- head  → head joint (already single)
- torso → spine family (already part-classified)

Fallback if a rig names no shoulder bone: take the first bone in that limb's chain, so the part is still bound to exactly
one transform rather than to the chain.

## Where
`tools/film_cast.c`, the masked-bind loop in `cast_bind`. The comment there carries the reasoning and the citation.

## Evidence
Forced every actor to pose 1 (arms crossed) and rendered three frames at 0.43 s apart: the arms stay rectangular boxes
in every frame, teal on the teal man and red on the red man, with the orange hands at the front. Before the change the
same pose produced the curved plate in the user's screenshot.

## Cited
- Stanford CS248, *Skinning*: rigid skinning assigns each vertex to exactly one bone; the stretch comes from blending
  several bones near a joint. https://web.stanford.edu/class/cs248/pdf/class_13_skinning.pdf
- Kavan et al., *Geometric Skinning with Approximate Dual Quaternion Blending* (TOG 2008): describes the same collapse
  for a two-joint arm under linear blend skinning. https://dcgi.fel.cvut.cz/home/zara/papers/KavanEtAll-TOG08.pdf
- Brunel, *Skin Deformation Methods for Interactive Character Animation*: "rigid binding … allows only one influencing
  bone per vertex". https://bura.brunel.ac.uk/bitstream/2438/21210/1/FullText.pdf

## Do not
Do not "smooth" this again by handing a limb's vertices to its whole bone chain, and do not re-enable `WU_SKIN_BLEND`
for a hero shot: it restores the shear by design, as a control render only.
