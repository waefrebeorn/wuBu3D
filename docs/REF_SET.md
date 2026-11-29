# The reference set — every target thrown at this engine, measured

Each row is a video supplied as a target. "Structure" means scene cuts and palette have been extracted; "probe" means
canvas/rate/duration are known and the deeper measurement is queued. Canvas, fps, duration and frame count come from
`ffprobe`; shot counts from scene detection at 0.10 with a 0.45 s merge.

| # | title | author | canvas | fps | duration | frames | likes | structure |
|---|---|---|---|---|---|---|---|---|
| 1 | Every thanksgiving there's a plus one | @justblox12 | 720x1280 | 30 | 107.6 s | 3,227 | 1,205 | measured (`REF_SHORTS.md`) |
| 2 | Your Superpower Is Your Opposite | @Stellan628605 | 1080x1920 | 60 | 137.6 s | 8,259 | 1,339 | measured |
| 3 | Everyone Lives In One Tower | @Stellan628605 | 1080x1920 | 60 | 162.3 s | 9,740 | 997 | measured |
| 4 | Breakfast give you superpower | @justblox12 | 720x1280 | 30 | 155.3 s | 4,658 | 1,214 | measured |
| 5 | Every Kid Is Born On The Moon | @Stellan628605 | 1080x1920 | 60 | 130.2 s | 7,815 | 460 | measured |
| 6 | **I Was His Present** | @HisYTStory | 1080x1920 | 30 | 84.2 s | 2,525 | 20 | **28 shots, built spec in `REF_SHOTLIST.md`** |
| 7 | The Broccoli Strikes Again! | @Seb_254_Clark | 720x1152 | 30 | 88.5 s | 2,654 | 10 | probe only |
| 8 | (hisytstory, 2026-11-28 09:02) | @HisYTStory | 1080x1920 | 30 | 94.9 s | 2,848 | 33 | probe only |
| 9 | This Water Tank Heals Its Own Cracks | @Jizelle | 1080x1920 | 30 | 68.0 s | — | 1,276 | probe only |
| 10 | It Has My Dad s Voice | @Stellan628605 | 1080x1440 | 30 | 155.9 s | — | 2,345 | probe only |
| 11 | You have to live underwater | @justblox12 | 576x1024 | 30 | **480.0 s** | — | 159 | probe only |
| 12 | He Lowered a Thousand Men Down His Wall | @Jizelle_patriot | 1080x1920 | 30 | 60.12 s | 1,803 | 605 | probed + framed (6 frames) |
| 13 | The Knocker Copies Your Voice | @Stellan628605 | 1080x1920 | 60 | 157.08 s | 9,423 | 509 | probed + framed (6 frames) |
| 14 | In This Town, There's A Giant Haystack… And One Golden Needle | @_RobloxStories | 576x1024 | 30 | 115.80 s | 3,473 | 226 | **36 cuts, 3.14 s mean / 2.67 median / 0.63–11.4 range** |
| 15 | In the Town, everyone's Halo shows how good they are | @0xFrosteeze | 576x1024 | 30 | 152.18 s | 4,565 | 781 | **47 cuts, 3.15 s mean / 2.85 median / 0.80–11.6 range** |
| 16 | We Glitched The System | @Stellan628605 | 1080x1920 | 60 | 131.19 s | 7,869 | 25 | **73 cuts, 1.80 s mean — tags, system panel, glitch (`REF16_STUDY.md`)** |
| 17 | Why Elevators Have Mirrors | @roxisstory | 540x960 | 30 | 73.10 s | 2,193 | 43 | 9 shots, 7.7 s mean — question title, one narrator (`WHY_LANE.md`) |
| 18 | Why Steering Knobs now rare | @Jizelle_patriot | 1080x1920 | 30 | 49.78 s | 1,491 | 74 | **15 cuts, 3.50 s mean (median 1.75, max 12.80) — ONE WORD captions, prop glow (`REF19_STUDY.md`)** |


## What the set says about the format

- **Aspect is not fixed.** 9:16 dominates, but 5:8 (720x1152) and 3:4 (1080x1440) both appear. The engine's canvas must be
  a parameter, not a constant — it already is (`WU_FILM_W/H`), and the portrait shot list is written for `h > w`.
- **Duration runs 68 s to 480 s** — never a 4-second demo, and the newest arrival is eight minutes long, four times the
  longest previously measured. A renderer that is correct but slow is not an option at that length: 480 s at 30 fps is
  14,400 frames, which at the measured 24 ms (216x384) is six minutes of compute and at 2.22 s (1080x1920) is **8.9 hours**. The record supports it; the content is what is missing.
- **Engagement does not track resolution.** The 720x1152 short has 10 likes; the 1080x1440 one has 2,345. What separates
  them is not pixels.
- **Two authors dominate the set** (Just Blox, Stellan) plus His Story; all three use the same recipe: blocky characters,
  a narrated first-person story, word-timed captions, hard cuts every 1.5–3 s, and one distinctive look per film
  (orange curly hair; a black-clad villain with white emissive; a moon colony with an Earth disc).

## The one target being built against

**#6, I Was His Present**, because it is the only one with a full shot-by-shot build spec (`REF_SHOTLIST.md`): 28 shots,
five sets, four characters, one vehicle. Building it exercises every capability the others need — interior, exterior,
close-ups, two-shots, a car, captions, and a character that has to read at 60% of frame height.

Adding a tenth reference changes nothing about that order. The work is characters → sets → camera language, and it is the
same list for all ten.

## Queued measurement (not done)

Shots and palettes for #7–#10. Each needs two ffmpeg passes over a ~100 s video; on this box with other agents competing
for the core that is ~4 minutes apiece, so they are batched rather than run on arrival.
