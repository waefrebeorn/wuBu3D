# Nobody could turn: B's yaw was measured from a camera that did not exist yet

Seen, not measured. Same shot, same frame, four renders:

- `WU_FORCE_YAW=90` on the lead — he goes into a proper profile, narrow, one arm showing, head edge-on. **The renderer
  honours yaw.**
- The document's own `"b": {"yaw": 168}` — the second man stands square to the lens, face on, in every frame of every
  two-hander.
- `WU_YAWDBG2` printed at the draw: `byaw 19.4 deg` for a shot asking 168.
- After the fix — the second man stands with his back to the lens, no face, shoulders narrowed, while the lead still
  faces camera.

## The cause

`filmc.c` baked B's body yaw inside the per-shot loop:

```c
double lyawb = atan2(eye[0] - b2[0], eye[2] - b2[1]);
s->byaw_deg = lyawb + q->b_yaw;              /* degrees, from the direction of the lens */
```

`s->eye` is assigned **later in the same function** — lines 1247, 1282 and 1304 are the lens solver, and they all run
after the shot's b-yaw is computed. At the moment `atan2` ran, the eye was still zero, so the angle it measured was the
direction from an origin standing in the middle of the set to the other man: about -149 degrees. 168 plus -149 is 19.

There was a second bug stacked on it: the field is named `byaw_deg`, the emitter multiplies it by pi/180 to get radians,
and this line had already stored radians. So the value was wrong twice over and the two errors very nearly cancelled
into a plausible-looking small number — which is why it survived: 19 degrees looks like a staging value, not a failure.

## The fix

The author's angle is kept (`byaw_auth`) and the bake moved to a pass that runs after `make_shots`, when every eye is
final:

```c
const float lyawb = atan2f(s->eye[0] - s->b2[0], s->eye[2] - s->b2[1]);
s->byaw_deg = lyawb * 57.2957795f + s->byaw_auth;
```

`FILMC_YAWDBG=1` prints each bake: `eye (-1.56,12.00) b2 (1.62,2.75) lens -19.0 + auth 168.0 = 149.0 deg`.

## What it unblocks

A document can now stage a profile and a back. That is the difference between two men in a lineup and a scene: the beat
"he watched the road and said nothing" has a man with his back to us while the other faces front, and the frame says so.

## Order of operations is the bug class

Any value derived from the camera must be computed after the camera is solved. This file computes the eye in three
places, all below the shot loop, so anything that reads `s->eye` earlier in that loop is reading a placeholder. Grep for
`s->eye[` and check the line number against the assignment before trusting a derived angle.
