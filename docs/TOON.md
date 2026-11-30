# ONE CARTOON — the first film on the toon host

`tools/toon.c` renders a cartoon rather than a camera test: two characters in one room, choreography
per shot, and mouths driven by the voice track. `tools/toon_build.py` is the edit — it generates the
TTS lines, measures them, lays the shots out from those durations, writes `tools/toon_script.h`, and
mixes the score under the voice with a ducking gate.

## The film

| | |
|---|---|
| title | ONE CARTOON |
| length | 47.13 s |
| canvas | 540 × 960 (9:16), 30 fps, 1414 frames |
| shots | 15 |
| cast | JAMES (human, teal shirt, curly orange hair), WUBU (agent, grey, flat cap) |
| sets | SIGN (the room with the board), WOODS, WORKSHOP (the crate hoard) |
| audio | two edge-tts voices (en-US-GuyNeural / en-GB-RyanNeural), 12 lines, synthesised score |

## What made it a cartoon and not a contact sheet

1. **Two characters in one shot.** `cast_draw_at()` places a rigged body anywhere with a yaw; the
   previous host could only draw one cast at the origin.
2. **Choreography.** The rig is exposed (`cast_joint_rotate` + `cast_apply_pose`) and `toon.c` owns
   seven poses: stand, talk, point, shrug, walk, lean, listen. The walk shot interpolates the mark.
3. **Mouths on the voice.** The body carries eyes and brows only (`CastLook.face == 2`); the mouth is
   a separate box whose height comes from the RMS envelope of the line being spoken, sampled at
   60 Hz from the real TTS wav. Not a sine wave, not a fixed flap.
4. **A cut per line.** Shot durations come from the measured line length plus pads, so every cut
   lands on speech rather than on a guessed grid.
5. **Contact shadows.** `shadow_planar` puts both characters on the floor; without it they hover.
6. **Captions after the tonemap.** Drawn after ACES, or the white type comes out grey.

## Bugs this film found (all fixed in place)

- `film_light_after` marks light 0 **directional** for the daylight woods; nothing cleared the flag, so
  the next interior was lit by a "directional light at 67" and every frame after the woods went white.
  A single-frame render never saw it because a throwaway process starts with the flag at zero.
- The ground strips were one 32 m quad per depth step. `tex_tri` has no near clipping — it refuses a
  triangle with any vertex behind the eye — so an off-axis camera lost the whole near ground and the
  frame showed sky where the grass was. The strips are now divided across as well as in depth.
- `mk_box`'s head joint sits 11 cm behind the face; a mouth anchored on the rig floats in front of
  the chin. The mouth is placed from the body geometry instead.
- A hand-rolled yaw matrix (`m[2] = -s`, `m[8] = +s`) is the *inverse* of `m4_trs`'s basis, so the
  body turned one way and the mouth the other — it landed inside the head.
- The workshop pile was stacked six crates high (6.6 m) in a 3 m room.

## Rebuild

```
python3 tools/toon_build.py --build     # TTS + script + compile (needs edge-tts on PYTHONPATH)
./toon /tmp/toon/final.y4m /tmp/toon/cues.wav
ffmpeg -i final.y4m -i /tmp/toon/mix.wav -c:v libx264 -crf 20 -pix_fmt yuv420p -c:a aac out.mp4
```

## The host is four files, not one

`tools/toon.c` is the staging — actors, poses, the shot loop, the camera move, the light rig, the contact shadow
(item 25, 621 → 521 lines). The rest of the host lives beside it, and every one of them was moved out because the
staging loop had grown a second job:

| file | what it owns | why it can be a file |
|---|---|---|
| `tools/toon_hud.c` | nametag plate, system panel, glitch tear | screen-space pixels, no shot list (item 24) |
| `tools/toon_titles.c` | the caption line, the tag plates, the diagnostic panel | takes anchors and strings, not a `ToonShot` (item 25) |
| `tools/toon_sky.c` | the sky plate and its one-per-size cache | reads `(w, h)` and `t` only (item 25) |

`TOONSRC` in the Makefile names all four; `make titles_gate` holds the line counts and the cross-TU calls, and
`split_gate` holds the same kind of claim for the figure and the HUD.
