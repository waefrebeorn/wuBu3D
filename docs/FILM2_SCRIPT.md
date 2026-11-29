# FILM 2 — "NPCs Don't Stop Walking"

Built to the formula in `docs/STORY_FORMULA.md` (rule → hook → life under it → the one kid → but one day →
crisis → twist → cliffhanger), with the devices from `docs/REF16_STUDY.md` carrying the plot.

## The rule

> In this town everyone is an NPC. NPCs walk their route. Stop walking, and the town deletes you.

Everyday (walking), has a price (deletion), and is a picture (a row of people on a loop, and a nametag that
changes).

## The script (one line = one shot)

| # | narration | picture |
|---|---|---|
| 1 | At 9:14 I stopped walking. | extreme close on WUBU's shoes, mid-step, frozen |
| 2 | The street kept going without me. | wide: the citizen row walking past him, he is still |
| 3 | In this town everybody is an NPC. | the row, each with a tag over its head |
| 4 | NPCs walk their route. | a top-down-ish wide of the pavement, four routes as lines? (see below) |
| 5 | Stop walking, and the town deletes you. | the panel: `RULE: ROUTE REQUIRED` |
| 6 | My route was four metres long. | wide: the stand, WUBU pacing between two marks |
| 7 | Stand. Smile. Sell a dog. Stand. | four quick shots, one per verb — 0.4 s each |
| 8 | I knew every crack in that pavement. | insert: the pavement under his feet |
| 9 | Then one Tuesday the car didn't come. | wide: the empty road where the car should be |
| 10 | So I went to look. | he steps off the sidewalk — glitch on the first step |
| 11 | The town noticed at 9:14. | panel red: `NPC 8: OFF ROUTE` |
| 12 | It did not shout. It edited. | the citizen row: one tag turns grey and vanishes |
| 13 | First my name went. | close: his tag flickers from `WUBU [NPC 8]` to `[ ]` |
| 14 | Then the stand. | the stand is gone — just pavement |
| 15 | Then me. | his outline tears (glitch), the street shows through |
| 16 | So I grabbed a route that wasn't mine. | he steps into the row, between two citizens, matching their walk |
| 17 | The town put me back. | panel green: `NPC 3: ROUTE OK` |
| 18 | New route. New name. | close: tag now reads `CITIZEN [NPC 3]` |
| 19 | I sell hot dogs on Main Street. | wide: the stand is back, and it is not his |
| 20 | The car came back at 9:15. | insert: the car, but it stops in front of him |
| 21 | It has a name tag now. | close: over the car, a tag: `TRAFFIC [NPC 3]` |
| 22 | So do I. | close: his tag `CITIZEN [NPC 3]` — the same number |

Last line flips the rule: he survived by becoming someone else's route, and the town is now running two NPC 3s —
which is exactly the crime the first film's narrator was banned for. Nice loop.

## Needs from the engine

Already built for MAIN ST: `WU_SET_CITY`, tags, panel, glitch, word-timed cut.
New for film 2:
- **a tag that changes on a beat** — the script already allows per-shot tags, so "flicker to `[ ]`" is two shots;
- **clip/visibility** — "the stand is gone" is just a set flag (draw the stand or not), one `int` on the shot;
- **a walking loop** for the citizens: `cast_pose_walk` exists (`P_WALK`), and a route is a repeating path
  from the shot clock — no new animation system;
- **the car with a tag**: tags are projected from a world point, so a tag over the car needs the tag's anchor
  to be the car's position, not an actor's. Add `tag_c` anchored to `(x,y,z)` given on the shot.
