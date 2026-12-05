# Seven faults found by looking, and the one that was a wrong room

Written the night twobit was rebuilt from "garbage" to "a street with two men on it".
Every claim below was proven from a rendered frame, not from a build that compiled.

## 1. The film was shot in the wrong set

`twobit.json` asked for `"set": 1`. The enum in `src/wu_film.h` reads:

    0 STAGE     a floor and a back wall, empty
    1 SIGN      a wall with a sign on it
    2 BOXES     a floor with two boxes
    3 WOODS     grass, trunks, canopy
    4 WORKSHOP  the room with stacked boxes
    5 CITY      road, sidewalk, towers, a sign, a stand, a car
    6 RAIL      a railway at dusk

So a film about waiting for a bus was staged in the neon "THE ROOM" board room
built for a different film. That board was the loudest object in all sixteen
shots, there was no road, no pavement, no stand, and nowhere for a bus to arrive.
Everything else in this document was found *after* the set was corrected, because
in the wrong room the film was too broken to see into.

Lesson: when a scene "has no world", check the set id before you touch a light.

## 2. The authored shot size never reached the frame

The generator places the eye at a distance to ask for a size. The framing guard
then re-aims and backs the camera out of whatever it believes it is standing in,
and nothing closed that loop. Measured with the engine's own framing function on
its final camera:

    want 0.42 -> rendered 0.329
    want 0.60 -> rendered 0.474

Everything above about a third collapsed into the same medium shot, which is why
sixteen differently-authored shots looked like one shot repeated.

Fix: after the guard, move the eye along the view ray until `toon_framing_holds`
reports the size the beat asked for (bounded to 2 m either side, never closer than
0.55 m). Same measurement, now:

    want 0.42 -> 0.420
    want 0.60 -> 0.601

## 3. Close-ups landed on torsos

Pulling the eye in to reach a large fraction without lifting the aim put the top of
the head through the top edge — a close-up of a chest. The aim now blends toward
head height (1.62) as the requested fraction rises above 0.30, and the ladder is
capped at 0.40 for a two-shot. Eight frames from the span that used to be teal
walls all hold a head.

## 4. The head was five centimetres above the collar

Placed as `o.y + 4*st + hh - 0.01u + LIFT - (st - tst)`: four scaled terms, two of
them subtracted from each other. Instrumented with `WU_HEADDBG`:

    lead     u 1.00 st 0.3400 torso_top 1.4900 -> head centre 1.7600 (old formula 1.71)
    stranger u 1.06 st 0.3604 torso_top 1.5794 -> head centre 1.8656 (old formula 1.81)

Five centimetres of skull floating above the shirt on both men. Front on it read as
a thick neck; in profile it read as a detached head. The head is now placed on the
torso's own top face (`hy + tst`, which `mk_torso` already defines), so no scale can
separate them.

The face is built from the same point, which is why the tallest character's face had
looked like a blank slab all session.

## 5. "Turned away" was a head-only turn

`cast_pose_still` turned the *head joint* 0.85 rad (49 degrees) for pose 3. That was
correct when the body faced the lens and the head was the only thing that could turn.
Once the shot's yaw turns the whole figure, the two stacked: the face went 49 degrees
past the shoulders and, with a head joint that is not the neck, the skull swung off
the collar.

Found by forcing every pose to idle — heads back on the shoulders — which separated
"the rig is broken" from "the pose is wrong" in one render.

## 6. Ninety degrees is a view in which nobody has a face

`build_face` paints features on the front plane of the head. At yaw 78 both men were
edge-on, so the lens saw the *side* of a head with no features on it — and the
stranger, whose skin is very pale, read as a white slab with a black lid. The fix was
staging, not modelling: 48 degrees shows part of every face while still reading as
"looking down the road for the bus".

Corollary: do not stage a character at 90 degrees unless you want a silhouette.

## 7. Hair that is only a cap leaves a bald skull behind it

No frame in this project had ever shown a character from behind until the yaw fix
made it possible. A cap-style haircut ends at the ears and leaves the back of the
skull bare.

Four attempts to add hair behind the head drew nothing: a 1.5 cm rounded slab (the
rounding radius exceeded the slab's own thickness), the same slab moved to the surface,
a flat plate, and finally a mass filling the rear half of the skull — the last produced
a **byte-identical frame** to the one before it, which proves the boxes were on a head
that is not the one on screen. `build_hair` is only called for `hair_style == 1`; the
cap-style characters go through `build_hair_style`. The fix never landed; it was made
irrelevant by staging them at 48 degrees.

Lesson: a byte-identical frame after a change means the change went somewhere that
does not render. Do not tune it, find which builder draws the thing.

## What is still wrong, stated plainly

- The stranger's skin is near-white and his head is a size larger than the lead's.
- Every shot is the same corner of the same street. The bus arrives off screen, and
  the last two beats ("the bus came", "I got on") have nothing to look at.
- Captions are still prose fragments: "nobody", "already", "he was".
- Arms are separate boxes with visible seams at the shoulders in some poses.
