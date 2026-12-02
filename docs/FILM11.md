# FILM11 — "The Door On The Third Floor"

Written to the callback budget **before** any beat was staged, which is the first item in `docs/PLAN.md`. The script was
measured with `tools/story_shape.c` on the caption cards alone, in a bare header, in under a minute and before a single
frame was rendered.

## The script (13 cards, 52.8 s)

1. I work nights in an empty office block.
2. Twelve floors, and nights I walk the floors twice a shift.
3. The third floor has one door, and the door is always locked.
4. I check that door every night. Locked. I write LOCKED in the log.
5. One night the door was open.
6. I stood in the corridor and did not go in.
7. The log said LOCKED. My handwriting. That night.
8. I wrote it at 3:40. The door was open at 4:10.
9. So I went in. The door opened onto a stairwell going down.
10. Twelve floors, and the block has no basement.
11. I closed the door and locked it and wrote LOCKED.
12. The log said LOCKED. My handwriting. Not my shift.
13. I work nights in an empty office block.

**Measured: callback 0.43, longest dead stretch 4.6 s, densest payoff at 93%.** Best in the tree on both counts
(film2 0.27, why 0.29, toon 0.23, film10 0.36). The nouns that carry it: door, locked, log, handwriting, floors, nights
— each one said early and paid off late, which is the whole trick: a callback is a promise the last card keeps.

Two drafts failed the budget before this one did, and the drafts are the reason the numbers exist. The first measured a
**16.6 s dead stretch**: the entire setup was new nouns, so for sixteen seconds the film introduced and never returned.
The fix was not more words, it was moving `nights` and `floors` into the second card so the first promise is kept at
7.2 s.

## The beat sheet, with the size class named

The ladder is the grammar `cut_grammar` measures, so it is designed to instead of repaired after the render. No two
adjacent beats share a rung.

| # | beat | class | note |
|---|---|---|---|
| 1 | hook, his face at night | 1.70 close crop | the one frame guaranteed to be seen |
| 2 | the block, exterior or lobby | 0.34 wide | establishes the twelve floors |
| 3 | corridor, walking | 0.62 medium | |
| 4 | the flights | 0.34 wide | |
| — | **insert: the log book**, page reading LOCKED | — | no subject, aimed at the page |
| 5 | the door, three floors up | 0.88 close | |
| 6 | hand on the handle | 0.62 medium | |
| — | **insert: the clock at 3:40** | — | the time is a line in the script |
| 7 | corridor, door at the end | 0.34 wide | |
| 8 | his face, listening | 1.45 close | |
| — | **insert: the door standing open** | — | the turn, seen as an object |
| 9 | him at the threshold | 0.56 low wide | |
| 10 | the stairwell going down | 0.88 close | |
| — | **insert: the floor sign "3"** | — | |
| 11 | closing the door | 0.62 medium | |
| 12 | the log, hand writing | 1.70 close crop | second hand, the payoff as a picture |
| — | **insert: the log page again, different handwriting** | — | |
| 13 | the empty block, lights off | 0.34 wide | |

Five inserts in 53 s, every one an object a line names. The rate the references run at is higher; this is the minimum
that keeps the film from being a talking head.

## Staging, decided before the camera

- The guard is **A** every shot; there is no second character, so no reverse and no 180° problem. What replaces it is
  the **space**, which has to be legible: the same corridor shot from two ends, the same stairwell up and down.
- Every beat gets a mark. A beat with no mark puts the actor at the look point, which is how two cutaways in film2 came
  back as portraits of the lead.
- The inserts are staged **after** the alignment call, aimed so the subject is off frame (item 57).

## What has to be true before the full render

- `story_shape` ≥ 0.40 callback, ≤ 8 s dead — **0.43 / 4.6, already measured on the script**
- `cut_grammar` 0 jumps, 0 nudges, ≥ 5 distinct classes
- `pace` mean ≤ 1.6 s, nothing over 2.7 s (the competitor's ceiling)
- `lipsync_score` ≥ 0.90 and no silent frame with an open mouth
- `framing_gate` 0 outside 0.05, `vis_gate` worst shot median ≥ 0.9
- `coverage` all eight sectors used
- one 15 s excerpt watched by eye before the full render, because four defects in the last six items passed every gate

## Open risks

- No basement is the premise and the stairwell going down is the image. If the set has no basement geometry the insert
  has to sell it with darkness and a handrail, not with a room we do not have.
- Five inserts is fewer than the references. If the cut rate lands above 1.6 s mean, the cheap fix is another insert,
  not a longer shot.
