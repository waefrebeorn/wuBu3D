# The calibrated corpus — generated from `docs/REF_CALIBRATED.tsv`

**Every number in this section comes from `tools/refsweep.sh` at 30 fps with threshold 12**, the setting that
reproduces the one hand count in the project (ten distinct setups in fifteen seconds of jizelle_patriot's short = 1.5 s
mean shot, measured 1.56 s). Regenerate with `sh tools/refsweep.sh`; do not hand-edit.

**n = 16 films · mean shot 1.154 s** (median 1.165, range
0.80–1.59) · **1533 cuts** · duration mean 108.7 s
(median 66.8, range 53.1–480.0) · luma 104.9
(65.1–155.6) · saturation 0.485 (0.363–0.613).

The `johannes_fetz` entry is a 7.4 s Sega Saturn engine clip with zero cuts and is excluded from every mean.

| film | duration s | cuts | mean shot s | luma | sat |
|---|---|---|---|---|---|
| 2127264743169851821 | 110.2 | 136 | 0.80 | 110.6 | 0.561 |
| 2127079311958253887 | 110.7 | 132 | 0.83 | 124.5 | 0.405 |
| 2127083060814647701 | 145.4 | 173 | 0.84 | 126.9 | 0.363 |
| 2127246120388895202 | 65.9 | 70 | 0.93 | 77.0 | 0.568 |
| 2127027508835230126 | 141.5 | 144 | 0.98 | 108.6 | 0.563 |
| 2127245472511520988 | 65.0 | 65 | 0.98 | 88.8 | 0.612 |
| 2127019746004767054 | 66.9 | 66 | 1.00 | 108.8 | 0.394 |
| 2127108403034284477 | 64.6 | 55 | 1.15 | 145.3 | 0.482 |
| 2126642634718323026 | 71.9 | 60 | 1.18 | 107.3 | 0.431 |
| 2127131720181064064 | 66.5 | 52 | 1.25 | 155.6 | 0.364 |
| 2126979467872817481 | 108.6 | 83 | 1.29 | 109.7 | 0.490 |
| 2127002503124549735 | 64.5 | 49 | 1.29 | 79.3 | 0.613 |
| 2127043822261788720 | 66.8 | 49 | 1.34 | 65.2 | 0.570 |
| 2127209526869049364 | 480.0 | 331 | 1.45 | 88.3 | 0.575 |
| 2126491569096397160 | 53.1 | 33 | 1.56 | 65.1 | 0.401 |
| 2127133389224612013 | 57.2 | 35 | 1.59 | 116.8 | 0.374 |

**This supersedes the 1.444 s figure and the 1.04 s figure.** Both were produced by instruments that had not been
calibrated: 2 fps cannot see a cut shorter than half a second, and threshold 18 at 30 fps misses roughly half of them.

# REFERENCE CORPUS — everything measured, in one list

Eighteen films from eight accounts, every one read by `tools/study_ref.py` at 2 fps, 180×320, box-filtered; cuts are
mean-absolute frame difference with a 0.35 s cluster guard. Same tool, same settings, every row.

| # | film | account | len s | cuts | mean shot | luma | sat | caption h |
|---|---|---|---|---|---|---|---|---|
| 1 | My Dad Lost His Voice | @Stellan628605 | 109.8 | 87 | 1.25 | 123.9 | 0.416 | 0.159 |
| 2 | Knock Out My DAD.. Win $500 | @Stellan628605 | 114.4 | 86 | 1.32 | 128.7 | 0.386 | 0.135 |
| 3 | Strongest Man vs My DAD | @Stellan628605 | 125.8 | 95 | 1.31 | 125.3 | 0.341 | 0.132 |
| 4 | Three Seconds On The Ice | @Stellan628605 | 145.0 | 104 | 1.38 | 87.6 | 0.500 | — |
| 5 | He Paid Me $1M to Slap Him | @Stellan628605 | 100.9 | 75 | 1.33 | 139.2 | 0.358 | — |
| 5b | Why Is My Driving Test a Bank Robbery | @Stellan628605 | 145.3 | 105 | 1.37 | 127.8 | 0.375 | — |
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
| 16 | You reincarnated as a pet... | @justblox12 | 480.0 | 296 | 1.62 | 84.6 | 0.585 | — |
| 17 | I'm Fourth From The Bottom | @brooklyn9_84 | 141.5 | 98 | 1.43 | 107.9 | 0.590 | — |

# THE 2 FPS PROBLEM

`tools/study_ref.py` decodes at **2 frames per second by default** — `fps = float(sys.argv[2]) if len(sys.argv) > 2 else 2.0`
— and `ref_intake.py` never passes a frame rate. So every number in this file was measured on a sampler that cannot
see a cut shorter than 0.5 s, and every shot length in the corpus is a multiple of 0.5 s.

Evidence, same film, same definitions, both implementations agreeing exactly at fps=2:

    python study_ref.py    frames 106  fps 2.0  cuts 32  mean_s 1.61  median 1.5  min 0.5  max 3.0
    C11  wu_refstat 2      frames 106  fps 2.00 cuts 32  mean_s 1.61  median 1.50 min 0.50 max 3.00

and the same film at 30 fps:

    C11  wu_refstat 30     frames 1593 fps 30   cuts 50  mean_s 1.04  median 0.10 min 0.07 max 13.77

**The lane cuts at roughly 1.0 s, not 1.44 s.** The 1.44 was a sampler artifact: at 2 fps, a film cutting every 0.3 s
and a film cutting every 0.5 s produce the same number, and the "sd 0.109" is the quantisation step, not a real spread.

## Derived targets

Regenerate with `sh tools/corpus_stats.sh` — these are computed from `REF_INTAKE.json`, not copied by hand, because
hand-copied statistics drift silently (this file claimed 18 films and 1.411 s while the JSON held 15 and 1.444).

```
rows in json      : 15 (1 excluded: no cuts)
story films       : 14
mean shot         : 1.444 s   min 1.29  max 1.68  median 1.44
duration          : mean 92.2 s   min 53.08  max 145.3  median 69.6
luma              : mean 107.8      min 66.7   max 154.5
saturation        : mean 0.456    min 0.348   max 0.590
```

- **The cut rate is the one constant that has survived every new film: 1.44 s, and it has not moved outside 1.29–1.68
  in fourteen samples.** That is the fact the story engine budgets shots from.
- **Film length is not a constant.** Shortest moved twice in one session (58.7 → 53.08); median is 69.6 and the mean
  92.2 is pulled up by a 145 s outlier. Any "the lane is X seconds long" claim is a claim about the sample, not the lane.
- **ONE ROW IS NOT A STORY.** `johannes_fetz/2127177978006118718` is a Jo Engine release clip for the Sega Saturn
  (320x240, 15 frames at 2 fps, `cuts: 0`, "mean shot" 7.5 s). Included in a naive average it pushes the mean cut
  rate to 1.848 — it is an engine/lighting reference, not a cut-rate data point, and any statistic that counts it is
  wrong. The script excludes rows with no cuts for exactly this reason.
- **The hand table and the JSON still disagree** because six films in the table were never written to the JSON.
  Until they are, the script's output is the only number I will quote.
- captions 0.09 – 0.16 of frame height where a detector could find them; **looked at rather than measured**, they are
  one or two small words in white with a thin dark outline and no plate

## What the number that is NOT in this table says

Seventeen films, eight accounts, several visual styles — 3D Roblox avatars, 2D cut-out animation, painted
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
