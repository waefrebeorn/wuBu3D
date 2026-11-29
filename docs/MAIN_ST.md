# MAIN ST — the first film shot on the street

`renders/main_st.mp4` · 540×960 · 30 fps · 42.5 s · 20 shots · 37 captions · one narrator

## Why it exists

Ref 16 (@Stellan628605, "We Glitched The System") is 131 s and 73 cuts of a city street where the world's
rules are *shown*: a nametag over every head, a green system panel, a frame tear when someone walks through
solid geometry. This film is the smallest complete thing that uses all three devices, in the same street,
with the same camera language — a first-person narrator who is an NPC on Main Street and finds a ninth NPC
where the map says eight.

## The cut

| # | beat | shot | devices |
|---|---|---|---|
| 1 | I sell hot dogs on Main Street. | wide, the stand, the sign | tag `WUBU [NPC 8]` |
| 2 | Same car. | insert of the car crossing | — |
| 3 | Same dogs. | insert of the stand | — |
| 4 | Same eight smiling people, | wide of the citizen row | two tags |
| 5 | every single day. | close on WUBU | tag |
| 6 | Then one Tuesday, | second wide, other side of the street | — |
| 7 | I counted nine. | close | tag `COUNT 9` |
| 8 | So I stepped off the sidewalk. | wide, walking into the road | — |
| 9 | The road did not like that. | ground-level, road | **glitch** |
| 10 | MAP, Main Street. | wide | **panel** |
| 11 | NPCs, nine. | medium | **panel** |
| 12 | Server, stable. | medium, closer | **panel** |
| 13 | Stable. Eight NPCs, and me. | medium | tag |
| 14 | So who is the ninth? | close | — |
| 15 | Unregistered entity detected. | medium | **panel, red** |
| 16 | Right. Me. | extreme close | **glitch** |
| 17 | Now the stand is empty, | the stand, empty | — |
| 18 | the car is on its third lap, | insert | — |
| 19 | and everybody is still smiling. | the row again | two tags |
| 20 | Say hi to the new guy. | close on the replacement | tag `NEW GUY [NPC 8]` |

## How the timing is made

The narration is one TTS pass, then `faster-whisper small.en` transcribes the finished wav with word
timestamps. Beats are aligned by matching each beat's words against that transcript; captions are the same
words regrouped 1–3 at a time. So the cut lands on the narrator's actual words in *this* recording, not on a
character-count estimate — which is what makes 42 seconds feel cut rather than assembled.

`tools/short_build.py` → `tools/short_script.h` → `make short` (same host as the cartoon, `toon.c`).

## What it is missing against the genre

See `docs/STORY_FORMULA.md`: no rule stated in the first two lines, no staged "but one day", no twist that
turns the rule on itself, no cliffhanger, and the sound bed has one horn and a glitch stab where the genre
wants a small sound on every beat. Those are film 2's job.
