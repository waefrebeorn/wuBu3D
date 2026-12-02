# DEVIL'S ADVOCATE — wubu3d

Written 2026-12-02 against the tree as it stands, aimed at one question:

> **The gates are green. Does that mean a viewer of the genre would call the film good?**

Every claim below names a gate, a file or a number I produced from this repo today. Numbers that came from
rendering or parsing are marked *(measured)* with the command or file they came from. Where the repo's own
record already contains the admission, I quote it and give the item number, because the most damaging facts in
this audit are things this project wrote down and then kept doing.

**Method.** The negative-control discipline in `devils-advocate-c-review` applies to arguments as well as C: a
claim that cannot be falsified by a measurement in this tree is not evidence, it is taste. So each section ends
with the artefact that would settle it. Where a gate is described as unable to see a defect, the proof offered
is a defect that already shipped through it, not a hypothesis about one.

---

## 0. The verdict, in one paragraph

The film is 59.72 s, 41 shots, 59 caption cards, one actor, one street. **Six shots are declared inserts** (`want =
-1.0` in `tools/film2_script.h`, from `INSERTS` at `film2_build.py:264`); the other 35 must show the lead or
`vis_gate` fails them outright (a non-insert reading under 0.25 is a hard fail). The genre this is copying
cuts to **the thing the line names**, one object per beat, 91 cuts in 159.8 s (`docs/stories/FORMATS.md`, section
B). Our film cuts to a man's torso and prints the words underneath it. And the instrument set has been built to
measure that man: 12 of 63 DONE entries are gates, 12 are camera framing, 7 are captions, 5 are story — and the
gates police the body, the size and the card's spelling, never whether the frame contains the noun the card
names. The project's own record says this out loud in item 71 — *"The gates all passed. Then eleven frames were
rendered and looked at, and the film was not a street"* — and the entries written after it are more instrument
(68: shot freshness, 69: gate caching, 70: which clock the AO check reads), not more film.

---

## 1. What the gates can and cannot see

