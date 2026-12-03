# The vision loop, run on `nine` (dense, 39.6 s, 270×480)

Every claim in this file comes from looking at a frame of the encoded film, not from a number. The numbers are printed
beside it where they disagree.

## Frames read

| time | what the frame shows | what the gate said |
|---|---|---|
| 8.0 s | medium shot, head to thigh, word `the` across the chest, warm plank wall behind | on-body 4.6 % — the gate did not see the word on the body |
| 12.0 s | same framing, word `went` centred low on the torso | on-body 2.9 % |
| 18.33 s | word `nothing` filling a third of the width, mouth open, eyes as bars | measured "gap, no caption expected" — wrong: the word was on screen |
| 34.6 s | centred, air on both sides, no word on this frame | "clip L, subject x 0.00–0.92" — wrong: nothing touches the edge |

## What the loop found

1. **The caption sits on the character.** In every sampled frame the word is printed across the chest, not beside or
   under him. That matches the lane (the reference does the same) but it means `frame_qa`'s overlap check cannot be a
   gate: its probe measures 2–6 % on frames where the whole word is on the body, so the number is not measuring overlap.
2. **The actor has no contact with the floor.** No shadow, no AO where the legs meet the boards. He reads as a cut-out
   standing in front of a wall — the strongest "cheap" signal in the frame, and the one thing the reference never shows.
3. **The face is a flat mask.** The mouth is a black rectangle, the eyes are bars, and there is no shading across the
   head: the character is excluded from the shadow map (a documented choice in `toon.c`) so the key light does not fall
   across him at all.
4. **The room is empty at this angle.** The plank wall and the boards are there, but nothing occupies the middle third of
   the frame behind him: no furniture, no door, no objects. The reference fills that space.

## What the tooling learned

- `frameqa`'s subject mask cannot tell the set's blue-grey door panels from the shirt: after the grade, rule 3 (skin) put
  the bbox at x 0.00–1.00 on a frame with air on both sides. Fixed by anchoring the body on teal + hair and taking the
  largest connected run, but the clip flag stays informational.
- The caption detector read a 3-px specular dot on the shirt as a caption (48 % on-body, 6 colours) on four frames. A
  caption narrower than 6 % of the width is no longer read as one.
- A missing caption is now reported, not failed: the title device fades each word in, and a sample taken on the fade finds
  no white over 232. Three of 119 frames read that way while the word was plainly on screen.

## Next, in the order the frames demand it

1. Contact shadow under the actor (a projected ellipse in the floor material, cheap, no shadow map needed).
2. One prop in the middle third: the doorway already exists in the set, put the camera arc so it is behind him on at
   least two of the six angles.
3. A shading term on the head: a wrap term or a fake AO ramp keyed to distance from the body centre, so the face is not
   flat.
