# The crop-blind visibility metric, and the standard fix for it

## The defect, measured

`cast_mask_depth` rasterises a body into a mask frame of WxH. Pixels that fall outside the frame are never rasterised,
so `seen` counts only what fits, and `seen / (seen + hidden)` is 1.00 for a body with half its width off-screen. The
reframe solver therefore scored a clipped second person full marks:

    autofix shot 1: chose 0 deg, subject 1.00 visible (actor A at u 0.00, worst of 3 sample(s))
    the frame:        B's head and torso, no right side, cut by the edge

## What the field does about it

Two independent sources, both stating the same rule.

1. **Viewport clipping is not occlusion.** In the stickman-video-director puppet API (kaomei/stickman-video-director,
   `references/b6-puppet-api.md`) visibility is defined as "the actual clipped unoccluded part alpha against final
   composited alpha", with the explicit note that "a fully offscreen part has fraction `None` and an explicit
   `viewport_clipped_parts` flag", and that this is "distinct from occlusion". So: clip first, then measure, and report
   the clipping as its own named property rather than folding it silently into a percentage.

2. **The screen fraction of an object is approximated by its projected bounding box.** In the Eurographics Symposium on
   Rendering 2006 paper on probabilistic occlusion culling (`diglib.eg.org`, "cbb(Oi)"), the exact screen coverage of an
   object "would require an occlusion query by itself", so it is approximated as `cbb(Oi)`, the fraction of pixels
   covered by the object's *bounding box*, scaled by an average solidity ratio. The same paper gives the closed form:
   the box's screen fraction follows from the box's size, its distance, the screen dimensions and the vertical field of
   view.

Both point at the same cheap, correct-enough fix here: project the posed body's vertices (`cast_mesh`), take the
screen-space axis-aligned box, and measure what fraction of that box lies inside `[0,W) x [0,H)`. That fraction is the
crop, and the body's visibility is its in-frame unoccluded fraction times the crop.

## Why it matters beyond one film

Every guard in `toon_lens.h` asks `toon_framing_holds`, which asks the same rasterised mask. A body 40% out of frame has
been indistinguishable, to this engine, from a body standing comfortably in the middle, on every shot of every film. The
two-hander is where it became visible; it is not where it started.
