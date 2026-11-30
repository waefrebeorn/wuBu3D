# REF 22 — "My Dad Lost His Voice" (@Stellan628605)

| field | value |
|---|---|
| url | https://x.com/stellan628605/status/2127117800594649562 |
| studied | 2026-11-30 |
| length | 109.78 s |
| raster | 1080x1920, 60 fps |
| engagement at capture | 454 likes, 13,866 views |
| file | 83 MB |

## The most instructive reference so far, because it is the simplest

Three frames, and all three are the same shot: **a head and shoulders filling the frame**, one word on screen,
and the whole performance carried by the face.

- **Framing**: face close-up. The head occupies roughly a third of the frame height and the character is cropped at
  the chest. There is no wide establishing shot, no street, no crowd of props.
- **Faces**: rounded heads with a sculpted face — large eyes with visible lids, brows that *angle* (both inner ends
  up for sad, down for angry), a mouth that *curves* (frown, pursed, open), a nose with a shadow under it.
- **Hair** is a distinct object: a black side-part with volume, spiky black with a fringe, a shaved scalp.
- **Clothing has layers**: a white lab coat over a shirt and tie; a tank top with straps; a two-tone shirt with
  contrasting sleeves.
- **Backgrounds are simple and out of focus** — a hospital sign, lockers, a corridor. They only establish place.
- **Captions**: one word, centred, white with a black outline, lower third, large relative to the frame —
  `said`, `nothing`, `same`.

## What this overturns in my approach

I have been building wide street scenes with a full-body character two metres into the frame. That is not this
format. In this lane **the face is the product** and the set is wallpaper: a close-up of an expressive face with one
word on screen beats a dressed street with a small character in it.

## What I changed because of it

1. **`CastLook.mood`** (0 neutral, 1 sad, 2 angry, 3 worried): brow halves that sit at different heights, a heavy
   upper lid for sad/worried, and a three-piece mouth whose corners ride above or below the centre. Two boxes per
   brow and three per mouth, so expression is geometry rather than a hope.
2. Framing rule for the next pass: emotional beats shoot at `frac` 0.55–0.70 (head a third of the frame), and the
   set only has to establish place.

## What is still out of reach with boxes

The reference heads are rounded with a sculpted face plane. A cube head can carry a good cartoon face — brows, lids,
curved mouth — but never that soft silhouette. If this lane becomes the main output, the next engine step is a
chamfered head (a box with its corners cut into slightly rhombic faces) rather than more boxes on a cube.
