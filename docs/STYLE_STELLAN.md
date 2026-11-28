# The Stellan look — measured, not guessed

Three films by [@Stellan628605](https://x.com/Stellan628605), all 1080×1920, 60 fps, H.264:

| film | duration | posted | likes at capture |
|---|---|---|---|
| The Spare Key 🔑 | 145.6 s | 2026-11-27 | 1,558 |
| Everyone Lives Underwater 🫧 | 156.8 s | 2026-11-28 | 131 |
| You Get Your Powers When You Need It 🔆 | 124.4 s | 2026-11-28 | — |

Reference copies live in `refs/` (85 MB, 111 MB, 76 MB). Everything below is measured off those files with
`ffmpeg` + PIL, and every number is reproducible from the commands at the bottom.

## What the films are made of

**Roblox blocky avatars, rendered like a miniature set.** The geometry is R6/R15 block people, flat-colour
clothing, 2D decal faces, and box-built houses — but the render is not the Roblox engine's look: soft area
lighting, strong ambient occlusion in every corner, real bloom on the bright surfaces, and a shallow depth of
field that makes doorways read toy-sized. The blockiness is the subject; the lighting is what sells it.

**Warm neutrals plus one accent per film.** Quantising 36 keyframes per film to 12 colours:

- **The Spare Key** — `#ba8054` wood floor 13.0%, `#debb8c` sand 5.0%, `#eeecd6` paper 7.8%, `#7d0304` **red door**
  8.9%, `#96b0cb` cold snow light 8.8%, `#502f2b` / `#230f10` shadow browns 18.1%.
- **Everyone Lives Underwater** — `#13b4d0` + `#19c0d8` **cyan water** 19.6%, `#19524b` deep teal 8.7%,
  `#eedfba` cream 8.3%, `#9f6b43` / `#7d341c` rust and brick, `#180b07` near-black 13.7%.
- **You Get Your Powers** — `#000000` **24.3%** (the blackout is a third of the film), `#9e7159` skin/wood,
  `#fbecbd` cream, `#902b1f` red, `#031e7a` deep blue, `#54658e` blue-grey.

The rule that falls out: **two warm neutrals, one saturated accent, one cold light.** Never three accents.

## Captions

One typeface, all three films: a condensed heavy grotesque — Anton is indistinguishable at these weights.
Measured on single frames (near-white glyphs with a dark outline, band-detect on the frame):

| frame | caption | cap height | % of 1920 | width | % of 1080 |
|---|---|---|---|---|---|
| sk0 | one word | 136 px | **7.1%** | 629 px | 58% |
| sk1 | two words | 86 px | **4.5%** | 467 px | 43% |
| sk2 | one word (close-up) | 155 px | **8.1%** | 269 px | 25% |
| uw0 | one word | 158 px | **8.2%** | 283 px | 26% |
| uw1 | two words | 63 px | **3.3%** | 413 px | 38% |
| pw1 | two words | 68 px | **3.5%** | 183 px | 17% |

So the size is not fixed — it follows the line's length. That is a **fit-to-width** rule:
`px = min(max_cap_height, max_width / width_at_max_cap)`, with `max_cap ≈ 8%` of frame height and
`max_width ≈ 60%` of frame width. Implemented as `text_face_fit`.

Vertical anchor, same frames: **35%, 57%, 63%, 65%, 66%, 66%, 78%** down the frame. Median **65%** — lower
third, but not pinned to the bottom edge, because the caption follows the subject it is naming.

## Editing

**Corrected by measurement.** My first pass sampled one frame every 4 s and concluded "36 shots, ~4 s each".
That sampled a contact sheet, not the cut list — sampling at 4 s cannot see any cut shorter than 4 s, so it
reports its own interval back at you. ffmpeg scene detection (`select='gt(scene,0.6)'`) on the full films:

| film | duration | cuts | shots | mean shot | median | shortest |
|---|---|---|---|---|---|---|
| The Spare Key | 145.6 s | 66 | 67 | **2.17 s** | 1.40 s | 0.02 s |
| You Get Your Powers | 124.4 s | 40 | 41 | **3.03 s** | 2.07 s | 0.15 s |

The cutting is roughly **twice as fast** as the sampled estimate. The shortest entries are not shots at all:
0.02 s is one frame at 60 fps, which is an **impact frame**, not a cut — the film flashes rather than cuts.
Threshold choice matters (0.45 gives 116 and 74 cuts, 0.75 gives 32 and 12), and scene detection counts fast
motion as a cut, so treat these as an upper bound on shots and a lower bound on pacing.

The shot list is built from three moves:

1. **Macro inserts** of tiny props — a key on a mat, gum on concrete, a doormat filling the frame. The camera
   is at ground level and the background is a smear.
2. **Static wide** of the set, camera locked, one thing moving.
3. **Slow push** toward a face while the background goes soft.

Nothing handheld, no cuts on motion. The style is miniature-diorama, and a moving camera breaks the illusion
that the set is a tabletop.

## What this means for wuBu3D

| element | where it lives | state |
|---|---|---|
| depth of field / tilt-shift | `wu_dof` (`dof_pass`, CoC on the depth buffer) | exists |
| bloom, vignette, grain, CA | `wu_post` | exists |
| word captions, fit-to-width | `wu_text` (`text_face_*`, Anton baked into `wu_font_anton.h`) | exists as of this doc |
| in-world signage (newspapers, shop signs) | `text_face_draw` on a quad + `wu_raster` | daily-able, not yet a demo shot |
| blocky avatars | `wu_mesh` boxes + `wu_skin` autorig | exists |
| miniature feel | 35–50 mm equivalent, `dof band` ≈ 15–25% of `focus_z` | a shot-list parameter, not code |

The one thing the engine cannot do yet is **an actual film**: the pieces render, but there is no shot list, no
cut assembly and no audio track. That is the next body of work, and it is deliberately not a `legacy/` port.
`wu_cut` now covers the timeline half of it (shots, half-open boundaries, on-twos/threes holds); shot content
binding, audio and encode are still open.

## Reproducing the numbers

```sh
# keyframe contact sheets (seconds, not minutes — full decode of 60fps 1080x1920 is ~5 min/film on 1 core)
ffmpeg -y -skip_frame nokey -i refs/spare_key.mp4 -vf "scale=200:-1,tile=8x6" -frames:v 1 -fps_mode vfr sheet.png

# 12-colour palette from a sheet
python3 -c "from PIL import Image;im=Image.open('sheet.png').convert('RGB').quantize(colors=12).convert('RGB');print(im.getcolors(1<<20))"

# caption cap height: near-white band per frame
#   mask = luma > 235, densest 120px band, bbox of the mask inside it
```
