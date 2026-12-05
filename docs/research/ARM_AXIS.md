# The arms never stretched: they swung sideways

Seen, not measured. Three renders, same frame, same crop, only the rig changed (`/tmp/wu/walk_new.png`, `walk_rigid.png`,
`arms_zero.png`, `armfix.png`).

## What the frames said

1. **Arms at zero rotation** (`WU_ARMS_ZERO=1`): the figure stands with both arms hanging straight down as clean 1x2x1
   boxes at the sides, hands on the ends. The model and the mesh are correct. Nothing deforms.
2. **Arms at the walk/idle pose**: the same boxes fan outward from the shoulders at roughly 35-40 degrees and read as
   wedges with ragged lower edges.

So the defect was never deformation. A box that is pointed where a person's arm does not go reads as a wedge, and that
is what "their bodies stretch" looks like on screen.

## Why

`solve_pose` gives each joint two axes, and the header comment called them wrong:

- `rot` turns about **y** -- for a limb hanging down that is **abduction**, the arm lifting out to the SIDE;
- `pit` turns about **x** -- that is the **forward/back swing**.

Every arm pose in `cast_pose_still` was authored into `rot`: "arms crossed" at 0.95 rad, "phone up" at 0.55 rad, forearms
at 1.15 and 1.45. Each of those is a forward action described with a sideways axis, so both arms left the body sideways
and the shoulders opened like a cape.

The walk (`film_gait.c`) already used `pit` for its arm swing, which is why a walking figure's arms swung forward
correctly while a posed one fanned out.

## The fix

Big arm angles move to `pit`; `rot` keeps only the small tuck toward the ribs (~0.12 rad). Verified by render: with the
pose on, both arms now hang as vertical boxes with the hands at their ends.

## Kept

`WU_ARMS_ZERO=1` zeroes every arm joint before the matrices solve — a diagnostic, not a pose. It is the fastest way to
tell whether an arm problem is the model or the animation, and it is the render that settled this one.
