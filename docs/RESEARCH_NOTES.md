# RESEARCH NOTES — what this engine knows, and how it knows it

Everything here was measured on a real file with a tool in this repository. Nothing in this document is an impression.
It exists so another agent can pick up the engine without repeating the work or re-deriving the numbers.

---

## 1. The instruments, and what each one is for

| tool | how it is run | what it returns |
|---|---|---|
| `bin/cutscan` (`tools/cutscan.c`) | `ffmpeg -v error -i f.mp4 -f rawvideo -pix_fmt gray - \| bin/cutscan W H FPS THR TOPFRAC` | one `cut <time> <mean_abs_diff>` line per detected edit, plus a summary on stderr |
| `bin/cutgrammar` | `bin/cutgrammar <header.h>` | cut statistics for a **compiled film header** (not a video) |
| `WU_PICK=x,y` | env var on any film binary | `PICK tex 16x16 tint ... world X Y Z` — identifies the surface under a pixel |
| `WU_PROF=1` | env var | per-phase frame timings on stderr |
| `WU_FRAMING_DEBUG=1` | env var | camera distance / headroom arithmetic in `filmc` |
| `WU_BED_DEBUG=1` | env var | each ground tile's screen rectangle |
| `wu_ydiff` | two `.y4m` files | per-pixel difference between two renders |
| md5 of a `.y4m` | `md5sum a.y4m b.y4m` | **the only proof that a change is inert** |

### cutscan: the threshold is relative, not absolute
A camera moving over a lit street returns a **mean absolute difference of 7.36 levels** on its own. A flat threshold
therefore reports motion as edits: the first version called **493 "cuts" in 2988 frames**, two thirds of them mid-motion.
The test that works is a **spike test**: a frame is a cut when its difference exceeds `THR` **and** is more than 2.5x the
median of the previous 15 differences. The `TOPFRAC` argument restricts the measurement to the top N fraction of rows,
because a word-by-word caption swaps a plate in the bottom band every few frames and that also reads as a cut.

---

## 2. Measured reference films

Every row is a real file, measured, not estimated. Resolutions are as downloaded.

| # | source | size | frames | duration | cuts | mean shot |
|---|---|---|---|---|---|---|
| 5 | vertical short | 1080x1920 | — | — | — | **1.26–1.34 s** |
| 7 | `x.com/saccc_c/...2128368640344924161` | 1920x1080 | 390 | 13.056 s | 3 @ 0.12 (2 @ 0.35) | 3.26 s |
| 8 | `x.com/agbap_s/...2128285587648004273` | 720x1280 | 684 | 22.827 s | 14 @ 0.10, 9 @ 0.16, 8 @ 0.25 | 1.52 s |
| 9 | `x.com/justblox12/...2128630468145041895` | 720x1280, 30 fps | 2988 | **99.706 s** | **144 @ thr 9 / top 72 %** | **0.68 s** (median 0.50) |

### What each reference taught

**#5 / #7 — the cut grammar of a vertical short.** 1.2–3.3 s mean shot. A shot is a *beat*, not a scene.

**#7 — a proof reel is a document with two columns.** "ORIGINAL" left, "100 % CODE" right, five named shots, sunset
palettes sampled straight off the reference: sky **(192,32,112)** magenta, glow **(208,192,160)**, beach
**(32,128,160)**. These became `{"sky":{"preset":"sunset"}}` in `filmc`, not a comment.

**#8 — a running counter is a shot property.** A white plate reading "IQ" holds at the top of every frame while the
number under it changes sign across cuts (−482, −159, −159, +267, +9126), red for negative, green for positive, gold for
the joke number. The camera never moves; the cuts change what the character does. This became `TOON_SCORE[]` +
`toon_hud_score()`.

**#9 — long form is a montage, and 100 s of it is 144 shots.** One set per lyric line, a caption plate in the bottom
band, cuts on the beat at a **0.68 s mean / 0.50 s median**. The story is carried entirely by the sequence of places; no
single shot is on screen long enough to need a camera move.

---

## 3. Methods that survived contact

- **Measure the cast on screen before trusting a distance formula.** `dist_for_size` assumed a **1.92 m** body; the
  actor measured **2.57 m** (hair row 288 → sole 970 of 1280 at a 6.64 m lens, 4.83 m coverage). Every size class had
  been 34 % too tight and it took a rendered frame to see it.
- **A planar shadow is a colour, not an alpha blend.** `(26,27,32)` at alpha 97 rendered **pure black**; `(74,80,98)` at
  the same alpha rendered the floor exactly. Two probes at one alpha is the only way to learn that alpha is ignored.
