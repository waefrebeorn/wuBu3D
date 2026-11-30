# REFERENCE CORPUS — everything measured, in one list

Fifteen films from seven accounts, every one read by `tools/study_ref.py` at 2 fps, 180×320, box-filtered; cuts are
mean-absolute frame difference with a 0.35 s cluster guard. Same tool, same settings, every row.

| # | film | account | len s | cuts | mean shot | luma | sat | caption h |
|---|---|---|---|---|---|---|---|---|
| 1 | My Dad Lost His Voice | @Stellan628605 | 109.8 | 87 | 1.25 | 123.9 | 0.416 | 0.159 |
| 2 | Knock Out My DAD.. Win $500 | @Stellan628605 | 114.4 | 86 | 1.32 | 128.7 | 0.386 | 0.135 |
| 3 | Strongest Man vs My DAD | @Stellan628605 | 125.8 | 95 | 1.31 | 125.3 | 0.341 | 0.132 |
| 4 | Three Seconds On The Ice | @Stellan628605 | 145.0 | 104 | 1.38 | 87.6 | 0.500 | — |
| 5 | He Paid Me $1M to Slap Him | @Stellan628605 | 100.9 | 75 | 1.33 | 139.2 | 0.358 | — |
| 6 | He Spilled Tea on Japan's Deadliest Samurai | @emilycarteas | 72.4 | 51 | 1.39 | 135.6 | 0.403 | 0.146 |
| 7 | when Sword That Couldn't Cut an Apple | @emilycarteas | 77.8 | 56 | 1.37 | 98.4 | 0.544 | 0.091 |
| 8 | Why Escalator Steps Have Grooves | @Jizelle_patriot | 62.5 | 44 | 1.39 | 101.0 | 0.440 | 0.138 |
| 9 | Why Samurai Swords Are Curved | @Jizelle_patriot | 66.7 | 44 | 1.49 | 66.7 | 0.557 | — |
| 10 | We Can't Turn Around | @brooklyn9_84 | 140.4 | 95 | 1.46 | 74.6 | 0.502 | — |
| 11 | How a Haircut Started a War | @roxisstory | 58.7 | 34 | 1.69 | 100.4 | 0.523 | 0.109 |
| 12 | Why an Army Ran From Forty Goats | @roxisstory | 65.9 | 43 | 1.50 | 75.8 | 0.577 | — |
| 13 | Part 2: She turns out to be special | @unwuchu | 128.2 | 88 | 1.44 | 132.6 | 0.352 | — |
| 14 | You can pause time for 10 seconds | @justblox12 | 71.8 | 52 | 1.36 | 113.9 | 0.441 | — |
| 15 | Girls in Japan Confess Love With Erasers | @chloewright_5 | 64.6 | 49 | 1.29 | 145.7 | 0.480 | — |

## Derived targets

- **mean shot 1.40 s** (n=15, min 1.25, max 1.69, σ small enough that no film escapes the band)
- **film length ~94 s mean** (58.7 – 145.0) — i.e. one to two and a half minutes, not 50 seconds
- **saturation 0.455** (0.34 – 0.58)
- **mean luma 110** (66.7 – 145.7) — a wide band; the constant is not the level but the use of range, every film
  reaching 130–200 at the top
- captions 0.09 – 0.16 of frame height where a detector could find them; **looked at rather than measured**, they are
  one or two small words in white with a thin dark outline and no plate

## What the number that is NOT in this table says

Fifteen films, seven accounts, seven different visual styles — 3D Roblox avatars, 2D cut-out animation, painted
backdrops — and the cut rate never leaves 1.25–1.69 s. **Editing is the invariant; art style is not.** That is the
single most reliable lesson in the corpus and it is the one I got wrong for weeks.

## Visual notes from looking at the frames (not from measurement)

- @Stellan628605 — textured Roblox avatars: sculpted hair (spikes, bowl cuts, curls), printed clothing with legible
  text, held props (a hamburger, a sword). Sets are detailed suburbs: siding, gutters, door frames, garage doors,
  shrubs, a bright sky with cumulus. Subject 60–90% of frame, cropped at head or waist.
- @roxisstory — 2D flat cut-outs: oval faces, dot eyes, stick limbs, painted throne room / snow / castle-window
  backgrounds. Character 40–70% of frame, done in a different medium entirely.
- @emilycarteas, @Jizelle_patriot — 3D, Japanese-history subjects, warm wood-and-lacquer palettes, food props.
- Common to all: no caption plate, no floating labels, no visible HUD. Fast cuts, single-word type, close framing.

## The measurements that were wrong, and why

- "caption height 0.145" came from a brightness-band detector that was finding a **diagnostic HUD plate**, not type.
  The plate was a 330×132 dark rectangle with a red rim drawn from each shot's tag string. Blowing frames up 3× and
  looking at them is what found it; no number in my table ever would have.
- "exposure target 130" was invented from two samples. Five more films put the truth at 66.7–145.7.
- Cut rate, saturation and the absence of a caption plate are the three claims that survived being looked at.

## How to add to this list

`PYTHONPATH=/opt/data/shitpost-box/pylibs python3 tools/ref_intake.py <x-post-url>`
→ metadata, download, measure, append to `docs/REF_INTAKE.json`, echo one line. Run **one at a time**: concurrent
writers clobber the JSON (three runs in parallel left one row instead of five).
