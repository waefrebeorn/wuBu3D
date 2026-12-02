# PLAN — how the next short gets made

This is the plan the last six items earned. Every number in it was printed by a tool in this tree; nothing here is a
preference dressed as a rule unless it says so.

## What the measurements say the films get wrong

| layer | instrument | what it reports now | target |
|---|---|---|---|
| cut rate | `pace`, `wu_refstat` on the corpus | film2 mean 1.457 s, longest 2.370 | references 0.99–1.40 mean, 2.27–2.73 ceiling — **inside** |
| cut grammar | `cut_grammar` | 0 jumps, 0 nudges, 6 same-size pairs (all reverses) | 0 jumps, 0 nudges — **inside** |
| framing | `framing_gate` | 0 outside 0.05, 9 tiers, 7 close-ups, 16 wides | keep |
| coverage | `coverage` | 35 subject shots + 6 inserts, 8 sectors used | keep |
| captions | `caption_gate` | 62 cards, 125 words, no function-word card | keep |
| plot | `story_shape` | film2 0.25 callback, 8.4 s dead, pays off 73% | **≥0.35 callback, ≤5 s dead** |
| mouths | `lipsync_score` | **0.955**, 0 silent frames open | keep ≥0.90 |
| look | `wu_refstat` | luma 115.3, sat 0.583 | corpus 94–121, sat 0.37–0.56 — **top of range** |
| sound | `ship_film` | −20.2 dB mean, real audio | keep |

Two things are still guesses and are labelled as such: `story_shape`'s callback threshold and the "pays off before 85%"
idea the tool no longer enforces.

## The plan for the next short, in order

1. **Write the script to a callback budget before writing a beat list.** Every concrete noun gets written down and each
   must come back at least once before the payoff. `story_shape` is the check, run on the caption table after the first
   build, not after the render. Current best in the tree is film10 at 0.34; the target is 0.40.
2. **Beat sheet first, on paper, with the size class of each beat named.** The ladder is the film's grammar: a hook at
   1.70 or tighter, then alternating wide/medium/close with no two adjacent beats on the same rung. This is what
   `cut_grammar` measures, so designing to it is cheaper than repairing after the render.
3. **Decide the inserts while writing the beats**, not after: one cutaway per 12–15 s of dialogue, each naming something
   the line says, each aimed so the subject is off frame. Six in 60 s is the current rate; the references run higher.
4. **Stage the cast before the camera.** Every beat needs its mark chosen — the stand, the kerb, a crossing — because a
   beat with no mark puts the actor at the look point, which is how two cutaways came back as portraits.
5. **Render one 15 s excerpt, then look at it.** The gates cannot see a crop through a cap or a mouth that moves on the
   wrong frame. The eye check has found, in the last six items, four defects that every gate passed.
6. **Then the full film**, because a 60 s render is 6 minutes at 370 ms a frame and there is no reason to spend it before
   the excerpt reads.

## The devil's advocate pass — what a hostile reader says about this tree

- *"You are fixing the same film forever."* Fair. Six items have gone into film2. The counter is that each one produced
  an instrument the other three films now run, and film10's plot was rewritten with two of them. The next item after this
  plan must be a **new film**, not another film2 pass.
- *"Half your thresholds are invented."* True for `story_shape` (0.30 callback, 8 s dead run) and for the 35° nudge
  angle. They are printed as hypotheses; the honest next step is a corpus baseline, and the corpus has no transcripts
  because the references burn captions into the picture and there is no ASR on this box.
- *"The look is at the top of the corpus range."* Luma 115 and saturation 0.58 sit above every reference except the
  1751-like one (120.6 / 0.555). That is a real risk: it reads as toy-bright next to The Chain's 94.7 / 0.372.
- *"270 files, 600-line limit, and the gates are shell and C glued with awk."* The size limit has already forced two
  comment trims in this session alone. The tree wants one more layer of separation — measurement tools that know nothing
  about a specific film — before it wants more films.
- *"Nothing here knows what a good story is."* Correct. `story_shape` counts words coming back; it cannot tell a
  callback from a repetition. The only defence is that a film passing it can still be dull, and a film failing it cannot
  be good.

## Next three items, named

1. A new 45–60 s film, written to the callback budget, staged from the beat sheet, with `story_shape ≥ 0.35` before any
   render of the full film.
2. `look_gate`: luma and saturation of the render against the corpus range, with the 69 films in `REF_INTAKE.json` as
   the band. film2 failing at the bright end is the control.
3. A headroom check in `film_framing.c`: the subject's head-top projection, failing any shot whose skull leaves the frame
   at a class above 1.05 — the hole that let the opening crop ship twice.
