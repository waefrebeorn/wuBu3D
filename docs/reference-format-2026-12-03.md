# Reference format, measured 2026-12-03

Four links arrived in one sitting. They are not one genre, and that matters: two are
Roblox-story shorts in the lane this engine targets, one is hand-drawn 2D, one is a
single-take AI dream reel. The numbers below come from ffprobe and ffmpeg scene
detection on a 180-px-wide copy (threshold 0.30, calibrated on this corpus), plus
frames read at full size. Contact sheets: `refs/*.sheet.png`.

| ref | account | size | length | cuts @0.30 | cuts @0.45 | mean shot | audio mean/peak |
|---|---|---|---|---|---|---|---|
| A | rebel_roblox | 720x1280 | 146.36 s | 82 | 56 | 1.76 s | −17.0 / −0.4 dB |
| B | gracepeter89128 — "The Burglar Who Only Moved Furniture" | 1080x1920 | 58.42 s | 0 | 0 | — | −17.0 / −2.2 dB |
| C | gracepeter89128 — dream quote | 1080x1920 | 64.90 s | 1 | — | 32.45 s | −16.8 / −2.2 dB |
| D | no_bodytoldyou — "Psst… nobody told you this" | 1080x1920 | 74.51 s | 16 | — | 4.38 s | −11.2 / 0.0 dB |

**B has almost no detectable cuts and I got that wrong the first time.** I read a 20-tile
contact sheet, saw different framings, and wrote "a cut roughly every 1.3–1.8 s by eye". The
detector disagrees at every threshold I tried: 0 cuts at 0.30, 0.18 and 0.12, and `scdet`
reports nothing at threshold 8 either. The framings differ because the camera moves inside a
painted world, not because the film cuts. Contact sheets show *framing*, never editing — the
tooling measures that, and the tooling said no.

## A — the Roblox story lane (the one worth matching)

- **Blocky characters, simple painted faces**, hair and hands as separate boxes.
  Skin tones vary (one character is blue), which is a casting choice, not a render bug.
- **Sets are furnished to the frame edges**: town square with banners strung between
  houses, cottage interior with a torch and a bed, dock with boats, forest, a scaffold
  in the rain. Nothing in the frame is empty ground for more than a tile or two.
- **Staging is full-body at eye level.** Of 20 sampled frames, 16 show the character
  head-to-foot with room above; there are no floating heads and no over-the-shoulder
  frames. The camera stands where a person would stand.
- **Captions**: one word, lower case, white with a heavy dark outline, centred,
  its baseline sitting across the character's chest — roughly y 0.62–0.72 of frame
  height. Never in a plate, never capitalised.
- **Weather is a character.** Rain streaks, wet ground and a blue cast recur across
  the whole second half. The rain is drawn, not simulated, and it changes the colour
  of everything under it.
- **Cut rhythm**: 1.76 s mean, but the distribution is what matters — the longest hold
  is the reveal (a body face-down in the water) and the widest shots are the ones that
  establish a new place.

## B — hand-drawn 2D, same caption discipline

Stick limbs, oversized heads, thick outlines, saturated fills, furnished rooms (fridge
magnets, hanging lamps, a cat that reacts). Its captions obey the same rule as A: one
lower-case word, centred, sitting on the subject. Its camera is fisheye and always
full-body. **Not reproducible in this engine** — that is line art, not geometry — but
the staging rule transfers exactly.

## C — single take, no cuts

64.9 s, one shot, music-led, no dialogue. Useful as a control: a video with nothing to
cut to has to hold attention with camera motion and light, which is a different craft.

## What this says about the films coming out of wubu3d

The last three renders have the caption lane right (single lower-case word, white,
outlined) and the timing right (one clock: words on the voice). What they do not have
is A's two structural habits:

1. **Full-body staging in a furnished frame.** `thegreen` shoots a head against empty
   ballast for most of its 28 s. The reference never does that: the character is
   head-to-foot and the set fills the rest of the frame with objects that carry the
   story (a torch, a banner, a boat, a wet ladder).
2. **Weather and light that own the frame.** The rain does more for A's second half
   than any camera move.

Both are engine work, not plan work: the rail set needs props at human scale
(bench, timetable board, luggage, fence, catenary wires, a second distant signal) and
a weather pass the set can switch on. That is the next build.