| gate | what it asserts | a defect it would pass | evidence from WORKQUEUE where it did |
|---|---|---|---|
| `vis_gate` | every shot's **median visibility of the graded body** ≥ 0.75 above the frame midline, no single reading < 0.25, the cut plan names every shot, and the solo-render angle equals the batch angle | a lead standing in front of **nothing** — the number is about the body's pixels, and a body at 100 % against a blue field scores 1.00 | **71**: "shots 7 and 9 were a character on a bare plane against sky with nothing behind him at all… `vis_gate` scored him 1.00 visible." Also 42: `vis_gate` PASS "at a *better* worst median than before (0.966 → 0.998)" — closer shots hide him behind less scenery, so the metric improves as the film gets smaller |
| `subject_gate` | the solver's worst-scored sample and the frame's own verdict name the **same actor** within 0.05 | two bodies a hundredth apart (reported as a "near-tie" and passed), and every declared insert (`want = -1`), where nobody is measured at all | **42**: "`0 disagree, 2 near-tie, worst gap 0.010` … what changed is that the gate stopped calling a 0.01 tie a defect, which is a judgement and is written here as one." **OPEN item 5**: `make subjectctl` now prints `PASS (107 shots in 4 films, 107 samples, 0 disagree…)` — the negative control cannot fail any more, so the gate is unproven at this HEAD |
| `framing_gate` | per shot `\|landed − asked\| ≤ 0.05` (10 % above 1.0), ≥ 4 size tiers, one ≥ 0.80, one ≤ 0.40, one crop > 1.00 | a crop **through the skull**, a lens **inside a shopfront**, a frame with **no head in it** — it compares the frame to the table, and the table is the thing that was wrong | **66**: "the lead's face cut by the left edge, half the head out of frame… `framing_gate` passed 1.70 both times, because 1.70 is what the plan asked for." **45**: "a 2.20 face crop… renders a flat teal wall with no head in it" — the response was to lower the class to 1.45, not to gate the near plane |
| `caption_gate` | cards joined == `TOON_SCRIPT_TEXT` (digit-split tokens), ≤ 26 chars per card, ≥ 1 card, no single-letter card, ≥ 1 content word per card, no card ends on a function word (last exempt) | a card **printed across the subject**, a card sequence no viewer can assemble, a 22-character card whose rendered cap height is 27 px. It never opens a frame. Its width ceiling is **26** (`caption_gate.sh:29`) against the builder's **13** (`film2_build.py:452`) — exactly double, so no card the builder can emit can fail the width test | **72**: "Both found by looking at cards, not by reading the gate. `caption_gate` passed the whole time" — while shot 17 read `NOT COME SO I` and the line sat at 0.745, on sneakers measured at 0.83–0.87. **50**: type at "**2.8 %** of the height" with the gate green. **67**: `AT 9:14` passed as a content card |
| `titles_gate` | three files under 600 lines; `toon_titles_draw` defined once and called once; two frames byte-identical to the inverse build | the caption in the **wrong place, wrong size, wrong colour, wrong format's setter** — it is in `make check`, and it is the only gate whose subject is the caption, and it measures none of the caption | `tools/toon_titles.c` lines ~128 and ~143: one function, two comments fifteen lines apart, both citing measurements of the references, saying the card goes at the **TOP (0.045)** and that "**the three references put the word under the feet, on the ground**". Both cannot be true. The shipped default is the lower-third yellow one (system **A**, the talker) on a film cut in system **B** (the story) |
| `pace` | mean shot ≤ 2.60 s, longest ≤ 4.00 s, per film | 41 shots of which **12 are the identical 0.34 wide** (18.05 s, **30 % of the runtime**) and one is 0.45 s; a 4.7 s hold split at its midpoint satisfies the number without adding a picture | **47** (29 shots, mean 2.059, PASS, longest 2.960) then **55** (41 shots, mean 1.457, PASS). *(measured)* current: `./pace tools/film2_script.h` → `41 shots, mean 1.457, shortest 0.450`; `want` histogram → `0.34×12, 0.62×7, -1.0×6, 0.0×4, 0.72×4, 0.45×3, 1.15×2, 1.45×1, 0.88×1, 0.56×1` |
| `coverage` | **75 % of shots inside a ≥ 90° arc** around the subject; inserts excluded from the arc; locations printed as a note that cannot fail | 41 shots of one man on one street, from every side — the arc is *angles*, not pictures | **52**: "after: 29 shots, 1 set, 75 % core 93.1 deg" → PASS. **71**: the 115° turn that satisfied it put a void behind him in shots 7 and 9 |
| `story_shape` | lexical callback rate, longest dead stretch (< 8 s), densest 6 s window; fails only if **nothing** pays off | a film that is a list of new nouns; all four films pass | **58**: "All four therefore pass, with the report as the product." *(measured)* `./story_shape tools/film2_script.h` → `callback 0.27, dead run 7.5 s, pays off at 85 % … PASS`. **62**: the same film's number moved 0.25 → 0.27 because of a **bug in the tool** (card end vs start times), not a word of the film |
| `first_frame` / `ship_film` | frame 0 luma ≥ 40 and ≥ 60 % of steady state; output audio not silent (−50 dB) and duration matches | a fully lit frame with no story; audio that is **not the voice the cards were cut on** — there is no sync check anywhere | **65** (luma 16 → 105.3); **49**: "Every clip this box has handed over was muxed against the binary's wav, so every one of them shipped at **−91 dB**". The card times come from the voice track (`film2_build.py:556`); no gate compares a card's start to a word onset in the delivered file |

### Three things no gate in `make check` measures

1. **Whether the frame contains the noun the card names.** 3 beats of 23 have an insert (8.08 s, 14 % of the
   film). *(measured: `INSERTS` at `film2_build.py:264`, six `want = -1` shots in the header.)*
2. **Whether the cut lands on the word.** *(measured: 59 card starts vs 41 shot starts — 15 of 59 card starts are
   within 0.06 s of a cut; median distance to the nearest cut 0.18 s; worst 0.95 s; 19 of 41 shots carry two
   cards; four gaps with no card at all totalling 4.86 s.)* In the reference, the card change **is** the cut
   (`FORMATS.md`: "cut on the word, not the sentence").
3. **Whether the frame is a picture.** `shot_fresh.c` differences mean luma; that is how item 68 mistook two
   samples of one 2.37 s hold for "the same shot" and then concluded the instrument was right and the eye was
   wrong. There is no gate whose output is a frame a human reads.

Also worth stating plainly: **`caption_gate` is not in `make check`.** *(measured: the `check:` target at
`Makefile` lists 27 prerequisites and `caption_gate`, `pace`, `coverage`, `story`, `first_frame`, `ship_film`
are not among them.)* Eight of the 27 that are there are plumbing — `pedantic`, `headers`,
`size_gate`, `test_census`, `dead_modules`, `alloc_check`, `include_check`, `dupcheck`. The suite is wired to
protect the renderer from itself, not the film from the viewer.

---

## 2. Where effort went

