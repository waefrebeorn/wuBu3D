# The Stellan look — measured, not guessed

Four films by [@Stellan628605](https://x.com/Stellan628605), 60 fps, H.264. The first three are 1080×1920; the
fourth is **1080×1440** and that is a style change, not a crop:

| film | resolution | ratio | duration | posted | likes at capture |
|---|---|---|---|---|---|
| The Spare Key 🔑 | 1080×1920 | 9:16 | 145.6 s | 2026-11-27 | 1,558 |
| Everyone Lives Underwater 🫧 | 1080×1920 | 9:16 | 156.8 s | 2026-11-28 | 131 |
| You Get Your Powers When You Need It 🔆 | 1080×1920 | 9:16 | 124.4 s | 2026-11-28 | — |
| I Lost So Much Aura It Overflowed 😳 | 1080×1440 | **3:4** | 104.0 s | 2026-11-27 | 361 |

Reference copies live in `refs/` (85 MB, 111 MB, 76 MB, 82 MB). Everything below is measured off those files with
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

- **I Lost So Much Aura** — `#2a261f` dark 12.1%, `#d7ceba` cream wall 12.1%, `#ca8446` wood 9.7%,
  `#9e9f94`/`#767b73`/`#b5b4a6` greys 25.4%, `#b37a41`/`#865636`/`#68301d` browns 19.9%, `#dab695` skin 7.9%,
  `#e4e1c7` 6.5%, `#bbc5b7` mint 6.3%. Accents survive as small area: the LED board `#be4727` at **3.7%** of every
  frame and the shirts `#4082b0` at **3.4%** — neither reaches the top twelve.

The rule that falls out: **two warm neutrals, one saturated accent, one cold light.** Never three accents.
The fourth film keeps the rule and changes its temperature: mean frame brightness is **126–180 of 255** across
nine sampled frames, where the earlier films put 8.6–13.7% of their pixels in near-black. The accent is the same
kind of move (one saturated object at ~4% of the frame) but here it is **emissive**, not lit — see below.

## The 3:4 film — I Lost So Much Aura It Overflowed

The first film that is not 9:16, and every other number moves with it.

**Aspect.** 1080×1440, exactly 3:4. Full-bleed: across nine full-resolution frames there are **0** rows and **0**
columns with a mean value under 12, so the matte is the frame itself — nothing is letterboxed inside a taller canvas.
The extra width is spent on **sets that hold a whole room**: a basketball court from above, a row of office cubicles,
a supermarket aisle, a classroom, a hotel lobby. In the 9:16 films the set is implied by a corner and a doorway.

**Pacing, and it is slower, not faster.** ffmpeg scene detection at the same threshold used on the other films
(`gt(scene,0.28)`): **15 cuts → 16 shots over 104.0 s, mean 6.50 s, median 4.20 s, min 1.20 s, max 28.88 s.** The
last shot is **28.9 s**, a single unbroken take. Compare 2.17 s and 3.03 s mean on the two 9:16 films: this one holds
its shots **two to three times longer**. The earlier reading that this account cuts fast is true of the older films
and false of this one.

**The diegetic counter is the story device.** A physical LED board, tilted in 3D, reading `-10,000` with `AURA`
beneath it in smaller caps, stepping through `-30,000`, `-160,000`, `-247,483,000`, `-481,000,000` as the film runs.
Measured on one frame: the board spans **77% of the frame width** and sits in the **upper third** (centre ≈32% down),
with the digits bloomed to `#fc8782` against a `#be4727` field on near-black. It is not a HUD overlay: it is an
**emissive mesh in the scene**, seen in perspective, reflecting in nothing, and it carries the whole premise ("aura
so negative it overflowed"). That is a different engineering problem from a 2D caption, and the engine cannot do it
today — see the table below.

**Captions are yellow here, and lower.** Same heavy condensed grotesque, same thick black outline, but the fill is
`#f2f651` / `#eff44a` rather than near-white, and the anchor drops:

| frame | cap height | % of 1440 | centre down the frame |
|---|---|---|---|
| t = 25 s | 85 px | **5.9%** | **74%** |
| t = 85 s | 94 px | **6.5%** | **75%** |
| t = 11 s (visual) | ≈80 px | **≈5.6%** | **≈75%** |

So: a **tighter size range** (5.6–6.5% versus 3.3–8.2% on the 9:16 films — less fit-to-width variance), and a
**lower anchor** (74–75% versus a 65% median). At 3:4 the bottom sixth is empty floor, so the caption can sit on it;
at 9:16 that band is where the frame is already busy.

**A cast, not an avatar.** Four or five distinguishable block characters recur — an orange-haired protagonist in a
blue shirt, a businessman in a suit, an anthropomorphic fox, a waiter in a bow tie — each with 2D decal faces that
swap to a separate open-mouth decal for shouts. The previous films are one character in one situation.

**One title card.** `HOW MUCH WILL / ONE PERSON / EMBARRASS HIMSELF` — centred, three lines, mixed weight (the first
and third lines smaller and lighter, the middle line large), on a wall behind the action. This is the only place in
any of the four films where type is centred and multi-line rather than a single word bottom-third.

## Captions

One typeface, all four films: a condensed heavy grotesque — Anton is indistinguishable at these weights.
Measured on single frames (near-white glyphs with a dark outline, band-detect on the frame):

| frame | caption | cap height | % of 1920 | width | % of 1080 |
|---|---|---|---|---|---|
| sk0 | one word | 136 px | **7.1%** | 629 px | 58% |
| sk1 | two words | 86 px | **4.5%** | 467 px | 43% |
| sk2 | one word (close-up) | 155 px | **8.1%** | 269 px | 25% |
| uw0 | one word | 158 px | **8.2%** | 283 px | 26% |
| uw1 | two words | 63 px | **3.3%** | 413 px | 38% |
| pw1 | two words | 68 px | **3.5%** | 183 px | 17% |

Cross-reference: `docs/STYLE_JUSTBLOX.md` measures a second account (@justblox12) that uses the **same** caption
grammar — heavy condensed lowercase, thick black outline, yellow fill within 5% of `#f2f651` — on a different
resolution and frame rate. That makes it the genre's convention rather than one animator's taste.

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
| I Lost So Much Aura | 104.0 s | 15 | 16 | **6.50 s** | 4.20 s | 1.20 s |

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
| **emissive surfaces** (the AURA board) | `wu_glow` (`glow_quad`, `glow_add`) + `wu_tex`'s `tex_quad_emit`, added in linear light before the tonemap | **done** (step 0063); `tools/glow_sheet.c` renders the board |
| 3:4 or any other ratio | `frame_alloc(w,h,depth)` takes arbitrary sizes; `cam_make` derives the focal from fov and height | works today, untested at 3:4 |
| per-shot caption colour | `text_face_draw(..., col, out_col, thick)` | exists; `#f2f651` fill + black outline is a parameter |
| multi-line centred title card | `wu_text` draws one line at a time with a single scale | missing as a layout: needs a 3-line centred block with per-line scale |
| blocky avatars | `wu_mesh` boxes + `wu_skin` autorig | exists |
| miniature feel | 35–50 mm equivalent, `dof band` ≈ 15–25% of `focus_z` | a shot-list parameter, not code |

Assembling **an actual film** is now half-built. `wu_cut` owns the timeline (shots, half-open boundaries at the
exact cut, on-twos/threes holds) and `wu_sheet` owns the exposure sheet (per-layer holds and offsets, plus the
per-layer dirty bitmask a renderer uses to skip held drawings — a 24 fps second of ones+twos+threes costs 44
drawings, not 72). What is still missing is the part that makes it a *film* rather than a sequence of stills:
binding shot content to the timeline. **Encode and audio are done**: `wu_y4m` writes YUV4MPEG2, `wu_audio` reads and
writes 16-bit WAV and mixes clips on a sample-exact timeline, and the two have been joined by ffmpeg into a real film
with sound — `renders/film_board_av.mp4` (48 frames at 24 fps, AAC stereo, 2.000 s, mean −22 dB).

## Reproducing the numbers

```sh
# keyframe contact sheets (seconds, not minutes — full decode of 60fps 1080x1920 is ~5 min/film on 1 core)
ffmpeg -y -skip_frame nokey -i refs/spare_key.mp4 -vf "scale=200:-1,tile=8x6" -frames:v 1 -fps_mode vfr sheet.png

# 12-colour palette from a sheet
python3 -c "from PIL import Image;im=Image.open('sheet.png').convert('RGB').quantize(colors=12).convert('RGB');print(im.getcolors(1<<20))"

# caption cap height: near-white band per frame
#   mask = luma > 235, densest 120px band, bbox of the mask inside it
# for the yellow captions of the 3:4 film that mask finds nothing — the fill is #f2f651, not white:
#   bright = r+g+b > 330; sat = max-min > 60; adjacent to a <70 pixel within 3 px = caption, ceiling excluded
# 3:4 letterbox check: no row or column of a full-res frame may average below 12 (measured: 0 and 0 in all 9)
```