- **A pass that is never called is indistinguishable from a pass that does not exist.** `wu_dof` was compiled, correct,
  and unused by the TOON path; every frame was sharp end to end until a caller was wired.
- **Value breaks separate limbs, percentages do not.** Sleeve at 78 % of shirt value = an 8/255 step on teal = invisible.
  58 % reads. A magenta tint probe (5,091 px on screen) is how you prove a limb exists when you cannot see it.
- **A countersemantics must be proven, not assumed.** `cutscan` "found" 493 cuts before the spike test; the number was
  the instrument, not the film.
- **`make` can silently not rebuild.** When a visual change is inert, hash the binary (`md5sum notforme`) before
  re-examining the code.
- **An empty string is not a default.** `"weather": ""` compiled to clear with no warning; a document field that is
  present but empty must warn.
- **An instrument can be silenced.** `ffmpeg -v error` hides `showinfo`'s INFO-level output, so
  `select=gt(scene,0.30),showinfo` reported **zero cuts** on a video with hundreds. A measurement taken through a filter
  that suppresses its own log reports a confident zero.

## 4. Costs, measured on this box

- 720x1280 frame: **0.78 s** (bilinear), **0.86 s** (with the mip pyramid).
- Texture footprint on the ballast: **up to 25 texels per pixel**. A 4-tap box over that span covers 16 % of the area for
  15 % of frame time and changes nothing; the pyramid changes the frame by a **mean of 0.17 levels** for +9 % time. Both
  are behind `WU_TEXFILT=1` and off by default — the content was fixed by making the texture low-frequency instead.
- Shadow map: **256** and 1024 are visually identical on this content (8.3 s vs 9.1 s), so 256 stays.

## 5. Two gates are now C, and the parser bugs that took

`tools/hdrcheck.c` replaces `tools/header_check.py`, `tools/scriptcheck.c` replaces `tools/toon_script_check.py`,
`tools/inccheck.c` replaces `include_check.py`, `tools/alloccheck.c` replaces `alloc_check.py`, `tools/test_census.c`
replaces `tools/test_census.py` and `tools/dupscan.c` covers the exact half of `tools/dupcheck.py`; `make headers`,
`make script_gate`, `make include_check` and `make alloc_check`, `make test_census` and `make dupscan` call the C binaries. Each was run against its Python original and returns the
**same verdict**: 58 headers compile alone, 11 of 21 script headers clean, 80 project includes with none removable, and
every frame_alloc matched. One honest difference: `alloccheck` walks **807** function bodies against Python's 804 -- a
superset, because my signature test accepts a form the Python regex rejects -- and both report zero leaks.

Getting there meant finding three ways a *parser* silently does nothing, each of which had made the gate pass films it
never examined:

1. `#define TOON_TOTAL ` is **nineteen** characters. Skipping twenty ate the leading digit, so a 12.47 s film measured as
   2.47 s and every caption in it "ran past the end".
