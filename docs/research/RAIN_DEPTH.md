# Rain has to be in the world, not over the picture

Measured on NOT FOR ME's contact sheet (10 frames across 38 s, 720×1280): the streaks cross the character's face at the
same brightness as the streaks in open sky behind him. One alpha, one pass, no depth — so a drop five metres behind a man
two metres from the lens is painted on top of him. It reads as a filter laid over the frame rather than weather happening
in a street, which is the difference the reference short gets right and we did not.

## What the trade does

Screen-space rain is normally drawn as a post pass for the same reason we do it — it costs one full-screen loop instead of
a particle system with per-drop geometry. The pass is nearly always depth-tested against the scene buffer, because the
alternative is rain in front of everything:

* Lagarde's rain series builds the whole splash system out of a depth map read from the top along the rain direction: "the
  depth map gives all the information one requires to emit a water splash particle"
  ([Water drop 2a — dynamic rain and its effects](https://seblagarde.wordpress.com/2012/12/27/water-drop-2a-dynamic-rain-and-its-effects/)).
* fxguide's rain section makes the same move for splashes — the depth map decides *where* a surface can receive a drop, so
  drops do not splash on air in front of a wall
  ([Game environments – Part B: rain](https://www.fxguide.com/fxfeatured/game-environments-partb/)).
* The screen-space approach stated plainly: "you can use the scene's depth buffer to help out. Raindrops can test against
  the scene depth" ([The Rain Cometh](https://skulltheatre.wordpress.com/2012/10/13/the-rain-cometh/)).

The common thread: a drop has a depth, and a pixel nearer than the drop rejects it. Without that, rain is a texture; with
it, rain is in the world.

## What this engine does now

`Frame` already carries the raster's depth buffer (`f->zb`, smaller = nearer, cleared to `1e30` for sky). `film_post_rain`
gives every streak a depth in 1.5–41.5 m (squared distribution: most drops are far, few are near, which is what a volume
looks like) and then:

1. **rejects a streak pixel when the scene is nearer than the drop** — `if (zscene > 0 && zscene < depth) continue;`
2. **scales the alpha with depth** — 0.46 near, 0.20 far, so the near field is bright and the far field is a haze.

Step 2 is the part that is not just a bug fix: it is what stops 1131 identical strokes from reading as a uniform veil.

Older films whose frames never filled `zb` (or filled it with the 1e30 clear) draw exactly what they drew before, which is
the rule for anything added to a hot path.
