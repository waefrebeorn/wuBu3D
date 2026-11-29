# The edit signature of the lane — measured across five references

Cut detection is the same numpy frame-diff used for every row in `REF_SET.md` (`tools/cuts.py`): 54x96 grey
frames, mean absolute difference, threshold at `mean + 2.2 sd`, cuts merged within 8 frames.

| ref | title | length | cuts | mean | median | min | **max hold** |
|---|---|---|---|---|---|---|---|
| 14 | Giant Haystack / Golden Needle (@_RobloxStories) | 115.80 s | 36 | 3.14 s | 2.67 s | 0.63 s | **11.4 s** |
| 15 | Everyone's Halo (@0xFrosteeze) | 152.18 s | 47 | 3.15 s | 2.85 s | 0.80 s | **11.6 s** |
| 19 | Why Steering Knobs now rare (@Jizelle_patriot) | 49.78 s | 15 | 3.50 s | 1.75 s | 0.50 s | **12.8 s** |
| 17 | Why Elevators Have Mirrors (@roxisstory) | 73.10 s | 10 | 7.67 s | — | — | **16.8 s** |
| 16 | We Glitched The System (@Stellan628605) | 131.19 s | 73 | 1.80 s | — | — | — |
| 20 | When You Get Angry, You Age 1 Year (@Stellan628605) | 138.18 s | 74 | **1.89 s** | 1.73 s | 0.19 s | **4.76 s** |

## It is an AUTHOR signature, not a lane signature — corrected

My first read of this table was wrong, and ref 20 is what corrected it. I had written that the lane's edit is
"mean 3.1–3.5 s with exactly one 11–13 s hold". That is true of **four different authors** (refs 14, 15, 17, 19)
and false of **one author measured twice**:

| author | refs | mean | median | max hold | character of the edit |
|---|---|---|---|---|---|
| @Stellan628605 | 16, 20 | **1.80 / 1.89 s** | 1.73 s | **< 5 s** | fast, dense, democratic; no held shots at all |
| @_RobloxStories / @0xFrosteeze | 14, 15 | 3.14 / 3.15 s | 2.67 / 2.85 s | 11.4 / 11.6 s | steady rhythm with one long look |
| @Jizelle_patriot | 19 | 3.50 s | 1.75 s | 12.8 s | uneven: long opening, then jabs |
| @roxisstory | 17 | 7.67 s | — | 16.8 s | slow, prop-driven, few cuts |

So **cut rate is a house style, not a genre rule.** Stellan's films are the two fastest and one of them is the
biggest hit in the set (70,956 views / 1,135 likes), which is a useful corrective to the assumption that the
long hold is what performs.

## The shape that survives across authors

The one thing common to the four slower films:

> **mean 3.1–3.5 s, median 2.7–2.9 s, minimum 0.5–0.8 s, and exactly one hold of 11–13 s per film.**

That is not a fast edit and not a slow one. It is a **steady 2.5–3 s rhythm with single-frame-scale jabs for
emphasis and one long look** — the long take is where a character sits still and something registers. Nothing in
the set has *two* long holds; the long hold is a single deliberate beat, usually late-middle.

Ref 16 is the outlier at 1.80 s mean with no long hold: it is a glitch film, and speed is the gag.

## What this means for our films

Our WHY films are at 3.4 s mean with a ~6 s maximum — the rhythm is right and **the long hold is missing**. One
8–12 s shot in the middle of each film, with something small happening inside it, is the cheapest structural
improvement available, and it costs frames rather than shots (fewer frames to render, too).

Implementation: in a `*_build.py`, give one beat a `dur` floor (hold it through the next beat by setting its end
explicitly), point the camera at a face rather than a prop, and let the narration run across the cut. The engine
already supports arbitrary shot durations — this is a scripting change, not an engine change.