2. Searching a row for a quote anywhere made **every shot row a caption**, because shot rows carry tag strings ("WUBU
   [NPC 8]") far to the right — a header with 41 shots reported "no TOON_SHOT rows".
3. Accepting any float as a duration counted an unrelated array — **3508 s of "shots" in a 59.72 s film**.

A gate that skips rows is worse than no gate: it reports clean. Every one of these was found by running the C tool and
the Python tool side by side and diffing the output line by line.

## 6. The grade was desaturating every film by 70 %, against its own comment

`docs/THE_SAUCE.md` set the target band from nine reference films: **saturation 0.34–0.54, mean luma 75–136, luma p95
161–200**, and recorded my films at 0.25–0.30 with the note "the grade push to 1.42 was made after that measurement and
has not been re-measured yet". `tools/filmstat.c` now measures it, and the first run put **all six masters outside the
band on saturation**:

| film | mean luma | p95 | sat |
|---|---|---|---|
| thegreen v25 | 61.5 | 128 | 0.288 |
| notforme v2 | 65.8 | 140 | 0.256 |
| theclosed v3 | 82.8 | 170 | 0.271 |
| thelamphill v1 | 62.4 | 113 | 0.222 |
| themark v9 | 143.3 | 225 | 0.322 |
| streetlight | 66.7 | 168 | 0.233 |

The cause was a default, not a look: `film_finish.c` carried `gs = -0.70f` — a **seventy per cent desaturation** — under a
comment that read "+0.10 saturation". A comment that disagrees with its own constant is not a preset, it is a bug with a
note attached. Measured through `WU_GLOOK_SAT`/`WU_GLOOK_EXPO` on 45-frame renders:

| setting | luma | p95 | sat |
|---|---|---|---|
| old default (0.10 EV, −0.70) | 63.3 | 124 | 0.233 |
| +0.10 sat | 62.5 | 122 | 0.518 |
| 0.40 EV, +0.02 sat | **77.8** | **161** | **0.535** |

New defaults: **0.40 EV, +0.05 contrast, +0.02 saturation**. thegreen re-rendered from the binary: luma **79.2**, p95
**157**, sat **0.544** — the band's edge on two axes rather than its centre, which is recorded rather than rounded up.
Night films (notforme, thelamphill) still sit below the luma floor at 64, which is a look decision the band does not
model; they are documented, not "fixed" by lifting them into daylight.

## 7. Reference 10 — @chetaslua: a cinematic-scope short, and the warm source as a beat

`x.com/chetaslua/status/2127470136512954771` — **1920x804 (2.388:1), 24 fps, 509 frames, 21.208 s**, downloaded and
measured with the same instruments as the vertical references:

| measure | value |
|---|---|
| cuts (cutscan, thr 9.0, 480 px wide) | 8, of which 5 inside the first 0.21 s (an opening flash-cut) |
| real cuts after that | 3.250, 3.292, 6.333, 6.375, 8.708, 16.583 s |
| mean shot after the opening | **~2.6 s** (long next to the 1.25-1.69 s vertical band) |
| mean luma | 77.4 (band 75-136, **IN**) |
| luma p95 | 139 (band 161-200, **OUT**) |
| mean saturation | 0.453 (band 0.34-0.54, **IN**) |
| **warm fraction** | mean **0.0417**, peak **0.2445** |

Nine sampled frames show what it is: a fluffy chick in a snowstorm holding a single glowing ember, alternating between an
extreme wide where the bird is a few pixels of silhouette in a vast blue field, an extreme close-up where the eyes fill the
frame, and a three-quarter medium — then the aurora reveal. Slow camera, shallow depth of field, sleet as a volumetric
layer, and one warm source that is the only warm thing in every frame.

**The measurable lesson is the last row.** The warm fraction says how much of the frame a warm source occupies, and the
reference's mean-to-peak ratio is **5.9x**: most frames keep the ember small, and at least one shot lets it take **a
quarter of the frame**. Our films, measured with the same tool:

| film | mean warm | peak warm | ratio |
|---|---|---|---|
| reference 10 | 0.0417 | 0.2445 | 5.9x |
| thegreen (frames 200-240) | 0.0585 | 0.0610 | **1.04x** |

thegreen carries as much warm light on average as the reference does and still reads colder, because **our warm light is
dressing, not a beat**: it is the same size in every frame, so it never becomes the subject. The craft rule the reference
applies is not "add a warm lamp", it is "give the lamp one shot where it is the biggest thing in the picture".

Also worth recording: the reference is **2.39:1 at 24 fps**, not 9:16 at 30. `Frame.w/h` and the fps argument already
support both, so this is a choice the document makes, not the engine.

## 8. Reference 11 — @averyrunsai: a crowd film, and the only reference so far that is in band on all three axes

`x.com/averyrunsai/status/2128502723850985934` — **720x1280, 30 fps, 650 frames, 21.667 s**, measured with `bin/cutscan`
and `bin/filmstat`:

| measure | value |
|---|---|
| cut events | 30, but 19 of them are runs on consecutive frames (0.367; 1.033-1.133; 7.933-8.133; 10.933-11.100; 18.400-18.533) |
| distinct shot starts | 0.37, 1.03, 3.03, 5.43, 6.60, 7.93, 10.93, 16.60, 17.80, 18.40, 20.03 -> **11 shots** |
| mean shot | **1.97 s** (longer than the 1.25-1.69 vertical band, shorter than ref 10's 2.6 s) |
| mean luma | 96.7 (**IN**) |
| luma p95 | 185 (**IN**) |
| mean saturation | 0.443 (**IN**) |
| mean warm | 0.2554, peak 0.4605 |

**This is the first measured reference inside the band on luma, p95 and saturation at once**, and the reason is daylight.
Nine sampled frames: a Minecraft-register crowd battle on a hillside — ranks of blocky figures (robed hoods with crosses,
skeletals, a red-eyed figure), a close-up of an orange-haired girl's face filling the frame, a wide that looks over the
crowd down a stone terrace, an arena shot with a purple lightning creature, and a final wide of the ranks standing still.

Two craft numbers worth keeping:

- **Warm fraction 0.2554 mean** — a quarter of every frame is warm-lit. Compare ref 10's 0.0417 (a single ember in a blue
  snowfield) and our thegreen at 0.0585. There are two ways to pass the same band: warm light as a **beat** (ref 10, mean
  to peak 5.9x) or warm light as the **base** (ref 11, mean 0.26 with a peak only 1.8x above it). Our films do neither --
  they hold one constant 6 % warm area -- and that is why they measure in band on luma and still read cold.
- **Crowd massing with a hero in the foreground**: the wide shots put 20+ figures in ranks behind a close figure, and the
  shot sizes alternate crowd-wide / face-close / crowd-wide. The reference never asks a single figure to carry a wide.

## 9. Reference 12 — @memesps2: dialogue drives the cut, and a third data point for it

`x.com/memesps2/status/2128455816802148837` — **720x720 square, 30 fps, 2506 frames, 83.533 s**. Measured with the same
instruments:

| measure | value |
|---|---|
| cut events | 61, clustering to **37 shots** (runs on consecutive frames folded at a 0.25 s window) |
| mean shot | **2.14 s**, median 2.25 s, longest 3.53 s |
| mean luma | 72.1 (just under the 75 floor, **OUT**) |
| luma p95 | 186 (**IN**) |
| mean saturation | 0.369 (**IN**) |
| mean warm | 0.3115, peak 0.6224 |

Nine sampled frames: a 3D-animated comedy skit at a German Christmas market — two men and a woman at a gluhwein table, a
sausage twice as long as the bread, a gingerbread heart, and a closing wide of a man in sunglasses snapping his fingers.
**Burned-in yellow captions sit in the bottom band of every shot**, and the whole film is dialogue.

**The finding is the shot length, and it is now three references deep:**

| reference | form | mean shot |
|---|---|---|
| 10 (chetaslua) | cinematic, no dialogue | 2.60 s |
| 11 (averyrunsai) | crowd battle, no dialogue | 1.97 s |
| 12 (memesps2) | dialogue skit | **2.14 s** |

All three sit **above** the 1.25-1.69 s band that THE_SAUCE derived from nine vertical shorts, and the two with the least
dialogue are the two longest. The band is a property of the **short-form montage** those nine films were, not of "good
video": a film with a line to land holds the shot until the line lands. That is worth recording before anyone tunes a film
to 1.5 s mean and wonders why the dialogue feels clipped.

**Warm again dominates** (0.3115 mean, 0.6224 peak) — string lights over a market, i.e. warm as the base like reference 11,
the opposite of reference 10's single ember.

## 10. What a crowd costs the frame, measured on our own shot

Reference 11 fits about twenty bodies into 9:16. Ours now does the same by ring placement (half the ranks in front of the
subject, half behind) and the numbers from `imgdiff` on `streetlight` frame 609 are worth keeping next to reference 11's:

| | our frame, crowd 0 vs 24 |
|---|---|
| pixels changed | 451,535 |
| share of frame | 48.995 % |
| max channel delta | 204 |
| bounding box | x 0..719, y 0..850 (100 % x 66 %) |

**The 49 % is not bodies.** It is bodies *plus their shadows on the wet street*, which is why the bounding box runs the
full width of the road and two thirds of the frame height while only two or three figures are actually visible at the
edges. Anyone reading "half the frame changed" as "half the frame is people" would be wrong by an order of magnitude --
the same trap as reading an md5 as a measurement.

Depth ordering matters for the same reason: at the same count, behind-only ranks measured 2.3 % of frame and read as
nothing, because a body 4-6 m away at night is 15 px of low-contrast blob. Foreground bodies need no detail at all.

The staging literature says the same thing in words: depth layering is the practice of splitting a scene into foreground,
middle ground and background zones (aeliavision.com's depth-layers guide), and blocking guides are blunt that a scene should
be staged **across depth rather than in a flat line** (stillslab.com, "How to Block a Scene for the Camera"). Both describe
what the pixels measured: the ring works because it puts bodies in three depth zones at once, and the flat-behind version
failed because it put all twenty-four in one.

## 11. House rules this repository runs on

1. Never claim a number you did not print.
2. A failed attempt stays in a code comment with its measurement, not deleted.
3. Withdraw a claim when its own test contradicts it, in the same commit that shows it.
4. Any change that is supposed to be inert must leave the frame **byte-identical** (`md5`), or it is not inert.
5. Fix the instrument before believing the measurement.

## 11. Reference 13 is four codebases, not a film: what each one gave us

`x.com/exploraX_/status/2128532720905011274` is not a short to measure. It is a list of four open-source repositories
offered as "plugins to turn claude/codex into a full 3D animation studio". Read with `agent-reach read`, four media
images and no video (`yt-dlp` reported "Media #1 is not a video" and fell back to the tweet's own link card, which is
why it tried to download `github.com/mrdoob/three.js`).

| repo | what it is | what wuBu3D took |
| --- | --- | --- |
| `mrdoob/three.js` | the WebGL renderer | nothing new; same primitives the engine already has |
| `bradautomates/claude-video` ("watch") | frames + transcript viewer | the sampling discipline already in the `watch-video` skill |
| `JuneYaooo/rea-video` (R.E.A) | 151 MB reverse-engineering pipeline for short drama | only its **capability matrix** is portable, and it is a catalogue of hosted models (seedance, kling, wan) — no engine code applies |
| `Moh4696/cinematic-skill` | a 2D Skia "one camera over one board" documentary engine | **the craft rules**, and one of them is measurable — see below |

The cinematic-skill's own header says the thing worth stealing: *"The rules here were written from what broke while
making it."* Its seven rules are failure post-mortems wearing a rule's clothes. Three of them map onto wuBu3D directly:

- **"Type you can read on a phone in one second... about 3 % or more of frame height."** Measured on themark frame 500:
  the caption band is **54 px of 1280 = 4.2 %**. Passes.
- **"One hero per line."** Every shot in all six films names one subject; the crowd is the only multi-subject set and it
  is authored as a crowd.
- **"Hits land on the spoken word", never on the line start.** This one we failed, and it is measurable.

### The caption-onset measurement

`tools/capscan.c` counts caption-coloured pixels in the bottom of each frame and prints the frames where a caption
appears and disappears. Run against reference 12 (37 shots, 2506 frames) and matched to the nearest preceding scene
change from ffmpeg's `select='gt(scene,0.25)'`, the 19 onsets that follow a cut are:

```
+8 +10 +5 +2 +2 +23 +6 0 +6 +9 +8 +4 +1 +5 0 +16 +14 +6 +4      median 6, mean 6.79, min 0, max 23
```

So the reference **never puts a caption on the cut frame** and typically lands it **six frames (0.20 s) into the shot**.
A caption on the cut reads as a title card; six frames in reads as a person speaking. Our films drew the caption on the
shot's first frame — a lag of 0. `tools/toon.c` now adds **0.20 s** to every caption start (measured median). On
themark frames 0–278 the caption after the cut at 8.7 s now lands **7 frames** in (0.23 s), inside the reference's range.

A caption is also the one element that can be measured without a vision loop — `capscan` against `capscan` with captions
off (`WU_NO_CAP=1`) is a self-diff.

### Correction (shot census, refs 10-12)

The shot counts in sections 8 and 9 were measured with `cutscan` before it took a pixel format, which means it read rgb24
input a third of a frame at a time. Re-measured with the corrected instrument (`bin/cutscan`, format argument, 15-frame
minimum gap, one-frame lookahead), cross-checked against ffmpeg `select='gt(scene,0.20)'`:

| film | duration | cuts (cutscan / ffmpeg) | shots | mean shot |
| --- | --- | --- | --- | --- |
| ref 10 | 21.17 s | 4 / 4 | 5 | 4.23 s |
| ref 11 | 21.63 s | 7 / 7 | 8 | 2.70 s |
| ref 12 | 83.50 s | 37 / 35 | 38 | 2.20 s |

Control: on themark frames 0-277 the tool returns the five authored cuts at 2.100 / 3.600 / 5.500 / 6.900 / 8.700 s,
identical to ffmpeg's. The "references run longer than the 1.25-1.69 s band" conclusion survives and is stronger: all
three corrected means are further above the band than the figures they replace (ref 11 was published at 1.97 s, reads
2.70 s now).

## 12. Reference 14 (slickmanthing) is the closest thing to our own genre yet, and it breaks two of our targets

`x.com/slickmanthing/status/2128623863915303063` — 576x1024, 30 fps, 2062 frames, **68.80 s**.

Content: a low-poly 3D short. A character with a normal torso and an absurd, telescoping neck walks through a pastel
seaside town — pink, teal, mustard facades, a clock tower, a bakery, a "HILL ST." sign — and the neck stretches until it
is taller than the buildings. No dialogue. Every shot carries **one word**, lowercase, white with a thin dark outline,
low-centre: *inch, scarf, problem, so, twenty, get, checked, growing, door, his, someone*.

This is the first reference that is the same medium as wuBu3D (low-poly 3D, a character, a designed set, burned-in
captions), and it contradicts two things we hold as targets:

| measure | ref 14 | our band | verdict |
| --- | --- | --- | --- |
| mean shot | **1.43 s** (48 cuts, cutscan; 54, ffmpeg @0.20) | 1.25-1.69 s | **IN** — the first reference inside it |
| mean luma | **144.4 / 174.7 / 163.6 / 82.0** at 5 / 20 / 40 / 60 s | 75-136 | **OUT, high**, by 8 to 39 levels |
| p95 | 242 / 241 / 241 / 173 | 161-200 | **OUT, high** — white sky and pastel walls clip |
| mean sat | 0.482 / 0.359 / 0.289 / 0.767 | 0.34-0.54 | in, in, low, **high** |

So "the references run long" is not a law — this one cuts at 1.43 s, faster than our 1.6-2.4 s films, and it is a gag
edit built for exactly that. And the brightness band we have been grading against is **darker than this genre actually
looks**: a pastel daylight street sits at 145-175 mean luma with a p95 pinned at 241, which no film we have made would
pass. Our day exterior at 115 luma is not "in band", it is **dark for the genre**.

The caption rule is the sharper difference, because it is not a grade, it is an edit decision:

- **ref 14**: 48 captions for 48 shots, **one word each**, changing on the cut, mean duration 1.43 s.
- **themark**: 9 captions for 15 shots, **12 words each**, mean duration 2.44 s, held across two shots.

Ours transcribe the narration; theirs label the image. Both are real styles, but only one of them was measured in this
genre, and it is theirs. Recorded as an authored divergence with an option to close it (a per-shot `label` field), not
as a defect — a caption that quotes the voice-over is not wrong, it is a different film.

**What this reference says about the engine.** The character is a lofted tube with a big head and a neck that scales —
`mk_loft` and a scale on one joint, not a new primitive. The town is boxes with flat pastel albedo and no texture at all,
and it reads because the palette is designed, not because it is detailed. The camera is almost always at chest height
with strong leading lines (the street, the ladder, the tower). Nothing in it needs anything wuBu3D does not have; it
needs a brighter grade and one-word captions.

### Correction to §11 and §12: the cue list was dead code in every shipped film

Both of those sections compare our captions on the assumption that the `film_caption()` cue list is what reaches the
screen. It is not. Every one of the six films generates a **word track** (`TOON_WORD`), and `tools/toon.c` had

```c
#ifdef TOON_WORD_N
    tq.cap = wnow;                       /* the word track, and nothing else */
#else
    tq.cap = wnow ? wnow : film_caption_at(fl, t, &cap_a);
#endif
```

so with a word track present the cue list was **never consulted**. Two published claims inherit the error:

1. **The 0.20 s caption-onset lag (§11) had no effect on any film.** It shifts `film_caption()` cues, which were not
   drawn. The measurement itself stands -- reference 12 really does land its captions a median 6 frames after the cut --
   but the fix did not reach the screen. On themark frames 0-277 the caption after the cut at 8.7 s sits 7 frames into
   the shot because that is where the *word* falls, not because of the lag.
2. **"12 words per caption over 2.44 s" (§12) describes the cue, not the picture.** The word track reveals a spoken line
   two words at a time: at 1.33 s of a twelve-word line the frame reads **"i know"**, and at 17.2 s it reads
   **"a slash"**. So our captions are already short chunks -- the real difference from reference 14 is *what the chunk
   is*: ours is a fragment of a sentence being spoken, theirs is a single label for the whole shot, held static.

The cue list is now reachable on purpose. `WU_LABELS=1` prefers it over the word track, and `tools/toon.c` builds a
**one-word-per-shot track** from data the document already carried (`TOON_MOTIVE[i].cue`, the word each shot starts on),
each label starting at the measured 0.20 s lag and ending 0.25 s before the cut. Verified on themark frame 40:
`imgdiff` default versus `WU_LABELS` = **7,033 px (0.763 %), max delta 255, bbox x 270..447 y 907..977** -- the caption
lane and nothing else -- with the frame reading **"i know"** by default and **"know"** under the label track.
