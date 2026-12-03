# PACKAGING.md — the title, the cover, the first 1.5 s, and the comment farm

Everything the video is wrapped in. The audio, the cut cadence and the caption grammar are settled in
`AUDIO_RULES.md`, `GENRE_PRODUCTION.md` and `ENCODING.md`; this document covers only the four surfaces a
viewer meets before the story starts — **the caption-line title, the frame-0 cover, the first 1.5 seconds,
and the comment section** — plus how parts are numbered.

## Method, and what is measured vs read

Three evidence classes, kept apart in every claim below:

1. **Measured here.** 11 vertical videos downloaded with `yt-dlp` (720×1280 or 1080×1920, 30 fps, 38–313 s),
   frames extracted with `ffmpeg` at 0.0 / 0.4 / 0.8 / 1.2 / 1.5 s, a 10 fps frame-difference pass over the
   first 3 s to time cuts, and 100 ms RMS windows over the first 2 s to test for an audio lead-in. These are
   the only numbers in this document that are ours.
2. **Read off the platform.** Titles, view counts, durations and comment text pulled from TikTok and YouTube
   on 2 Dec 2026 (`yt-dlp` metadata + the live DOM at a 390 px emulated viewport). 120 usable titles were
   collected: 88 from the `#inthistown` tag feed, 19 from `@larpniverse`, 13 from `@neyroblox23`.
3. **Second-hand.** Character budgets, the meme's naming, the engagement study. Each carries its URL and each
   is weaker than 1 or 2 — the truncation numbers in particular disagree with each other, which is why §1.3
   measures the window instead of trusting a blog.

The `#inthistown` sample is **biased by construction**: every video in it was found by searching the phrase,
so the share of titles containing the phrase (54/88) is a floor set by the search, not a natural rate. The
two account samples are not biased this way and are the ones to trust for house style.

---

## 1. TITLES

### 1.1 What the field actually does — 20 quotes

Views and lengths read 2 Dec 2026. The visible part of a TikTok "title" is the caption text before the first
hashtag; the hashtag tail is metadata and is trimmed in the quotes below except where the tail is the point.

