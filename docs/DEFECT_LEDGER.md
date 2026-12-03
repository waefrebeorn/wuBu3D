# Defect ledger

The list I work from. A defect is here only if a measurement or a frame shows it; a fix is here only with the
number that changed. Nothing gets "fixed" by editing until it looks better.

## Fixed, with the measurement that proved it

| # | defect | proof | fix |
|---|---|---|---|
| 1 | body yaw derived from the lens (`ayaw = toon_yaw_to_lens(lens_yaw + off)`), clamped so it could never face away -- the actor had no orientation of his own and the set appeared to swing around him | one frame: world mode shows his back where lens mode shows his face | `ayaw = sh->ayaw`; `WU_LENS_YAW=1` restores |
| 2 | camera never locked: `toon_motion_dial()` defaulted to 5.0 = a truck of `0.12*5*dist` on every shot plus a 2.7 s and a 3.9 s sway | still shot, corner crop: 22,411 of 25,600 bytes differ 10%->90% | default 0 |
| 3 | push `0.02*dist*u` on every shot, not scaled by the dial at all | same | scaled by the dial |
| 4 | no shot ever had a step: the gait existed but was reachable only by authoring `pose: 4`, and every document used 0/6 | 5-frame strip: legs identical across a 4 m walk | a travelling shot walks unless a line is spoken |
| 5 | the stride was passed as *yaw* (`cast_joint_rotate(c,i,yaw,pitch)`), which twists the legs about the vertical -- invisible front-on | forced 1.30 rad: splays in pitch, splayed nothing in yaw | moved to pitch |
| 6 | fixed 5.6 rad/s stride for every shot, so speed never matched the ground | 6-frame strip after: legs alternate | rate `2*pi*speed/1.30`, speed = path/duration |
| 7 | the aim solver re-aimed inserts onto the actor (every cutaway was a portrait) | header said `aim (-0.60 1.15 -3.50) from 2.47 m`, frame was his face at 2.47 m | `if (!ins && !(aim && aim[0]=='0'))` |
| 8 | `tr[7][4]` initialised with 11 rows: four trunks silently dropped, reverse shots against flat fog | vision check "still open sky" | `tr[11][4]` |
| 9 | chalk box centred 0.341 on a trunk face at 0.340 (half-depth 0.010) -- half buried | two bright runs only after 0.356 | z 0.356 |

## Measured, NOT broken

- **Rain draws.** THE GREEN, `WU_RAIN=1` vs off: 920,890 of 921,600 bytes change, mean delta 7.73, max 136,
  streaks legible. Films with no rain had `weather: ""`.
- **The render is deterministic.** Same frame twice: 0 bytes differ.
- **The rail set draws.** Frame 400 with and without `WU_HIDE_ALL`: 525,818 of 921,600 bytes, mean delta 9.79.

## Open

1a. **The ground shadow is a hard-edged wedge.** A zoom on his feet shows a straight-edged dark polygon with no contact
   falloff -- it reads as a hole in the floor, not a shadow. The shadow term has no penumbra and no occlusion test.
1. **The platform does not read as a platform.** Rails exist (20 m steel bars at z +-0.72, y 0.19, 26 sleepers) and
   the set covers 57% of the frame, but the paint reads as a dark room of beams on a lavender floor: no track
   vanishing point, no platform edge, ballast lit to a flat wash. Next step is a camera along the track to prove the
   rails converge, then material and geometry work -- not a blind retune.
   Progress: rails brightened 0.52 -> 0.82 with a 0.14 m section, ballast darkened 0.24 -> 0.15 so the bed is a shape.
   Two of three frames changed (md5 differs); the third is unchanged because no rail is in it. The rails still do not
   pass anywhere near where the actor stands, so the set remains unreadable at character distance.
2. **Gait phase uses absolute film time**, so a cut mid-stride jumps the cycle. Should be seeded per shot.
3. **Captions clip the bottom edge on downward-tilted shots** -- the `y0 > 0.70` clamp bounds the lane, not the tilt.
4. **`tools/wubu_selftest.sh` field indices are still wrong**; STATIC/WALK classification is not trustworthy yet.
5. **A travelling mark can leave the frame** -- `plancheck` flags the end point, the documents ignored it.

## Reference grammar, four films measured

| film | duration | cuts | mean shot |
|---|---|---|---|
| _RobloxStories 2128519536626598319 | 113.17 s | 77 | 1.47 s |
| _RobloxStories 2128525142791798784 | 105.9 s | 48 | 2.21 s |
| _RobloxStories 2128536490276008075 | 119.88 s | 95 | 1.26 s |
| roxisstory 2128554674433540470 | 63.41 s | 14 | 4.53 s |

Cut rate is not what makes my films read wrong: the genre spans 1.26-4.53 s per shot and mine sit inside it. What
it has that mine did not: a locked or deliberately placed camera, a body that performs, and cuts to the object the
line names.
