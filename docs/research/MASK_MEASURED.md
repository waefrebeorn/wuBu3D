# MEASURED — @_robloxstories "In This World, A Mask Follows Everyone…" (2026-12-02)

160 seconds, 720×1280, 30 fps, 20.1 MB. Measured with ffprobe, ffmpeg ebur128 and silencedetect, scene-change
counting, faster-whisper `base.en` with word timestamps, and four frames read by eye.

## The numbers

| quantity | this film | film4 (ours) | note |
|---|---|---|---|
| duration | **160.33 s** | 33.42 s | |
| words spoken | **702** | 57 | |
| speech segments | **106** (mean 6.6 words, median 7, max 13) | 9 | |
| words per second | **4.39** | 1.71 | the lane talks 2.6× denser than we do |
| words per 20 s window | 82, 92, 84, 85, 92, 88, 89, 90 | — | pacing is *flat*, not building |
| inter-word gaps ≥0.30 s | **76, totalling 28.92 s (18% of runtime)** | 9 gaps, 12.4 s (37%) | |
| longest gap | **0.54 s** | 2.12 s | the lane never stops for a second |
| true silence at −45 dB/0.3 s | **0** | 11 | the bed never stops |
| cuts at scene 0.25 | **126 → mean shot 1.27 s** | 18 shots → 1.86 s | |
| integrated loudness | **−14.7 LUFS** | −16.9 | |
| loudness range | **1.5 LU** | 5.1 | the lane is compressed almost flat |
| true peak | **−2.0 dBFS** | −3.3 | |

## What the picture does

- **Frame 0 is a wide establishing shot with no text at all**: a street in one-point perspective, the narrator
  small in the road with his arms out, tall white smiling figures standing on both pavements, midday light,
  houses and a clock tower. Nothing is explained in text; the first word arrives with the first spoken word.
- **Captions are ONE word, LOWER CASE, white with a heavy black outline, centred, sitting over the picture at
  0.50–0.65 of frame height, with no plate and no band.** Three sampled frames read `time`, `jealous`, `every`.
- **The subject is photographed huge**: the mask figure fills the frame from the chest up in close shots, and the
  wide shots put the camera on the road at eye height.
- The look is **bright, textured game render** — daylight, painted surfaces, dozens of background characters.

## The two registers of this account

"The Numbers" (712 words / 159.8 s = 4.45 w/s) and this film (702 / 160.3 = 4.39 w/s) are the same register:
**dense, continuous, cut every 1.2–1.8 s, bed never dropping.** "THE COZY LOFT" (55 words) is the other
register: sparse, silence between lines, one thought per breathable beat.

film4 was written to the *sparse* register and given the *dense* register's presentation (dark plate, gold caps,
loud gaps). Both halves of that are now measured as wrong for a 160-second story:

1. **The silences are invented.** Our 9 gaps of 0.90–2.12 s (37% of the film) do not exist in the lane. A 160 s
   story breathes in 0.3–0.5 s gaps with a bed under all of it.
2. **The captions were the other lane's.** Gold capitals on a black band at the bottom third reads as a different
   genre; the measured style is one lower-case white word over the picture.

Both are now fixed in the renderer (white/lower-case/centred, no plate unless `WU_CAP_PLATE=1`), and the
composition is now corrected by measurement rather than authored guess: `toon.c` yaws the finished camera about
its eye until the subject's head lands inside 0.45–0.55 of frame width, because `TOON_PROBE` said 0.59 while the
picture had him at 0.78 with the edge cutting his shoulder. Measured after the fix: **x 0.52, bbox 0.22–0.79,
margins L 0.22 / R 0.21.**

## What this asks of the pipeline

- A film's `register` becomes a declared field (`sparse` | `dense`), and `tools/filmcheck.py` scores the script
  against that register's measured rate and gap distribution instead of one compromise grammar.
- The loudness gate is a real gate: **−14.7 ± 1 LUFS integrated, LRA under 3 LU, true peak ≤ −2 dBFS.** film4 at
  −16.9 / 5.1 / −3.3 would fail it today.
- The cut-rate gate: for `dense`, mean shot 1.2–1.9 s; for `sparse`, 1.6–2.6 s.
- The caption gate is now a *picture* check, not a size check: one word, lower case, no plate, inside the middle
  band of the frame.
