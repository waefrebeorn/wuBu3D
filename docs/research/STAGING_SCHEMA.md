# The staging gap: shots record blocking, never events

## The finding
`films/twobit.json` does carry per-shot blocking — `set`, `pose`, `size`, `ang`, `yaw`, `mark`, and a second actor as
`b { x, z, yaw, pose }`. What it does **not** carry is anything the world or the bodies *do*:

```json
{ "dur": 2.0, "set": 5, "pose": 1, "size": 0.4, "ang": 16.0, "mark": [0.0, 2.2], "yaw": 20.0,
  "cue": "BUS", "why": "wide", "b": { "x": 1.62, "z": 2.72, "yaw": 20.0, "pose": 6 } }
```

That shot is the sentence *"The bus came. He stayed on the kerb."* There is no bus in the record. `cue: "BUS"` is the
word painted on screen, not a vehicle. `b.pose 6` is a standing pose. Nothing in this shot can produce an arrival, a
stop, or a man deciding not to move, so the renderer draws exactly what the record says: a wide of two men standing.

Multiply by every shot in every film and you get the user's complaint in one line — the narration has events and the
picture has a camera.

## Why adding a nicer pose does not fix it
Every field in the record is a *state*, sampled at the start of a shot. A story beat is a *change of state inside the
shot*: the bus enters frame, decelerates, stops; his hand goes up or doesn't; he steps to the door and up; the light
shifts. A state-only schema can express "two men, wide, 2.0 s" forever and never "he gets on".

## The fields that must exist, per shot
| field | meaning | consumed by |
| --- | --- | --- |
| `bus` | `none` / `approach` / `stop` / `open` / `depart`, with a `t` for when in the shot | prop update in `toon.c`, before the camera pass |
| `a_act` | `still` / `turn_head` / `step_forward` / `board` / `walk_in`, with `t` | `cast_pose_at` + a translation track, not just a rotation |
| `b_act` | as above | second actor |
| `cam` | `wide` / `over` / `close` / `low` / `insert` | framing, replacing the size ladder as the primary control |
| `light` | `day` / `dawn` / `dusk` / `night` | key/fill/rim and sky, replacing the per-shot colour triples that are copy-pasted identical today |

`cam` and `light` are already expressible by hand (`size`, `ang`, `key`, `fill`, `rim`); naming them makes the intent
readable and lets the renderer refuse a shot that says "close" and passes a wide.

## Correction: root translation is not missing, animation of it is
Research (Unity/Unreal/Godot root-motion vs in-place) says the choice is between baking travel into a root bone and moving
the object transform from the authored path. For a film the answer is the second: the path is authored, not driven by
input, so poses stay in place and the placement moves.

And the engine already has the placement. `toon.c` places the second actor from the shot's `b { x, z }`, and the lead from
the shot's own position. What is missing is a **second keyframe**: every shot gives one position, sampled for the whole
shot, so a man can stand somewhere and cannot go anywhere.

So the smallest change that produces an event is not a rig feature. It is `b2 { x, z }` (and the lead's equivalent) plus a
lerp across the shot's local time, with the walk cycle gated on `|Δ| > 0`:

```json
"b":  { "x": 1.62, "z": 2.72 },
"b2": { "x": 4.10, "z": 2.72 }      // he leaves the kerb and steps to the door
```

That single pair makes "I got on. He stayed at the stop." stageable: the lead's `b2` walks him out of frame toward the bus
door while the stranger's `b2` equals his `b` — he stays. Two lerps and a guard, not a new subsystem.


## Where the change has to land
1. `films/<film>.json` — parse the new keys per shot (unknown keys are currently ignored, so old documents keep working).
2. `tools/filmc_emit.c` — `TOON_SHOT` gains the action and prop channels; the header already carries a per-shot struct,
   this is four more members.
3. `tools/toon.c` — a shot-time update before the camera is built: prop transforms from `bus`, actor translations from
   `a_act`/`b_act`. Actor *translation* is the part the engine is missing outright: `cast_pose_*` rotates joints, and
   nothing yet moves a man's root across the pavement.
4. `tools/film_cast.c` — a translation track on the cast root, sampled with the same clock as the pose.

## The test that decides whether any of it worked
For each beat: name the sentence, then name what the frame at the sentence's midpoint shows. If the two cannot be
described with the same nouns — "bus", "door", "kerb", "morning" — the shot is not staged. That test has never been
applied in this project, and it is the only one that the user has been asking for.