63 DONE entries (`grep -n '^### ' docs/WORKQUEUE.md`, which includes the REFUTED item 6 and the grouped
items 32-37, 38-40, 8-10). Counted by subject:

| subject | entries | share | which |
|---|---|---|---|
| engine / renderer feature | 16 | 25 % | 1, 2, 3, 4, 5, 7, 11, 12, 13, 15, 16, 17, 18, 21, 27, 32-37 |
| framing / camera / staging | 12 | 19 % | 26, 38-40, 42, 43, 45, 52, 53, 57, 59, 60, 66, 71 |
| gates / measurement | 12 | 19 % | 20, 28, 29, 30, 31, 48, 51, 54, 64, 68, 69, 70 |
| plumbing / build / process | 9 | 14 % | 14, 19, 22, 23, 24, 25, 41, 44, 49 |
| captions | 7 | 11 % | 8-10, 50, 56, 61, 67, 72, 73 |
| story / pacing | 5 | 8 % | 46, 47, 55, 58, 62 |
| colour / lighting | 2 | 3 % | 63, 65 |

**What that distribution says.**

- **21 entries (33 %) built instruments and pipeline; 16 (25 %) built the renderer.** Well over half the queue is
  about making the machine able to see, or making the machine. For a genre whose contract is "the caption is the
  narration", the instrument-building has outgrown the thing being instrumented.
- **Captions: 7 entries, and 5 of them are repairs after a frame showed the defect.** 50, 56, 67, 72 and the
  caption half of 8-10 all begin with something seen on screen — 2.8 % type, `IS AN` alone, `AT 9:14` alone,
  `NOT COME SO I` printed across shoes. Not one entry asks whether the 23 beats are worth filming. The narration
  is one paragraph (`TOON_SCRIPT_TEXT`, 122 words) that has not changed since item 50; every subsequent item
  moved a camera or re-broke a card around words nobody re-read.
- **Story: 5 entries, and none of them on the shipped film.** 46 and 47 measure and split holds; 55 is a constant
  (`WU_HOLD`); 58 builds an instrument that "passes all four"; 62 writes a *different* film (FILM11). The 59.72 s
  film on disk has never had its script edited on the evidence of `story_shape` — its callback went up only
  because the tool was fixed.
- **Colour/lighting: 2 entries (3 %), while the OPEN queue carries the lighting drift as a defect a viewer sees.**
  OPEN item 7: "Shot 17 renders dusk-blue and dark; shots 1, 11 and 21 of the same film render flat daylight."
  *(seen again today: frame 20 is bright daylight, frame 700 is dusk-purple, frame 1100 is dusk-purple with a
  daylight sky — three lights in one street.)* That is a one-frame defect that no gate opens, and it has 2/63 of
  the effort.
- The honest summary: **this project has been building a camera test rig and calling it a film.** The
  distribution is what you would expect from a renderer with a film attached, not from a short-form story with a
  renderer underneath.

---

## 3. Six assumptions that are probably wrong

**A1. "A shot is readable when the lead is visible."**
The gate is built on this (`vis_gate`'s floor is the graded body's pixel count) and 35/41 shots obey it. But in
this genre the readable shot is the one that shows **the noun the line names** — clipboard, knife, shoes, sign —
and visibility of a person carries none of that. Evidence against: `INSERTS` exists precisely because "the
street and the pavement — the film's own thesis, stated in dialogue and never shown" (item 57), and it covers 3
beats. **Settling artefact:** hand-label all 41 shots "does this frame show the content noun of the card playing
on it? Y/N" and count. Prediction: ≤ 6 of 41 (the six insert shots). Publish the count either way.

**A2. "Caption quality is a text property."**
`caption_gate` reads the header, never the frame. The two caption defects that actually shipped were
**typographic** (0.745 across the sneakers, and 27 px type = 2.8 % of height), and one was grammatical
(`NOT COME SO I`). The gate now catches the grammatical class and still cannot see the typographic one — its
width test is a character count with a ceiling double the builder's own rule (26 vs 13). **Settling artefact:**
for each of the 59 cards, render the frame at its midpoint, compute the ink bounding box and the cap height in
pixels, and the mean luma behind the text. Count cards with cap height < 40 px, cards whose bbox intersects the
subject silhouette, and cards on a background whose luma is within 40 of the type's. Prediction: 21 cards
(shorter than 0.5 s) fail the read-time test the gate does not have, and several sit on the torso.