| # | title as published (visible part) | account | views | len | class |
|---|---|---|---|---|---|
| 1 | `While they are out partying🪩` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7707635922652630285) | 96.2 M | 27 | object / clause fragment |
| 2 | `Everybody sasy HUSS HUSS HUSS` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7709154079179558175) | 58.4 M | 29 | chant line |
| 3 | `In this town, every time someone says your name, you get $1… my name is Huss 💰👀` | [@neyroblox23](https://www.tiktok.com/@neyroblox23/video/7712482559254400286) | 13.3 M | 81 | deictic + narrator clause |
| 4 | `In this town everyone is playing GTA 6 except me 🎮` | [@synelite1](https://www.tiktok.com/@synelite1/video/7710291075755216160) | 14.2 M | 50 | deictic + `except me` |
| 5 | `Every night our parents send us outside 🌙` | [@synelite1](https://www.tiktok.com/@synelite1/video/7713680158716087591) | 12.3 M | 43 | first-person clause |
| 6 | `Showers cost millions 🚿` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7707058457534369037) | 11.6 M | 23 | object + verb, no frame |
| 7 | `In this town, everyone's footprints GLOW at night! 👣😳` | [@jexario](https://www.tiktok.com/@jexario/video/7713613867498130721) | 8.9 M | 57 | deictic rule sentence |
| 8 | `In this town, everyone has to dance!` | [@talesbyyoshi](https://www.tiktok.com/@talesbyyoshi/video/7713798852301557023) | 7.6 M | 36 | deictic rule sentence |
| 9 | `In this town nobody can sleep 😨` | [@elii.rbl](https://www.tiktok.com/@elii.rbl/video/7711080329414528270) | 7.3 M | 32 | deictic rule sentence |
| 10 | `In this town food is banned 😨` | [@elii.rbl](https://www.tiktok.com/@elii.rbl/video/7713137884517109006) | 2.3 M | 31 | deictic rule sentence |
| 11 | `In this town, everyone has to do the Renegade… or the whole town gets deleted` | [@talesbyyoshi](https://www.tiktok.com/@talesbyyoshi/video/7712293317832133919) | 2.3 M | 79 | deictic rule + cost |
| 12 | `In this town, every time someone gets your name wrong, you get $1… my name is Hush 💰😭` | [@neyroblox23](https://www.tiktok.com/@neyroblox23/video/7713636208269675806) | 2.1 M | 85 | deictic + narrator clause |
| 13 | `In this town burgers are illegal 😱` | [@elii.rbl](https://www.tiktok.com/@elii.rbl/video/7710355376276819214) | 1.7 M | 34 | deictic rule sentence |
| 14 | `In this town, nobody never sleeps 😴` | [@wayne.blox](https://www.tiktok.com/@wayne.blox/video/7712543565087280402) | 1.3 M | 34 | deictic rule sentence |
| 15 | `In This Town, If You Lose He EATS You…` | [@noobertrants](https://www.tiktok.com/@noobertrants/video/7712279288359193870) | 1.0 M | 37 | deictic rule + cost |
| 16 | `In this town, a man in a long coat takes any kid still awake at midnight. Tonight, I can't sleep 🌙` | [@bellhollow.stories](https://www.tiktok.com/@bellhollow.stories/video/7714102061868092685) | 777.7 K | 96 | deictic rule + first person |
| 17 | `Golden Tree🌳` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7712447895957556494) | 536 K | 12 | two-word object |
| 18 | `Checkmate♟️` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7709956179715230989) | 681 K | 10 | one-word object |
| 19 | `Vamp takes credit🧛` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7713554451310644493) | 261 K | 18 | subject–verb, 3 words |
| 20 | `1347 Part 1` | [@larpniverse](https://www.tiktok.com/@larpniverse/video/7714792197949803806) | 20.4 K | 12 | number-led + part label |
| 21 | `In this town, every kid looks exactly like their dad… except me. Part 2 👀📬` | [@neyroblox23](https://www.tiktok.com/@neyroblox23/video/7711754625401015583) | 444 K | 68 | deictic + part label |
| 22 | `In This Town, Everything Is Divided By Two Sides Fire And Ice! Part 1 🔥🧊` | [@redvelvix.yt](https://www.tiktok.com/@redvelvix.yt/video/7714781084344519949) | 64.8 K | 74 | deictic + part label |
| 23 | `If you say "I hate you" here, your family loses a year #roblox #story` | [Nupkill2, YouTube](https://www.youtube.com/watch?v=8lEzhmCbLoE) | 31 K | 66 | second-person condition |
| 24 | `In This Town Roblox Stories Compilation (#3)` | [TeamDeam, YouTube](https://www.youtube.com/watch?v=vgIPK2TM02c) | 127 K | 44 | series label |

Two things jump out of the column before any counting. **The top two videos in the entire wave (96.2 M and
58.4 M) do not use the "In this town…" sentence in the title at all** — they name the situation or the chant.
And **the accounts that do use the sentence never shorten it**; they spend 70–96 characters, which is more
than a phone will show them (see §1.3). The rule sentence in the title is a *search* asset and a *screenshot*
asset, not a feed-reading asset.

### 1.2 Counts per type

Classified by the shape of the visible title, one label each, first rule that matches wins: bare deictic
fragment → deictic + `except me` → deictic rule sentence → part-labelled → number-led → ≤4 words (object) →
everything else.

| type | #inthistown feed (n=88) | @larpniverse (n=19) | @neyroblox23 (n=13) | total (n=120) |
|---|---|---|---|---|
| deictic rule sentence (`In this town/world, X`) | 54 | 2 | 9 | **65** |
| deictic + `except me` hinge | 6 | 0 | 4 | **10** |
| bare deictic fragment (`In this town` alone) | 12 | 0 | 0 | **12** |
| object / noun phrase, ≤4 words | 4 | 10 | 0 | **14** |
| first-person or other clause (no frame) | 10 | 6 | 0 | **16** |
| number-led | 1 | 1 | 0 | **2** |
| part-labelled (`Part 2`, `(Part 2 soon)`) | 1 | 0 | 0 | **1** |
| **titles containing "huss"** | 6 | 1 | 4 | **11** |
| **titles containing `except me`** | 7 | 0 | 4 | **11** |
| **titles containing an emoji** | 39 | 0 | 7 | **46 (38 %)** |

Read the account columns, not the total. There are **two title schools in one lane**:

- **@larpniverse — the cryptic school.** Median visible title **21 characters**. 10 of 19 are four words or
  fewer and name the story without stating its law (`Golden Tree`, `Lighthouse`, `Checkmate`,
  `Vamp takes credit`, `Showers cost millions`); 6 are a bare clause with no deictic frame at all
  (`Promises need to be kept`, `Never get an F`, `Everybody is born with an item`, `He tried to fix
  hypergamy`). It almost never writes the rule
  sentence (2/19) and almost never uses the phrase that made it famous. The title is a **label for a story you
  have to watch to understand** — it withholds, and the withholding is the hook.
- **@neyroblox23 — the SEO school.** Median **69 characters**. 13 of 13 are `In this town, …`, 4 end in the
  `except me` hinge, every one carries 5–6 hashtags including `#huss`. Same lane, same runtime, opposite
  theory: the title is the first line of the script, pasted.

The middle of the distribution is the `#inthistown` feed itself: 54/88 deictic sentences, i.e. the tag and the
sentence have become one unit for everyone who is not already big.

POV, as a title form, is **absent**: zero of 120 titles begin `POV`. The question is not a title form either —
no title in the sample opens with one, and the single question-shaped title in the lane puts the question in
the *second* clause: `In this town, you're not allowed to clap your hands… so why do I hear clapping every
night? 👏🚪`, [@neyroblox23](https://www.tiktok.com/@neyroblox23/video/7713302039731768590), 6.6 M. That is a
TikTok-specific finding: the question hook migrated *inside* the rule sentence rather than becoming the title.
(Counting titles that *end* in `?` is not possible from the extractor — `yt-dlp` truncates long TikTok
captions at ~70 characters — so this rests on the rendered pages of the two long-title accounts, not on the
120-title count.)

### 1.3 The character budget

Three numbers, in decreasing order of reliability:

1. **Measured here.** At a 390 px emulated viewport, the TikTok feed caption box renders **341 px wide at
   14 px type with 18 px leading, clamped to 2 lines (36 px tall)**. A greedy wrap of a real lane caption at
   that width fits **52 characters in line 1 and ~88 across both lines** before the text is cut. So:
   **~88 characters is what a phone shows; ~52 is what it shows without asking the viewer to look twice.**
   The median visible title in the corpus is 39.5 characters — the field is already writing to the first line.
2. **TikTok's hard cap.** 2,200 UTF-16 units for a video caption, per TikTok's Content Posting API reference
   ([blipix.pro](https://blipix.pro/blog/tiktok-instagram-caption-limits), which quotes the API:
   "The maximum length is 2200 in UTF-16 runes"). Not a display figure — nobody publishes the display figure.
3. **The blog consensus, which disagrees with itself.** One guide says ~55 characters show before the "more"
   fold ([wordlycount](https://wordlycount.com/blog/tiktok-caption-character-limit)); another says ~100
   ([charactercounthub](https://charactercounthub.com/tiktok-caption-length/)); a third refuses to name a
   number and says only "the visible part is short" ([blipix](https://blipix.pro/blog/tiktok-instagram-caption-limits)).
   The 55 figure matches our 52-character first line; the 100 figure matches our 88-character two-line box.
   Both are describing the same window from different devices.

**On YouTube the budget is smaller and better sourced.** A Shorts title may run to 100 characters but
**roughly 40 show in the Shorts feed**, 40–50 in the mobile home feed, 50–60 on mobile search
([vidtraffic](https://vidtraffic.com/blog/youtube-title-character-limit)) — "design for the smallest window,
not the biggest". Lane titles blow straight through this: Nupkill2's
`If you say "I hate you" here, your family loses a year #roblox #story` is 66 characters, so on the Shorts
shelf a viewer sees `If you say "I hate you" here, your family lo…` — which happens to still work, because the
condition is front-loaded.

**Working rule: put the whole payload in the first 40 characters, allow 52, and treat 88 as the hard stop on
TikTok / 40 on YouTube Shorts.**

---

## 2. COVER FRAME

For a muted autoplay feed the cover *is* frame 0 — there is no separate thumbnail moment until the video
enters a profile grid. What frame 0 contains, per video, measured:

| video | frame 0 (t=0.000) | text on frame 0 | first cut |
|---|---|---|---|
| [@bellhollow.stories — long coat](https://www.tiktok.com/@bellhollow.stories/video/7714102061868092685) | Wide, eye-level, wet cobbled street at night; a small figure in a long coat and top hat centred, town and pine ridge behind, lamps reflected in the puddles | **`IN THIS`** (yellow `IN`, white `THIS`), lower third | 1.4 s |
| [@noobertrants — bell rings 13](https://www.tiktok.com/@noobertrants/video/7714288327729351949) | **Extreme close-up of a face**, mouth open mid-syllable, filling the top half of the frame | `in` | **0.1 s** |
| [@elii.rbl — food is banned](https://www.tiktok.com/@elii.rbl/video/7713137884517109006) | Static frontal: a `NO FOOD` sign (red circle-slash over a burger) on a pole in front of a civic building, a character walking past | `IN` | none before 2.2 s |
| [@neyroblox23 — $1 per name](https://www.tiktok.com/@neyroblox23/video/7712482559254400286) | High aerial over a blocky suburb: roads, palms, a gold-domed tower on the skyline | `In` | 1.5 s |
| [@redvelvix.yt — monster sees red](https://www.tiktok.com/@redvelvix.yt/video/7714402549234666765) | High aerial over a suburban street at night, one red-lit figure far down the road | `in` | 0.7 s |
| [@wayne.blox — two children knock](https://www.tiktok.com/@wayne.blox/video/7714748629617036551) | Static frontal wide of a porch: two small characters behind a white picket fence, lit windows, planters | `in` | 1.2 s |
| [@larpniverse — checkmate](https://www.tiktok.com/@larpniverse/video/7709956179715230989) | Low-angle wide: the blue-shirted narrator between two giant black chess-piece boulders, sky behind | `in` | 0.7 s |
| [@larpniverse — partying](https://www.tiktok.com/@larpniverse/video/7707635922652630285) | High aerial of a suburban street with a lit party in one front yard, cars at the curb, moon above | `town` (line already running) | 1.4 s |

**Does any of them put the first line of dialogue on screen as text in frame 0?** Yes — **8 of 8**, and it is
not a card: it is the ordinary one-word caption, already mid-line. There is no title card, no logo, no
"Part 1", no account handle, no black frame, in any of the eight. The word is set in the lower third, bold,
with a heavy stroke and a two-tone treatment where the current word is a different colour from the previous
one (`IN THIS` — yellow then white; `TOWN` yellow then white) — the same caption engine that will run for the
rest of the film, just switched on before the viewer arrives.

The consequence for a renderer: **the cover is not a design job, it is a scheduling job.** Frame 0 must be a
shot worth freezing *and* the first caption word must already be burned in. That is why the cover subjects
are so consistent — a **face** (noobertrants), an **object/sign** (elii's `NO FOOD`, larpniverse's chess
boulders), or a **wide with one readable element** (bellhollow's lit figure, neyroblox's gold dome). Nothing
in the set is a landscape with no subject, and nothing is a close-up of a caption.

**Covers that are not frame 0.** The profile-grid thumbnail is a separate, chooseable image, and the two
accounts handle it differently: bellhollow's thumbnail is *identical* to frame 0, caption included
(`IN THIS` visible), while larpniverse's thumbnail for `While they are out partying` is a **clean plate** of
the same street with the text absent — a frame lifted from the render before the caption pass, or an
earlier/later frame. So: the feed shows caption-plus-shot, the grid can show shot-only, and the biggest
account in the lane chooses shot-only for the grid.

One more cover detail worth stealing: larpniverse's narrator wears a shirt with **`in this town!`** printed on
it, and @neyroblox23's titles print the same phrase. In the biggest account the branding is **inside the
world**, not overlaid on it — the cover carries the franchise name as a costume, at zero caption cost.

---

## 3. THE FIRST 1.5 SECONDS

Measured on the same eight videos: audio RMS in 100 ms windows (is there a silent lead-in?), and a 10 fps
frame-difference pass (where is the first cut?).

| video | level at 0–100 ms vs file median | first cut | what the first 1.5 s is |
|---|---|---|---|
| noobertrants — bell | −21.0 dB vs −16.9 (−4.1) | **0.1 s** | face close-up on word 1, cut to the walk-and-bench wide by 0.4 s, word 2 |
| larpniverse — checkmate | −16.3 vs −19.5 (+3.2) | **0.7 s** | low-angle two-shot of narrator + chess boulders, then top-down ground |
| redvelvix — monster | −24.9 vs −20.9 (−4.0) | **0.7 s** | aerial street, then cut to low-angle full-body monster against the moon |
| wayne.blox — two children | −16.6 vs −18.3 (+1.7) | 1.2 s | porch wide, then cut to a dark hallway with a `TOCK!` SFX graphic |
| larpniverse — partying | −18.5 vs −19.8 (+1.3) | 1.4 s | one continuous aerial push over the street; the cut lands after the first line |
| bellhollow — long coat | −14.1 vs −17.0 (+2.9) | 1.4 s | wide street hold, then cut to a low pavement shot with the coat crossing frame |
| neyroblox — $1 per name | −25.3 vs −24.3 (−1.0) | 1.5 s | slow aerial push on the town, no cut inside the first line |
| elii — food is banned | −15.7 vs −17.1 (+1.4) | none before 2.2 s | one static sign shot carried by the words alone |

**Is the rule spoken before any picture change?** In **5 of 8** the first cut lands at or after 1.2 s, i.e. the
whole opening clause plays over a single unbroken shot. In **3 of 8** there is a cut inside the first second
(0.1 s, 0.7 s, 0.7 s) — and in each of those the cut is *on* the word, not before it: the face at 0.1 s is
already mid-syllable, and the monster at 0.7 s arrives with a caption word.

**Is there a silent lead-in?** No. In all eight the first 100 ms sits within 4.1 dB of the file's median
level — there is no fade, no breath, no beat of black. Audio and picture start together, and the first word is
already being spoken at t=0. Combined with §2: **frame 0 is word 1 of the rule, in sound and in text.**

**Is the first word on screen at 0.0?** Yes — 7 of 8 show the rule's opening word (`in` / `IN`) in the very
first frame; the eighth (larpniverse `partying`) is already on `town` in the first sampled frame, meaning the
line was running before the sample. Nothing in the set holds a word back to "build tension".

**What this does not establish.** Frame-difference passes cannot separate a hard cut from a fast whip or a
dissolve that lasts under two frames, so the 0.1 s figure for noobertrants is "a picture change inside the
first 100 ms", not necessarily a cut. There is no transcript with word-level timing in this lane — TikTok
publishes no caption track, so "the word lands on the cut" is inferred from the frames, not from timings.
And nothing here says whether the *voice* starts before the *first frame* renders (a pre-roll trimmed at
encode) — that would need the source project, not the upload.

---

## 4. COMMENT BAIT

Read from the live comment panels of four videos plus the titles/structures of the 120-title corpus. The
mechanisms are ranked below by how many of the collected videos carry the mechanism **in the video or its
title** (the count that can be made across all 120), not by how many comment sections were opened (four).

| rank | mechanism | how it works | corpus count | evidence |
|---|---|---|---|---|
| 1 | **Chant repetition** | Plant a nonsense word or phrase the audience can type back. The comment section becomes a call-and-response, and each comment is a vote for the video's own vocabulary. | **11 titles** contain `huss` | On `Everybody sasy HUSS HUSS HUSS` (58.4 M): `Huss huss huss yo ass home💔😭` (76.3 K likes), `HUSS HUSS HUSS boutta be the new 67 😭✌️💔` (36.2 K), `DAY BY DAY HUSS BY HUSS!!!` (6.5 K) — [video](https://www.tiktok.com/@larpniverse/video/7709154079179558175) |
| 2 | **Name insertion** | The title tells the viewer the rule pays *for their name*. Commenting is the only way to play, and every comment is a self-introduction the algorithm counts. | **2 titles** (`my name is Huss`, `my name is Hush`) | `In this town, every time someone says your name, you get $1… my name is Huss 💰👀` (13.3 M) — [video](https://www.tiktok.com/@neyroblox23/video/7712482559254400286), recycled five days later as `…gets your name wrong… my name is Hush 💰😭` (2.1 M) — [video](https://www.tiktok.com/@neyroblox23/video/7713636208269675806) |
| 3 | **Theory gap** | One character or rule detail is left unexplained on purpose. The comments do the writing, and the top comment becomes free plot for the sequel. | 1 observed | `let me guess mr gale is helping the man in the long coat or he is the man in the long coat` (8.5 K likes), `The old man with keys and peppermint is the monster isn't he?` (373), `Gale opened the window🥀🥀🥀` — [bellhollow, 777.7 K](https://www.tiktok.com/@bellhollow.stories/video/7714102061868092685) |
| 4 | **Rule-lawyering hole** | Build the law with an obvious logical hole (how do opposites have children?). Viewers cannot resist auditing the rule, and the audit is a comment. | 1 observed | `How did the parents..?` (146 likes), `How can the one on the icy side cook?`, `isn't lower making colder and higher makes it hotter?`, `then how are you born?` — [redvelvix, Fire/Ice Part 1](https://www.tiktok.com/@redvelvix.yt/video/7714781084344519949) |
| 5 | **Like-reciprocity loop** | A phrase so cheap to type that the section repeats it verbatim with `1 like` attached — engagement for its own sake, visible as hundreds of near-identical comments. | 1 observed | `let me help you clean your mind` (73.9 K likes / 404 replies), `cleaning your mind for free`, `Free mind clearing`, `cleaning your mind 1 like` (27.3 K likes) — [neyroblox, clap video, 6.6 M](https://www.tiktok.com/@neyroblox23/video/7713302039731768590) |
| 6 | **Sequel demand** | The video ends with an unresolved image; the audience asks for part 2 in public, which is a comment *and* a demand signal the account can price. | **3 titles** carry a part label in @neyroblox23's 13 uploads (incl. `(Part 2 soon)`) | `Part 2 asap`, `can't wait for part 2!` — [bellhollow](https://www.tiktok.com/@bellhollow.stories/video/7714102061868092685); `Pt 2` — [redvelvix](https://www.tiktok.com/@redvelvix.yt/video/7714781084344519949); and one commenter mourning the format: `now there is no part two` |
| 7 | **Question inside the rule** | Not a question in the title, a question as the *second clause of the law* — it reads as narration and functions as a prompt. | 1 observed | `In this town, you're not allowed to clap your hands… so why do I hear clapping every night? 👏🚪` (6.6 M) — [video](https://www.tiktok.com/@neyroblox23/video/7713302039731768590). Metricool's 2026 study of 2,314,756 TikTok posts found posts with a question earned **26.19 % more comments** ([ttsvibes](https://ttsvibes.com/statistics/tiktok-pinned-comment-engagement-impact/)) |
| — | **"Which one would you pick" / comment-gated branching / pinned comment** | **Not found in this lane.** No title or closing line in the 120-title corpus offers a choice between two options, and none of the four comment panels showed a creator-pinned comment. See UNCONFIRMED. | 0 | — |

**What the four panels actually look like.** The biggest video in the wave has **231.8 K comments** on 16.3 M
plays (1.4 %), and its top comment is not a question or a reaction — it is a *performance of the video's own
catchphrase* with 2.3 M likes on it. The bellhollow panel is the opposite: 124 comments, nearly all
speculation about one named character. Both work, but they are different farms: **a chant farm harvests
volume; a theory farm harvests dwell time and sequel material.** A 60–180 s film with a deadpan child
narrator is structurally closer to bellhollow — the narrator *reports*, so the audience *investigates*.

One negative result worth recording: on the bellhollow video a viewer writes
`nooooooooooooooooo thay got the in this town videos the only videos that ended at the end of the video now
there is no part two` — i.e. the audience now expects the genre to end closed, and treats an open ending as a
broken promise. That is the opposite of the "always leave them hanging" folk rule.

---

## 5. SERIES LABELLING

**Where the number goes.** On TikTok it goes **in the caption line, at the end, after the rule**, not in a
separate field and never at the front:

- `In this town, every kid looks exactly like their dad… except me. Part 2 👀📬` —
  [@neyroblox23](https://www.tiktok.com/@neyroblox23/video/7711754625401015583) (444 K), against Part 1's
  `…except me 👀📬` (15.2 M)
- `In this town, whoever says HUSS the loudest becomes mayor 🗣️🏆 (Part 2 soon)` —
  [@neyroblox23](https://www.tiktok.com/@neyroblox23/video/7710691725219466527) (1.4 M), where the label is a
  *promise of a part that does not exist yet* and still carries 1.4 M
- `In This Town, Everything Is Divided By Two Sides Fire And Ice! Part 1 🔥🧊` —
  [@redvelvix.yt](https://www.tiktok.com/@redvelvix.yt/video/7714781084344519949) (64.8 K)
- `1347 Part 1` — [@larpniverse](https://www.tiktok.com/@larpniverse/video/7714792197949803806) (20.4 K),
  the only case where a **number leads the title** and the part label follows it

On YouTube the same lane numbers the *series*, not the story: `In This Town Roblox Stories Compilation (#1)`
through `(#6)` (TeamDeam, #1 at 989 K), `In This World/In This Town Roblox Story Compilation #3` (Kenlay),
`In This Town... Roblox Stories FriendBob Compilation 4`. There, the number is a **volume** in a shelf, and
individual stories inside it are untitled.

So: **number in the title, not the description** — in every one of the 8 part-labelled items found, the label
is in the caption/title text. No description-level numbering was observed on TikTok at all (TikTok has no
description field separate from the caption).

**What happens to a cold viewer arriving at part 2.** Measured directly on the neyroblox pair: part 2 **re-runs
part 1's cold open frame for frame**. Both open on the same aerial of the same town at frame 0, and the
caption unfolds identically — `in` → `town` → `every` → `looks` → `like`/`exactly` → `dad` — with the only
difference by 3 s being one adverb (`like` in part 1, `exactly` in part 2). Part 2 does not recap in a new way;
it **restarts the film and diverges later**, so a cold viewer gets the rule exactly as a fresh viewer would,
and a returning viewer gets a re-read of the line they came back for.

That is the cheap, correct answer for this lane: **the "previously on" is the cold open, re-used.** It costs
zero new writing, keeps the caption engine's timing identical, and means a part-2 title never has to say
"watch part 1 first".

The counter-example is instructive: @larpniverse's numbered `1347 Part 1` sits at 20.4 K while the account's
untitled/short-titled films run 200 K–96 M. Numbering the first part is a *cost*, not a hook — nothing in the
corpus shows a "Part 1" label helping a cold viewer, and one 1.4 M case shows the label working only when it
says **"soon"**.

---

## 6. Do this, not that

| # | do this | not that | why (source) |
|---|---|---|---|
| 1 | Write the payload in the **first 40 characters**, allow 52, stop at 88 | Spend the caption on a full sentence that ends past the fold | 341 px box = 52 chars/line, 88/two lines (measured §1.3); Shorts feed ≈ 40 ([vidtraffic](https://vidtraffic.com/blog/youtube-title-character-limit)) |
| 2 | Let **frame 0 be a shot with a subject** — face, sign, or wide with one lit element | Open on empty landscape, black, a logo, or a title card | 8/8 covers have a face, an object, or a lit figure; 0/8 have a card (§2) |
| 3 | Have **word 1 already burned in at t=0.000** | Fade the caption in after a beat, or hold the first word back | 8/8 measured videos carry a caption word in frame 0 (§2, §3) |
| 4 | Start **audio and picture together**, word 1 in the clear at 0.0 | A silent lead-in, a music intro, or a breath before the line | first 100 ms within 4.1 dB of the file's median in all 8 (§3) |
| 5 | Put the **first cut at ~1.2–1.5 s**, after the opening clause | A cut in the first 300 ms, unless it lands on a syllable | 5/8 cut at ≥1.2 s; the 3 that cut earlier do it on a word (§3) |
| 6 | Title in **one of two dialects**: a ≤25-char object label, or a full `In this town, …` rule sentence | A 60–90 char sentence with no `except me` hinge and no emoji — the worst of both | @larpniverse median 21 chars / @neyroblox23 median 69 and always hinged (§1.2) |
| 7 | Build the comment farm **into the story** — a chantable word, a name the viewer can insert, or one character left unexplained | Ask "which one would you pick?" or bolt a pinned question on | 11 titles carry a chant, 2 carry name-insertion; zero choice-questions found (§4) |
| 8 | Label parts **at the end of the caption** (`… except me. Part 2`) and **re-run the cold open** in part 2 | Number the first part (`Part 1`) and write a recap in part 2 | 8/8 part labels sit at the end; part 2 duplicates part 1's first 3 s frame for frame (§5) |

---

## UNCONFIRMED

- **"Which one would you pick" / comment-gated branching.** Searched: the 120-title corpus, the four comment
  panels, and `#inthistown` captions. Zero instances. This lane does not appear to use choice-bait; the
  farm is chant + theory instead. Not proof of absence — absence in the sample.
- **Pinned creator comments.** None of the four panels I opened showed one (TikTok marks pinned comments
  visually; the DOM text did not expose one). I did not log in, so a pinned comment may be present and simply
  not rendered for a logged-out session.
- **The exact TikTok feed truncation point.** Every public number disagrees (55 vs 100 characters) and none is
  primary. My 52/88 figures are a DOM measurement at one width (341 px, 14/18 px, two lines) on one device
  profile; a wider phone or a different font stack will move them.
- **Whether the voice starts before frame 1.** The RMS measurement shows no silent lead-in, but a pre-roll
  trimmed at encode would look identical. Would need a source project file.
- **View counts.** Read 2 Dec 2026 and moving hourly; the same video read 13.3 M in one pass and 15.2 M in a
  later one. Treat every figure as a snapshot, not a fact about the film.
- **`yt-dlp` truncates TikTok titles at ~70 characters in its `title` field.** Where a quote runs past 70
  characters it was taken from the rendered page, not the extractor.
- **The `#inthistown` sample is search-biased** (54/88 deictic sentences is a floor set by the query). Do not
  quote that share as a natural rate.

## Sources

Platform data (all read 2 Dec 2026): the 24 titles linked in §1.1 and §5, plus `@larpniverse`,
`@neyroblox23`, `@bellhollow.stories`, `@noobertrants`, `@elii.rbl`, `@redvelvix.yt`, `@wayne.blox`,
`@synelite1`, `@jexario`, `@talesbyyoshi`, `@larpinghalls`, `@dreamframexs` on TikTok; `Nupkill2`, `TeamDeam`,
`FriendBob`, `Kyee`, `Kenlay` on YouTube.

Second-hand: [vidtraffic, YouTube title truncation](https://vidtraffic.com/blog/youtube-title-character-limit) ·
[blipix, TikTok caption limits + API quote](https://blipix.pro/blog/tiktok-instagram-caption-limits) ·
[wordlycount, ~55-char fold](https://wordlycount.com/blog/tiktok-caption-character-limit) ·
[charactercounthub, ~100-char fold](https://charactercounthub.com/tiktok-caption-length/) ·
[ttsvibes / Metricool 2026 study](https://ttsvibes.com/statistics/tiktok-pinned-comment-engagement-impact/) ·
[Know Your Meme, Nov 2026 meme of the month (entry titled *Huss Huss Huss / In This Town Everybody Goes Out
Partying Except Me*)](https://knowyourmeme.com/editorials/poll/see-the-winner-of-november-2026s-meme-of-the-month) ·
[genzdecoded, dated snapshot of the wave's first copies](https://genzdecoded.com/blog/in-this-town/) ·
[husshussai, act-by-act breakdown of the 75 s original](https://husshussai.com/guides/huss-huss-huss-roblox-guide)
