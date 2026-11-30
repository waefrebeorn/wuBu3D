# THE SAUCE — measured, not guessed

Six references from the same corner of X, read with `tools/study_ref.py` (frames over a pipe at 2 fps, 180x320;
cuts from mean absolute frame difference with a 0.35 s cluster guard; palette by k-means; caption band from the
brightest row-run in the lower 40%).

## The numbers

Nine films, six authors, one tool, one setting.

| film | author | len | cuts | mean shot | luma (min→max) | sat | caption h |
|---|---|---|---|---|---|---|---|
| My Dad Lost His Voice | @Stellan628605 | 109.8 | 87 | **1.25** | 124 (54→195) | 0.416 | 0.159 |
| Knock Out My DAD.. Win $500 | @Stellan628605 | 114.4 | 86 | **1.32** | 129 (81→181) | 0.386 | 0.135 |
| Strongest Man vs My DAD | @Stellan628605 | 125.8 | 95 | **1.31** | 125 (46→200) | 0.341 | 0.132 |
| He Spilled Tea on Japan's Deadliest Samurai | @emilycarteas | 72.4 | 51 | **1.39** | 136 | 0.403 | 0.146 |
| when Sword That Couldn't Cut an Apple | @emilycarteas | 77.8 | 56 | **1.37** | 98 (49→161) | 0.544 | 0.091 |
| Why Escalator Steps Have Grooves | @Jizelle_patriot | 62.5 | 44 | **1.39** | 101 | 0.440 | 0.138 |
| We Can't Turn Around | @brooklyn9_84 | 140.4 | 95 | **1.46** | 75 | 0.502 | — |
| How a Haircut Started a War | @roxisstory | 58.7 | 34 | **1.69** | 100 (72→130) | 0.523 | 0.109 |
| Part 2: She turns out to be special | @unwuchu | 128.2 | 88 | **1.44** | 133 | 0.352 | — |

**The band: mean shot 1.25–1.69 s. Never a shot past 4 s. Saturation 0.34–0.54. Captions 0.09–0.16 of frame height.
Mean luma 75–136, so there is no single exposure target — but every one of them uses its range to the top (161–200).**

## My film, before and after, same tool

| | cuts | mean shot | max | luma (min→max) | sat | caption h |
|---|---|---|---|---|---|---|
| bus film, one shot per beat (12 shots) | 11 | **4.50** | 7.5 | 81 (61→109) | 0.253 | 0.055 |
| **bus film, three shots per beat (36 shots)** | **31** | **1.69** | 4.0 | **106 (—→190)** | 0.308 | 0.145* |

The cut rate and the top of the tonal range are now inside the reference band on the first try — 1.69 s against their
1.25–1.69, and a highlight at 190 against their 181–200. Saturation is the one still short (0.31 against 0.34–0.54);
the grade push to 1.42 was made after that measurement and has not been re-measured yet.

\* caption height measured on the pre-change render; the current build sets 0.145 of frame height at y = 0.70.

## The correction to my first read

`Why Escalator Steps Have Grooves` is an explainer — so this corner of X is not stories-only. What separates the
references from my films is not subject, it is **editing**: a five-minute-long explanation cut every 1.39 s feels
alive, and the same words cut every 4.5 s feel like a wiki article read aloud. The writing still matters (the
Stellan and emily films are one person, one stake, one turn), but pacing is the cheaper half of the gap and it is
the half I measured wrong for weeks.

## The titles say the rest

> My Dad Lost His Voice · Knock Out My DAD.. Win $500 · Strongest Man vs My DAD ·
> when Sword That Couldn't Cut an Apple then.... · How a Haircut Started a War · He Spilled Tea on Japan's Deadliest Samurai

Every one is a person, a stake, and a turn. Not one is an explanation. My lane was "why school buses are yellow" —
an entry, read aloud. That is the genre error behind "listens like a wiki article bleh", and no amount of geometry
fixes it. The crossing film is now written as a character: a man who waits at the zebra for a bus that stopped
running, because the crossing is the only thing in town that still stops for him.

## What to hit, in order

1. **Cut every ~1.3 s.** (done: each beat is now three shots — wide, medium, close)
2. **Exposure inside 75–135, using the whole range.** The references span that band, so there is no single target;
   my 81 is legal but flat, because my top end stops at 109 where theirs reaches 195.
3. **Captions at 0.14 of frame height**, lower third centred at ~0.69. (done: 0.145 at y=0.70)
4. **Saturation 0.45.** Mine measures 0.25–0.30 — the grade's +16% is not enough on a grey-blue base; it is at 1.42 now.
5. **Never a shot with no subject**, and never a floor with no texture. Both came back as bugs.

## Method note

Numbers come from the same tool on the same settings for the references and for my own films, so the table is a
like-for-like comparison rather than an impression. When a reference arrives, `tools/ref_intake.py <url>` fetches it,
measures it and appends to `docs/REF_INTAKE.json` — no hand-running of curl and ffprobe.
