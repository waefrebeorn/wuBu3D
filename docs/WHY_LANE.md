# The "why" lane — refs 17 and 18

Two explainers the user sent, measured the same way as ref 16.

| | ref 17 | ref 18 |
|---|---|---|
| title | **Why Elevators Have Mirrors** | **Why Steering Knobs now rare** |
| author | @roxisstory | @Jizelle_patriot (20k followers) |
| canvas | 540×960 | 1080×1920 |
| rate | 30 fps | 30 fps |
| length | 73.1 s | 49.7 s |
| cuts | **10** (mean 7.67 s, max 16.8 s) | **15** (mean 3.50 s, median 1.75 s, opening hold 12.8 s) |
| engagement | 5.7k views / 43 likes in ~1 day | 10.8k views / 49 likes in 3 h |

## What the lane is

A **question as the title**, one narrator answering it, and the answer delivered as a sequence of *props that
make the argument*: the complaints box that overflows, the receipt for $120,000, the FRAGILE crate, the
ELEVATOR plate. The words are few; the picture does the explaining.

- **Not** a first-person story. No "I", no cast of characters, no twist. The subject is the object.
- **Long holds.** 7.7 s mean in ref 17 — the opposite of ref 16's 1.8 s. A prop gets looked at.
- **Painted signage as narration.** "FRIDAY", "COMPLAINTS", "ELEVATOR", "$120,000" are drawn on objects, not
  burned as captions. The captions are 1–3 words at the bottom and only carry the spoken line.
- **Ref 17's look** is a painted 2.5D diorama (flat illustrated people with big eyes, gold frames, patterned
  carpet). **Ref 18** is faster and denser: a long establishing hold, then 1–2 s cuts. Neither is voxel.
- **The explanation is causal**, in three moves: the situation, the incident that broke it, the fix that
  survived. Ref 18 spends its first 12.8 s establishing before it explains anything.

## What this box should take from it

The structure, not the paint. The renderer here is a blocky rasteriser; a painted diorama is a different
medium and swapping one for the other is the substitution the skill forbids. But the lane's grammar transfers:

1. title = the question; the film answers it in the first 10 s and then justifies the answer;
2. one incident as the hinge (the thing that went wrong), staged as a shot;
3. props that carry the words — in this renderer, in-world plates drawn with `text_face_to_buffer`
   (`MAIN ST`, `THE ROOM` already work) rather than captions;
4. long holds on the object, short cuts on the argument.

## Film 3, from this lane and from real history

**Why Traffic Lights Are Red, Amber, Green** — the facts below are checked, and the version most people repeat
is *not* one of them:

- railways ran red for stop, **white for go**, green for caution from the 1830s (todayifoundout, Wikipedia);
- the mechanism the film actually argues: a white light is also what a signal looks like when its **lens falls
  out**, so the system could fail *into* "go" — which is why failure was made to show stop;
- **1868**, London: J.P. Knight's semaphore + red/green gas lamps outside Parliament;
- **1917**, Detroit: police officer **William Potts** added the amber phase because two colours "did not leave
  drivers sufficient time to stop at high speeds"; **1920** he built the first four-way three-lens signal
  (Wikipedia: *William Potts (inventor)*).

**Cut from the film and from this doc:** the story that in 1914 a red lens fell out of a signal, a train read
"go" and crashed, after which green became go. History StackExchange (Q60140) examined it and found no source
that sustains the specific claim — the exact date, the second train and the causal link are embellishments. The
*mechanism* (a missing lens exposes white) is real and is what the film says. Do not put the dated accident back
in the narration.

Structure: the mechanism first (the hook: white could mean go), then the two-colour era, then the swap, then the
road adopting it, then Potts's third lamp. ~17 shots, 58 s.

## The lane, after ref 19

`docs/REF19_STUDY.md` added the missing piece: **one word per caption**, a nervous edit (median 1.75 s, longest
12.8 s), and a warm glow on the object exactly when the narration names it. Films 5–8 follow that grammar; film 3
still uses 2–3-word chunks and has no prop glow.