**A3. "Cutting faster makes it feel like the genre."**
Mean shot is now 1.457 s against a reference at 1.76 s (B) and 1.03 s ("In this town there is only one rule"),
so the pace work succeeded at what it measured. But the genre's rhythm is not the *rate*, it is the
**coincidence** of cut and word. *(measured: 15 of 59 card starts are within 0.06 s of a cut; median offset 0.18
s; worst 0.95 s.)* We cut 41 times and change the card 59 times, so **44 of the 59 card starts — 75 % — happen
while the camera holds**. That is a slideshow with subtitles, at genre speed. **Settling artefact:** the distribution of
|card start − nearest cut| before and after any change; if a cut carried the word, the median would be ~0.

**A4. "The size ladder is visual variety."**
The class is `_CYC[_ci % 8]` over membership in a **literal set of eleven beat names**
(`CLOSE = {"hook","still","name",…}`, `film2_build.py:147,209`). It is a counter, not a response to a line: the
same sentence in a different position gets a different size, and a beat's card has no influence on its class.
*(measured: of 41 shots, 12 share `want = 0.34` exactly, 6 are inserts, 4 have no class at all — 22 of 41 shots
are not differentiated by the ladder.)* **Settling artefact:** permute the order of `BEATS`, re-emit, and diff
the `want` column — if every shot's class changes, the ladder is measuring beat position, not coverage. Second
artefact: two shots at 0.34 and two at 1.15 shown side by side; the question is whether the class tells you
anything about the line.

