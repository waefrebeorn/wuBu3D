# The research index — read this before writing another script

Four passes, all measured or sourced, none of them vibes. The pads were hopped rather than assumed: three
references you sent, then outward to nine accounts in the same lane, then back here to audit what we were
doing. Raw documents sit beside this file.

| document | what it settles |
|---|---|
| `AUDIO_RULES.md` | the three audio grammars, measured twice; the talker's verbatim 9-line script |
| `AUDIO_FINGERPRINTS.md` | pitch, brightness, rate, silence and what each film actually says |
| `GENRE_PRODUCTION.md` | how the lane is made, with a URL per claim, and ten things we do not do |
| `PACKAGING.md` | the title, the cover frame, the first 1.5 s, the comment farm — 120 titles classified, frame 0 measured on 8 films |
| `PAD_RING.md` | nine accounts, what the ring agrees on, and which pads to study next |
| `DEVILS_ADVOCATE.md` | what our gates can and cannot see, and the effort we spent on the wrong things |
| `VISION_QA.md` | model-based frame QA that runs on 4 CPU cores: what a caption/frame mismatch costs to detect, and the five cheapest checks |
| `TODO.md` | the queue this index feeds |

## The genre, in five sentences

The first spoken line is **a rule with a cost** — six words, a prohibition, and a physical price (rust,
disappear, be taken). The narrator is **a deadpan first-person child in past tense** who reports and never
winks, and that voice is the only through-line between episodes. There are **three beats**, and the third is
**public vindication**: a crowd that laughed gets silenced. On screen there is **one word at a time, burned
into the scene itself** — tiny over an aerial, chest-high in a close-up, scaling with depth — never a
subtitle. And the picture is cut hard every 1.5–1.8 s on the word, mostly low angle with a push, with an
insert on every story-critical object.

## Two formats that must not be averaged

- **The talker** (your loft): 9 lines, 4–7 words each, 170 wpm, **1.5–2.1 s of digital silence between
  lines**, 153 Hz dry male, 7 kHz rolloff, no music bed, and full sentences on screen with the spoken word
  highlighted. Silence carries it and it ends on the turn, not after it.
- **The story** (the ring): wall-to-wall bed at about −19 LUFS, no silent frames at all, 1.6 s cuts, and
  single words inside the geometry of the shot.

Our films were built as the talker's staging performed at the story's cadence with neither's captions, which
is why they read as neither. **Pick one before the first word is written** — that is rule one in
`AUDIO_RULES.md` and it is the whole reason this index exists.

## The ten things we do not do (from GENRE_PRODUCTION.md)

Per-word karaoke · a music bed at all · a bed with an identity · part 1/part 2 · a cadence that reaches a
second audience · face swaps on the cut · low-angle floor-lens push · an insert on every object · character
voices inside the narration · a loudness hierarchy where a boom can win by 9 dB.

## What the audit says about us (from DEVILS_ADVOCATE.md)

The gates assert pixel statistics, subject identity and framing bands. They cannot see a blue void with a
pavement texture, a caption across a chest, or a film with no silence in it — all three of which shipped past
a green suite. The corpus confirms it: most DONE entries are colour, lighting and gates, and almost none are
story. That distribution is the defect behind every other one.

## What happens next, in order

1. Rewrite `film4`'s narration to the loft's grammar: nine lines, 4–7 words, written silences, the turn last.
2. Add per-word caption timing — the karaoke highlight, which is the talker's entire signature.
3. Build the story format as its own film: rule-with-a-cost, three beats, one word inside the scene.
4. Give a film a bed with an identity and put a boom 9 dB over the voice.
5. Stop making standalone films: make part one of two.

## Added since the first index

| document | what it settles |
|---|---|
| `SCRIPT_SWIPE.md` | 37 sourced opening lines and payoffs, classified: prohibition-with-a-cost 8, body anomaly 7, countable rule 6, transactional 6, permission-with-a-catch 5, curse-with-a-loophole 5; payoffs are 23 stated consequences, 6 unresolved images, 5 narrator admissions, 3 addressed to the audience |
| `STORY_GEN.md` | how to generate and grade to the grammar: constrained decoding with effect sizes, where critic loops help and where self-correction measurably hurts, beat sheets as percentages, the pause-before-punchline result (1.37 s vs 1.01 s over 828 sets), and a 13-rule deterministic checker that also proves 9–11 lines cannot fill 60 s |
| `ENCODING.md` | upload specs with sources, the CRF-18 libx264 line, and the measured truth: 12.5 MB for 30.5 s at 1080x1920 (24.6 MB per finished minute), 3.1 MB at native 540x960 |
| `GENRE_OPEN_QUESTIONS.md` | ElevenLabs Adam (pNInz6obpgDQGcFmaJgB), stability 0.55 / similarity 0.75 / style 0 / speed 1.15; the bed is TEMPOREX "Numbers" and is copyrighted with no licensor, so we compose; Poppins ExtraBold 101 px with a 12 px outline at 1080 wide, 68% down; master -14 LUFS, boom +9 dB |
| `PACKAGING.md` (in flight) | titles, cover frame, first 1.5 s, comment bait, series labelling |
| `ROBLOX_LOOK.md` | how the reference Roblox rooms are lit and dressed, as settable values: interior/night Lighting tables, Atmosphere and post values, PBR roughness by surface, why wet streets are not reflections, lamp-halo layers, 18-props-per-room counts, and the ten changes for our rasteriser ordered by look-per-line |

## The film as it now stands (film4, the door story)

9 lines / 57 words at 2.89 words a second (reference 2.83), opening on a rule with a cost, seven written gaps
measuring 0.90-2.12 s of true silence with the longest before the reveal, one word on screen at a time taken
from the transcript's own word times, three door inserts on a door built for the story, 33.4 s at -19.0 dB.

**Open defect, named:** at frame 600 shot 10 composes the actor off-centre with a shoulder clipped. Four
experiments on the builder side changed nothing (look point, actor mark, re-authored portrait cameras) or made
it worse (rotating the camera nudge about the actor instead of the look point) -- so the composition is decided
in the renderer's staging path (`toon.c` / `toon_lens.h` `toon_shot_cam`), not in the builder. Read those two
functions next, not `film4_build.py`.

## Harvested source data (link history, read not skimmed)

- `links_all.tsv` — every URL sent across every session (2,442 instances, 1,318 unique), with hit count and session count.
- `tweets_captured.tsv` — 128 X post bodies (author, id, full text) from `yt-dlp --dump-json`; text only, no media.
- `web_links_titles.tsv` — 787 fetched non-X URLs with `<title>` and meta description (491 readable).
- `TWITTER_DIGEST.md` / `LINKS_DIGEST.md` — the same material grouped by theme, with sources named.
- `raw_thread_links.txt`, `raw_blender_claude_article.txt` — verbatim captures, so a later agent reads the source rather than a summary of it.
- `SCENE_PLAN.md`, `DIRECTING_ORDER.md`, `BLENDER_PIPELINE_RULES.md`, `REFERENCE_MONTAGE.md` — what the links taught, per link.

Credential-bearing URLs are stripped from every published file.
