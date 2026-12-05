# What the linked threads actually say (read, not watched)

Four links. Two were films by `@_RobloxStories` and `@GracePeter89128`; one was a Blender screencast by `@0xCodder`; and
the thread under that screencast leads to `@semichenkko`'s article *"How to Make 3D in Blender With Claude: Full Setup, 13
Rules and Every Prompt"*, which is the actual teaching. Raw capture: `raw_blender_claude_article.txt`.

The titles matter, because they are the genre of the references and the thing our documents are missing:
*"We Sleep On Ten Thousand Mattresses"* (Princess and the Pea), *"I Trained For 1,000 Years In My Sleep"* (cultivation
trope), *"Every Memory Has a Price"* (the memory shop whose sign reads "We buy Sundays"). Every one of them is a known
story or trope, restated in one-word captions. Ours is nine lines of vague dialogue with no premise behind it.

## The rule that condemns our cast

> **06. Pick the route by the object.** Code for anything you could measure with a ruler; a generator for anything you'd
> have to sculpt. … What went wrong for everyone at first: **asking Claude to build a character in code. It comes out as a
> toy robot every time.**

And in the troubleshooting table: *"Toy-robot character → you built organic shapes in code (06)."*

That is precisely what `film_cast_body.c` is. Torsos, heads, hair caps and arms assembled from `mk_rbox` calls with
hand-tuned offsets — the exact failure mode the article names, arrived at independently and then debugged for weeks. Every
half-extent bug, every arm offset that never converged, the balding head, the sleeve hue: all of it is the tax on building
an organic shape out of boxes in C.

**Decision:** the cast stops being procedural geometry. Sets, props and vehicles stay in code — that is the article's own
division of labour and the part of wuBu3D that is strong. Characters come in as a mesh built in Blender (turnaround →
parts → rig → weights → animation), and the renderer loads it.

## The rules worth adopting wholesale

- **08 / 09. A reference must be measurable.** Perspective references make every proportion a guess. Orthographic
  front/side/back/top, one view per file, flat colours, nothing cropped. Before any geometry: write `parts.json` — every part
  with start/end along the length in cm, height, width, colour, parent. Wrong number before modelling costs one line; after,
  a rebuild.
- **10. One part per prompt, then the render loop.** Build a part, render it beside the reference, list differences in cm, fix,
  re-render, max 3 rounds.
- **11. Measure, don't eyeball.** Self-grading lies. Two usable measures: proportion ratios against the reference (head =
  0.44 of length), and dark-pixel density inside the bounding box vs the reference. Every fix that worked was a sentence
  with a number in it. (This does not license judging a *film* by metrics — it is about geometry against a reference.)
- **12. Characters: generator in, Blender out.** Turnaround in A-pose with empty hands; one view per slot; clean before any
  bone (face forward, feet on 0, merge, normals); split the fused blob into head/torso/arms/coat; weights by rule (torso and
  coat get 0 on arm bones — that is what stops clothes stretching when an arm lifts); Mixamo bone names.
- **07. Give the agent a job description, not a prompt.** Units, origin, triangle budget, material limit, "render the same
  view as the reference side by side", max 3 fix rounds, and **when corrected, the correction goes into the file.** That
  last line is what compounds.
- **Critic loop.** The builder never grades its own work; a fresh reader gets the render next to the reference and returns
  at most five problems, each with a fix in numbers.

## What this says about the last several hours

The bugs were real and the fixes were right, but they were being applied to the wrong construction. Fixing `mk_torso`'s
half-extents, `build_face`'s head centre, `build_hair`'s crown and the arm's side sign made a *correct* box-man. The article
would have said, before any of that work, that a box-man cannot become a person no matter how many constants are corrected.

The honest reading of the four links together: **the references' quality comes from the model being sculpted and the
script being a story.** We have been trying to reach it by correcting procedural numbers and by inventing dialogue.