**A5. "Measured against the corpus means in the format."**
`wu_refstat` gives luma, saturation, cut rate and hold length. None of those is what makes format B what it is.
Item 65 admits the position: "We are inside the corpus band and **sitting at the top of it every time**"
(luma 102.8, sat 0.535, against the reference's 88.2 / 0.333). A film can match every scalar and still be a
talking head. **Settling artefact:** run `wu_refstat` on our delivered MP4 and on both reference files and add
the one column that separates them: **pictures per caption card** (ours 41/59 = 0.69; and the object count per
beat). If the reference's number is > 1 and ours < 1, the corpus table has been measuring the wrong axis.

**A6. "Green gates mean the film is finished."**
The tree's own strongest evidence is item 71: all gates green, eleven frames looked at, the street was one wall
and the lead stood in a blue void. Items 66, 72, 45, 60 and 59 repeat the pattern: the defect was found by
rendering and looking, then a gate was written for the *instance*. That is how a suite gets 27 gates in
`make check` and still cannot answer "is this good". **Settling artefact:** take the shipped 59.72 s, sample ten frames at random
without reading any gate output, and score four binary questions — (1) is the card's noun visible, (2) is there
ground under the feet, (3) is the card clear of the body, (4) is the light the same as the previous shot. If ≥ 3
of 10 frames fail any one question, the suite's green is a statement about the renderer, not the film.

---

## 4. What to cut

1. **`docs/STORYBOARD_film2.md`.** It is stale in the two columns that matter: `asks` shows `1.900`, a class
   that has not been in `_CYC` since item 66, and the card column reads `SELL A` / `DOG STAND` where the current
   header reads `SELL` / `A DOG STAND`. It is the artifact item 51 built so a human could approve a film
   **before** a render, and it currently approves a film that no longer exists. Delete it, or regenerate it
   inside `make storyboard` and fail when it differs from the header.
2. **The eleven control binaries at the tree root.** `film2_unsplit`, `why_unsplit`, `toon_unsplit`, `film_lua`,
   `film_lua_nodof`, `film_lua_nosky`, `film_lua_nostage`, `toon_auto_pat`, `toon_auto_zero`,
   `propsprobe_unsplit`, `wu3d_wet` — about 6.4 MB of unrebuildable negative controls checked in beside `film2`.
   A control that exists only as a binary cannot be re-proven; `make subjectctl` (OPEN item 5) is the proof of
   what happens next: the control passes 107/107 and the gate is unproven at this HEAD.
3. **The 600-line limit as a blocking gate.** Items 22, 23, 24, 25 and 44 — five of 63 entries, 8 % of the
   queue — exist to satisfy `size_gate`, and item 25 records the cost: `toon.c` at 621 lines "**stopped every
   gate behind size_gate**". A line count that runs first in `make check` has veto power over the renderer's
   entire suite. Keep it as a report; never as a prerequisite of `check`.
4. **`tools/size_gate.py`.** Kept "as the reference implementation" after the port (item 44). This tree has
   `dead_modules` and `dupcheck` specifically to kill code with no caller. Practise it.
5. **The eight environment switches that change the picture and are not in `flags_gate`'s eight baselines:**
   `WU_CAP_STYLE`, `WU_CYC`, `WU_FORCE_FRAC`, `WU_GUARD_FIXED`, `WU_RF_BODYA`, `WU_NO_AUTOFIX`,
   `WU_NPC_NEAR_OFF`, `WU_NPC_NEAR_D`. Every one of these is a control living inside the shipped binary, so the
   film that was measured and the film that ships differ by a variable nothing pins. Move them behind
   compile-time `#ifdef` in a probe build, as the skill's negative-control pattern already requires.
6. **The `else 0.34` branch at `film2_build.py:209`.** The connective beats get one class, forever: *(measured:
   12 shots, 18.05 s, 30 % of the runtime at a single size.)* OPEN item 3 already names this and it has stayed
   OPEN while five separate entries were spent on caption phrasing.
7. **`docs/RESEARCH_100.md` (1305 lines) and `docs/IMPROVEMENTS_100.md` (118 lines).** Ten parallel research
   tracks on rigging, animation and engine style, produced for a 60-second vertical short whose current defect
   is that the camera never looks at the thing the words name. Abandon them; the tree already cannot afford the
   films it has.
8. **`film3/THE_LAMP.mp4` and the film4–film10 lane as a genre.** *(measured by `ffprobe`: 854×480, 47.0 s,
   landscape, no caption; four sampled frames measure mean luma 28.6–41.7/255, 11–16 %.)* That is not a variant
   of a 540×960 caption-driven short; it is a different product, and it is sitting in the tree as a shipped
   artifact. One format, or say plainly that the tree makes two.

---

## 5. The smallest change that would most improve a finished film

**Let the card place the cut.**

Today the film is cut by a clock and captioned by a sentence, and the two are independent: `film2_build.py`
splits a beat at `mid = start + span/2` whenever the shot runs past `HOLD = 2.0` (lines 329–384), and the cards
are cut from word timings in a separate pass (lines 440–551). The result is 41 cuts and 59 cards, 19 shots
carrying two cards, 15 of 59 card starts on a cut, median misalignment 0.18 s, worst 0.95 s, and four stretches
totalling 4.86 s with no card at all.

The change: **split the shot where the card changes, not at the hold midpoint**, and delete `HOLD`. Every
mechanism already exists — the midpoint split already produces a second shot with its own `WANT` class and a
size change on the same eye line, and `align_beats` already maps word indices to beats. This makes the card
boundary the only thing that can create a cut.

Why this one and not something bigger:

- It is **one loop and one constant** in one file, and it needs no new geometry, no new lens, no new props, and
  no new words. The props that do not exist (the name tag aimed at empty air, item 53) stay nonexistent; this
  change does not depend on them.
- It converts the film's unit from "beat" to "card", which is what **"the caption IS the narration"** means.
  59.72 s over 59 cards is a mean of 1.01 s: dead on the competitor's 1.03 s mean (item 55) without a pace gate
  deciding anything.
- It fixes the failure the eye actually reports. A cut that lands on the word gives the eye a new picture at the
  exact moment the sentence moves; a cut 0.18 s late gives it a new picture while it is still reading.
- It makes the previous fixes composable: a card that ends on a noun now ends on a cut, so the insert table
  (which already can point a lens at the car, the pavement and the street) becomes the natural place to put the
  noun — the film starts to look like the format instead of like a camera test.

**How to check it by looking.** `make storyboard` prints one cell per shot with its card. Before: 41 cells, 19
of them carrying two cards, which is exactly why the sheet read as one man in 29 poses (item 51). After: 59
cells, one card each, and two rules you can apply with your eyes and a red pen:

1. Every cell's card must name something **visible in that cell** — if the card says `CRACK` and the cell shows a
   flat pavement with a dark scratch a few pixels wide on it (frame 700 of the current build), that is a defect
   you can see without a single number.
2. No cell may be the same size and angle as the cell before it, with only the words changed — the eye reads
   that as a stutter even when `cut_grammar` calls it legal (item 68's "legal and fresh are different
   questions").

**What it will not fix, stated so nobody claims it does.** It does not put the car, the stand or the tag on
screen, it does not stop the caption sitting on the lead's chest, and it does not make the light the same in two
adjacent shots. Those are three separate jobs, and the caption's position is the cheapest of them: `WU_CAP_STYLE=top`
already renders the genre's setter (`toon_titles.c:133–140`, checked by eye in item 73) and is not the default —
but moving a word from the bottom of a frame to the top of a frame that shows nothing the word names is
polishing a subtitle. Cut on the card first. Then look at the 59 cells and decide what the film is about.
