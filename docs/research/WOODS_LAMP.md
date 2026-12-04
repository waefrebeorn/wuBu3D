# The lamp that was never in frame, and the lens that stood inside a tree

Two defects in the WOODS set, both found by measuring one film (THE LAMP HILL) rather than by reading the code.

## 1. `lamp` is the rail signal, so the woods lamp did not exist

THE LAMP HILL declares `lamp` on nothing -- the keys are in `thegreen.json`, `why.json` and `streetlight.json`, all of
which are RAIL or CITY sets, where `film_set_lamp()` drives `g_rail_lamp`: three lenses, red / amber / green, on a
signal mast. That is a correct, working property of the rail set.

The woods set has no lamp at all. The film is named after one, its light pools are the night rig's three torches, and
the fixture itself is never built, never drawn, never lit. The evidence is not an opinion: the woods builder contains
no lamp geometry, and `film_set_lamp` is defined in `film_street.c`, which the woods builder never calls.

Fix: a **`post`** property -- `0` none, `1..3` head brightness -- owned by the woods set:

- `film_sets.c` builds a 4.2 m post at a fixed world point (`film_post_at`), cast iron below, warm glass head whose
  colour rises with the state, cap on top.
- `film_light.c` asks the set for that point (`film_post_state`, `film_post_at`) and puts a real light in its head --
  strength 8 / 15 / 22 for states 1 / 2 / 3, colour 1.00, 0.64, 0.30. This is deliberate: an emissive prop lights
  nothing, which is the defect that made the night street unreadable before its lamps became lights
  (`docs/research/NIGHT_LIGHT.md`).
- `filmc` carries `post` on the plan, the shot and the emitted row, appended as the LAST column of `TOON_SHOT`, so
  every existing header stays valid.

Measured: THE LAMP HILL frame 211 (beat "nobody was ever there", size 0.24) shows the post standing among the trunks
with a warm pool at its foot; before the change the same frame had the pool and nothing standing in it.

## 2. The lens could stand inside a tree and the solver called it clear

THE LAMP HILL frames 836-842 were 60 percent trunk with a cap peeking past its edge. Nothing caught it, and the reason
matters: the reframe solver measures the SUBJECT's visibility, and a sliver of cap is a visible subject. Visibility
cannot see "the camera is 0.2 m from bark".

Fix: the set now answers the question it has always been able to answer.

    float film_woods_lens_clear(float x, float z);   /* metres from glass to bark, 1e9 on other sets */

The trunk table moved from the inside of the woods builder to file scope for exactly this reason: a camera inside a
tree is a fact about the set, and the solver outside the builder has to be able to ask. `toon_reframe_solve` computes
the lens position for each candidate angle (`rf_cam_at`, the same construction `rf_measure` uses plus the orbit) and
skips any angle with less than **0.45 m** of clearance, printing the reason under `WU_LENSCLR=1`.

Measured on the same shot: `autofix shot 12: chose -25 deg, subject 0.96 visible` -- a readable frame instead of a wall
of bark. The shot keeps its authored angle whenever that angle clears, which is the rule the solver already had.

## What is still wrong with THE LAMP HILL

The actor's marks (z +2.5..+3.2) sit inside the back-trunk cluster that was added so the last four shots would not face
open sky. At `size` 0.55-0.80 that puts the lens 1.2-1.8 m from the subject with trunks all round him, and the film
reads as a man behind bars. The clearance rule removes the worst frames; it cannot invent a clearing. The fix is
staging -- marks moved out of the cluster, or the cluster thinned -- and it is a document change, not an engine one.
