# Two people in one shot

The format's unit is one person and a thing. Every reference this box has been handed goes further: a person and *another
person*. The yellow-raincoat short has a boy and whoever is behind him; the story short has a cast of three in a bedroom;
the football short has twenty on a sideline. Our engine, until now, could rig exactly one body per film and put it on one
mark per shot.

## What was already there

The record has carried the fields for years:

```c
float ax, az, bx, bz, ayaw;      /* A's mark and facing, B's mark */
float cx, cz, byaw;              /* B's facing */
int   pose_a, pose_b, talker;    /* the two poses and who is speaking */
```

`pose_b` and `talker` had **no reader anywhere in the tree**. `bx,bz` had exactly one meaning: the point the lead walks
to (`dr.cast_walk = dx*dx+dz*dz > 1e-4`). So a document that wanted two people could only express "walk toward the second
mark", and the second mark's owner was never drawn. That is the defect this closes: not a missing concept, a missing
*reader*.

## The rule that keeps it inert

An existing film must be byte-identical. So: **a B mark means a second person only when it carries a pose.**

```c
if (q->has_b && q->b_pose) { s->bx = b.x; s->bz = b.z; s->pose_b = q->b_pose; ... }
```

No `pose_b` in any of the six documents → `cast2` is never built (the run prints no "second body rigged from N joints"),
`dr.cast2` stays NULL, and `film_draw_subframe` never reaches the second draw call. The walk path is untouched.

Document syntax, per shot:

```json
{ "set": 3, "pose": 6, "mark": [0.1, 2.1],
  "b": { "x": -2.4, "z": -1.2, "yaw": 0, "pose": 1 } }
```

`yaw` is degrees away from the lens, exactly as `yaw` is for A, and is baked into world space with the same formula — a
body that turns with the camera is a body that does not occupy a place.

## Pose ids (`cast_pose_still`)

| id | pose | how |
|---|---|---|
| 1 | arms crossed | upper arms in 0.95 rad, elbows 1.15 rad |
| 2 | hands in pockets | upper arms in 0.10 rad, no elbow bend |
| 3 | turned away | spine 0.55, head 0.85 rad |
| 4 | phone up in both hands | upper arms in 0.55/pitch 0.55, elbows 1.45, head down 0.35 |

A held pose, not a clip: `cast_pose_idle(c, 0)` first (arms down, head straight), then the rotations, then
`cast_apply_pose()`. No clock, so the listener does not drift while the speaker talks.

**Which side is which comes from the rig, not the name.** The first draft asked whether the joint name contained an `l`
— which is true of *shoulder* and *elbow*, so every arm joint came back left and both arms rotated the same way, a man
hugging one invisible object. The rest position's `x` is what says right.

## The look is the point

Two marks a metre apart with the same shirt, same hair and same face is a mirror, not a conversation. The second body is
built with `cast_new_look` and its own `CastLook`: red shirt, dark trousers, flat cap, eyes only, worried brow, check
pattern. `CastLook` already carried those fields — hair_style, face, mood, pattern, four colours — because the references'
charm is printed fabric and a cast that all wears the same slab reads as toys.

## Known gap

The second body casts no shadow: `film_build_set` takes **one** mesh (the lead's) and the second body is drawn after it.
A two-hander therefore wants a key light whose shadow is not doing the work, or the set builder grows a mesh list. Not
faked, not hidden — written down here so the next person does not have to rediscover it by looking at a frame.

## Test

Rendered one frame of THE MARK with `"b": {"x":-2.4,"z":-1.2,"yaw":0,"pose":1}` on the shot whose line is "Nothing out
here is new." The film's own numbers are unchanged (15 shots, 26.60 s edit) — `pose_b` changes the frame, not the timing.

## The second body was never drawn: B stood at (40, 40)

`docs/research/TWO_HANDER.md` claimed the two-hander was "code-complete and inert". It was inert, and the reason was not
the pose system. Measured with `WU_ACTOR_DEBUG` on THE CLOSED after declaring `{"b": {...}}` on one shot:

    actor B at (40.00,40.00) pose 3  |  actor at (0.20,1.90) ...

Forty metres away, on **every shot of every film that has ever declared a second person**. Two drifts, one field:

1. `filmc` wrote the neighbour's feet into `bx,bz` -- which the engine reads as A's WALK TARGET -- so the lead walked at
   his neighbour and B had no mark of his own.
2. The field the renderer actually reads for the second body is `cx,cz`, and `filmc` emitted the literal
   `40.000f,40.000f` placeholder there, in every row of every header, unconditionally.

Fixed: `Shot.b2[]` carries B's own mark, `{"b": ...}` no longer touches A's walk target (a shot without `to` keeps the
lead standing), and the emitter writes `cx,cz` from it -- 40,40 only when the shot has no second person, which keeps
every existing film byte-identical.

Verified: `actor B at (-0.45,3.05) pose 3 | actor at (0.20,1.90)` -- and the rendered frame shows two complete figures
standing on the same floor, each with its own contact shadow, at the right relative scale (B is nearer the lens, so
B is larger).

### What this cost

The claim in this file was false for as long as it existed, and it was false in the specific way this tree keeps
relearning: a field that is written by one module and read by another, with a placeholder nobody measured. The gate for
it is one line of `WU_ACTOR_DEBUG` output, which existed the whole time.

### Still open

- B has no contact shadow of his own on every set (one pool is drawn at A's feet only).
- The composition does not hold both bodies automatically: a two-shot is authored (`size` under ~0.40, an `ang` that
  sits between the two marks), not solved.
- `film_cast2.c` exists and is correct, but it belongs to the `film_cut` (Lua library) path, which is NOT the renderer
  `make filmgen` builds. The film binaries are `toon.c` + `toon_*`; that is where the two-hander lives.
