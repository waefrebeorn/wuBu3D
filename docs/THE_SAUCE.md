# THE SAUCE — measured, not guessed

Six references from the same corner of X, read with `tools/study_ref.py` (frames over a pipe at 2 fps, 180x320;
cuts from mean absolute frame difference with a 0.35 s cluster guard; palette by k-means; caption band from the
brightest row-run in the lower 40%).

## The numbers

| ref | author | length | cuts | mean | median | max | luma (min→max) | sat | caption h |
|---|---|---|---|---|---|---|---|---|---|
| My Dad Lost His Voice | @Stellan628605 | 109.8 s | 87 | **1.25 s** | 1.0 | 2.5 | 123.9 (54→195) | 0.416 | 0.159 |
| Knock Out My DAD | @Stellan628605 | 114.4 s | 86 | **1.32 s** | 1.0 | 3.0 | 128.7 (81→181) | 0.386 | 0.135 |
| He Spilled Tea on Japan's Deadliest Samurai | @emilycarteas | 72.4 s | 51 | **1.39 s** | 1.0 | 4.0 | 135.6 | 0.403 | 0.146 |
| **mine — bus film** | — | 54.2 s | 11 | **4.50 s** | 4.25 | 7.5 | **80.8** (61→109) | 0.253 | **0.055** |

Three references, two authors, one signature:

- **a cut every 1.25–1.40 s, and never a shot longer than 4 s**
- **mean luma 124–136, and the range is used: 54→195**
- **saturation 0.39–0.42**
- **captions 13–16% of frame height** — three times mine

That is the whole gap in four numbers, and every one of them is something I can hit without new art: cut 3× faster,
lift exposure, warm and saturate the grade, and set captions at 0.14.

## The titles say the rest

> My Dad Lost His Voice · Knock Out My DAD.. Win $500 · Strongest Man vs My DAD ·
> when Sword That Couldn't Cut an Apple then.... · How a Haircut Started a War · He Spilled Tea on Japan's Deadliest Samurai

Every one is a person, a stake, and a turn. Not one is an explanation. My lane was "why school buses are yellow" —
an entry, read aloud. That is the genre error behind "listens like a wiki article bleh", and no amount of geometry
fixes it. The crossing film is now written as a character: a man who waits at the zebra for a bus that stopped
running, because the crossing is the only thing in town that still stops for him.

## What to hit, in order

1. **Cut every ~1.3 s.** (done: each beat is now three shots — wide, medium, close)
2. **Mean luma 130.** Exposure is the second-biggest lie in my frames; 1.28 gain plus warm shadows has taken 65→92,
   still short of 130.
3. **Captions at 0.14 of frame height**, lower third centred at ~0.69. (done: 0.145 at y=0.70)
4. **Saturation 0.40.** Mine measures 0.25 — the grade's +16% is not enough on a grey-blue base.
5. **Never a shot with no subject**, and never a floor with no texture. Both came back as bugs.

## Method note

Numbers come from the same tool on the same settings for the references and for my own films, so the table is a
like-for-like comparison rather than an impression. When a reference arrives, `tools/ref_intake.py <url>` fetches it,
measures it and appends to `docs/REF_INTAKE.json` — no hand-running of curl and ffprobe.
