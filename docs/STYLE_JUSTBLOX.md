# The Just Blox look — long-form storytime, measured

[@justblox12](https://x.com/justblox12), "Worst grade = more money" (`#roblox #animation #storytime`), posted
2026-11-27, **1,677 likes / 63 reposts** at capture. This is a **different class of film** from the Stellan shorts in
`docs/STYLE_STELLAN.md`, and the differences are the point.

| property | Just Blox | Stellan (3:4 film) | Stellan (9:16 films) |
|---|---|---|---|
| resolution | **576×1024** | 1080×1440 | 1080×1920 |
| frame rate | **30 fps** | 60 fps | 60 fps |
| duration | **480.0 s** | 104.0 s | 124–157 s |
| bitrate | **683 kbps** | 6.19 Mbps | 4–6 Mbps |
| shots | **265** | 16 | 41–67 |
| mean shot | **1.81 s** | 6.50 s | 2.17–3.03 s |
| median shot | **1.77 s** | 4.20 s | 1.40–2.07 s |
| longest shot | **4.97 s** | 28.88 s | 10.2–15.0 s |

Reference copy: `refs/justblox_worst_grade.mp4` (41 MB).

## What the format is

**Eight minutes, 265 shots, and never a long take.** 62% of shots are under 2 s and **none** exceed 5 s. That is
~33 shots per minute sustained for eight minutes — faster per-minute cutting than any of the Stellan shorts, whose
means are 2.2–6.5 s and which include a 28.9 s take. The two formats solve opposite problems: Stellan holds a
miniature set long enough to be admired, Just Blox changes the image often enough to carry a plot on captions alone.

**Resolution and frame rate are budget decisions, not style.** 576×1024 at 30 fps and 683 kbps is 1/9th the bitrate
of the Stellan films at 8× the duration. For an engine this is the honest target for a *series*: per-frame cost
matters more than per-frame beauty when the deliverable is eight minutes rather than ninety seconds.

## Art

Blocky Roblox-style avatars and school sets, but **flatter and lighter than the miniature-set look**: even diffuse
light, little visible AO, no shallow depth of field, no bloom. The sets are read as diagrams of places (lockers and a
`MAPLE MIDDLE` sign; a red-striped prize stand; a bedroom; a garage with a robot) rather than as photographed
miniatures. Quantised to 12 colours over 48 frames:

| colour | share | what it is |
|---|---|---|
| `#e8e8e7` | 12.1% | white — walls, ceilings, gallery white |
| `#e6dec4` | 10.4% | cream paper and panels |
| `#271f22` | 10.2% | near-black outline and shadow |
| `#cec6b4` | 9.8% | warm grey |
| `#e2cba3` | 8.7% | tan wood |
| `#a4bbad` | 8.0% | mint green |
| `#081330` | 7.9% | navy — the hoodie in shade |
| `#b5926d` | 7.2% | skin / light wood |
| `#2f4668` | 7.1% | **the hoodie blue** |
| `#ab5e37` | 6.7% | orange-red |
| `#96151d` | 6.0% | red — prize stand, alarms |
| `#3f737a` | 5.8% | teal |

Light neutrals are **32%** of the frame and the blue hoodie family **15%**: the palette is built around one character
and one costume, not around a set. Where Stellan spends its colours on environment, this spends them on the cast.

## Captions and in-world type

Captions are **yellow fill, thick black outline, heavy condensed lowercase, one to three words**, on screen roughly
half the time (25 of 48 sampled frames):

| frame | cap height | % of 1024 | width | % of 576 | centre | fill |
|---|---|---|---|---|---|---|
| t = 250 s | 34 px | **3.3%** | 91 px | 16% | **73%** | `#ecfa59` |
| t = 260 s | 27 px | **2.6%** | 124 px | 22% | **73%** | `#e9f84e` |
| t = 320 s | 35 px | **3.4%** | 82 px | 14% | **73%** | `#ecff4d` |

The anchor is **73% in all three** — a fixed anchor, not fit-to-position. The size is smaller relative to the frame
than Stellan's (2.6–3.4% versus 5.6–6.5%), which at 576 px means 27–35 px of type: legible in a phone feed, cheap to
draw, and it leaves the top two thirds for faces.

**The shared grammar is the finding.** Two different accounts, two different resolutions, two different frame rates:
same heavy condensed lowercase, same thick black outline, and a fill within 5% of the same yellow
(`#f2f651` / `#eff44a` on Stellan's 3:4 film versus `#ecfa59` / `#e9f84e` / `#ecff4d` here). This is **the genre's
caption convention**, not one animator's taste — so the engine should treat it as a preset, not as a per-film
art decision.

**In-world type does more work than the captions.** The premise is delivered by objects, not narration: a
`GRADE PAYOUTS` poster with the pay table (`F $1,000`, `D $500`, `C $100`, `B $50`, `A+ $0`), a `GRADE PAY` phone
screen showing `A+ +$0` and a CASH OUT button, a `MAPLE MIDDLE` school sign, a classroom poster reading
`SCIENCE TEST MAX / THE SUN IS COLD / PLANTS EAT PIZZA / GRAVITY IS OPTIONAL`. The joke only lands if the viewer can
read the sign. That makes **legible in-world signage a first-class requirement**, not decoration.

## What this means for wuBu3D

| element | where it lives | state |
|---|---|---|
| 576×1024 at 30 fps | `frame_alloc` + `wu_cut` (fps is a parameter) | works; never rendered at this size |
| 265-shot timeline | `wu_cut` (`cut_new/add/…`) | exists |
| yellow caption preset | `text_face_draw(..., col, out_col, thick)` | exists — pass `#ecfa59` and black |
| fixed 73% anchor | `text_face_draw` takes `y_frac` | exists |
| in-world signage on a quad | `text_face_to_buffer` → `wu_tex` `tex_quad` | **done** (steps 0061–0062); no mips yet |
| phone-screen UI inset | a separate render into a sub-rect | possible with a second `Frame`, no code path yet |
| flat, low-AO lighting | `wu_shade` with AO off and no DOF/bloom in `wu_post` | parameters, not code |

The gap this film exposes is **text on surfaces**: every one of its story beats is a sign, a poster or a phone
screen, and the engine used to be able to draw text only as a 2D overlay on the finished frame.

Half of that was built in step 0061: `text_face_to_buffer` renders a caption into a caller's RGB tile, through the
**same blitter** as the frame path — a gate asserts the two outputs are byte-identical over 38,577 ink pixels, so
they cannot drift. `tools/sign_sheet.c` writes a `GRADE PAYOUTS` tile and it reads correctly.

Both halves now exist. Step 0062 added `wu_tex` — a bilinear, clamped sampler and a perspective-correct
`tex_quad` — so a tile can be hung on a wall in perspective. `tools/card_sheet.c` renders the `GRADE PAYOUTS` tile on
a tilted sign quad in front of a receding wall, and the text is legible and correctly foreshortened.

The remaining limitation is honest: **no mip chain**, so a tile seen at a steep minification will alias. And the sign
is lit like any surface — a *glowing* sign (the Stellan fourth film's LED board) still needs an emissive term, which
`wu_shade` does not have.

## Reproducing

```sh
ffmpeg -y -skip_frame nokey -i refs/justblox_worst_grade.mp4 -fps_mode vfr -vf "scale=200:-1,tile=8x6" -frames:v 1 sheet.png
ffmpeg -i refs/justblox_worst_grade.mp4 -vf "scale=180:-1,select='gt(scene,0.28)',metadata=print:file=scene.txt" -f null -
# caption: mask (r>190 & g>170 & b<130 & r-b>90) adjacent to a <60 pixel within 2 px, densest 80-row band
```
