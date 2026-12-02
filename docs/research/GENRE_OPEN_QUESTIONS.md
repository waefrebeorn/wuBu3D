# Genre open questions: sourced answers

Compiled 2026-12-02. Closes the gaps listed at the end of `GENRE_PRODUCTION.md` (§7 "Where the public record is thin", §8).

Method: `web_search` + `web_extract`; TikTok's Community Guidelines were read in a real browser because the page refuses scrapers; YouTube pages were read as raw page data where the player did not render. Every claim carries a URL. **CONFIRMED** = a primary platform document, a vendor's own published page, or a practitioner file that states the number. **UNCONFIRMED** = searched, not found; the searches are named so nobody repeats them blind. Nothing here is inferred from a screenshot.

---

## 1. Caption font — what these channels actually use

**Status: UNCONFIRMED for the named channels. CONFIRMED for the fonts the published pipelines in this lane ship, and for the numbers a one-word caption style uses.**

No channel in the lane publishes a caption font. I searched the font name against the genre in four combinations (`roblox story shorts caption font Komika Axis`, `... Bangers ...`, `huss huss huss caption font`, `"what font" roblox story videos captions reddit`) and got font-marketplace pages, a Roblox *game* font generator, and unrelated CapCut template index pages — no creator statement, no template that names its font, no channel page. That is the same negative the production pass reached, now with the search set written down.

What is sourced:

| face | what the source actually says | URL |
|---|---|---|
| **Komika Axis** | "Komika Axis, often featured in MrBeast and **Brainrot YT Shorts**" — a font-identification answer, not a creator | https://www.reddit.com/r/identifythisfont/comments/16w1kfp/any_ideas_on_what_this_font_could_be_named/ |
| **Komika Axis** | the MrBeast caption font, per a caption-tool vendor and a font-identification guide | https://www.videocaptions.ai/mrbeast-font · https://animatecaptions.com/blog/mrbeast-caption-font |
| **Poppins ExtraBold** | the actual caption font of a Roblox-story production kit (the @rblxanimates pipeline): `kit/assets/fonts/Poppins-ExtraBold.ttf … caption font … SIL Open Font License 1.1`, with **Bangers** alongside it as "display font" | https://raw.githubusercontent.com/Harishisonline/rblx-animates-skill/main/ASSET_LICENSES.md |
| **Bangers** | "Comic-book, slanted, capitals only — **gaming, comedy and reaction clips**"; recommended caption face for that register | https://www.clyper.io/guides/best-fonts-for-captions |
| **Anton** | "Tall and condensed — more words on a line, headlines, fast talkers"; 58% of Poppins' line width at the same cap height | https://www.clyper.io/guides/best-fonts-for-captions |
| **Fredoka + Montserrat** | the two fonts a competing free "In this town" engine ships, both SIL OFL | https://raw.githubusercontent.com/CocajolaOffical/town-story-engine/main/README.md |
| **Inter / Montserrat** | "the practical shortlist for spoken captions"; Anton and Bebas Neue only for "a few large words in a hook" | https://capcutguide.com/best-capcut-fonts/ |

Reading of that table: the *display* shortlist is Komika Axis / Bangers / Anton (they are the faces the MrBeast-derived brainrot look is built on, and Bangers is the one vendored by an actual Roblox-story kit); the *body* shortlist is Poppins ExtraBold / Montserrat. **Which one Gelo, DripDyl, Gneef, @larpniverse or @synelite1 use is not on the record.** Do not write "Bangers is what the channels use".

Licence note that matters for a renderer: Komika Axis is freeware from Apostrophic Labs — Font Squirrel reproduces the licence as usable "in any context without permission … except to produce material that is racist, criminal" (https://www.fontsquirrel.com/fonts/komika-axis), while DaFont's listing is tagged as a personal-use/commercial-split page (https://www.dafont.com/komika-axis.font). SIL OFL faces (Poppins, Bangers, Anton, Montserrat, Fredoka) carry no such ambiguity and are the safe default for a monetised channel.

---

## 2. TTS — the settings creators publish, and the dominant stock voice

**Status: CONFIRMED (settings and voice), with one UNCONFIRMED item: no published recipe in this lane uses a *turbo* model.**

**Voice: Adam.** Three independent sources, and the specification is now quoted rather than paraphrased:

- "For my voiceovers, I personally use ElevenLabs. I use the Adam voice" — Noobman, the genre's most-copied manual tutorial (https://www.youtube.com/watch?v=1fBeqIgT_Fk).
- The @rblxanimates kit: "narrator = ElevenLabs premade **"Adam - Dominant, Firm"** `pNInz6obpgDQGcFmaJgB`" (https://raw.githubusercontent.com/Harishisonline/rblx-animates-skill/main/skills/rblx-animates/references/VOICE_SPEC.md).
- An "In this town" video generator's own page, describing the hand method: "**ElevenLabs:** read the narration with the stock voice **Adam**, as creators say on Reddit" (https://www.makeviral.ai/tools/in-this-town-ai-video-generator).

**Published settings, two recipes — they differ by model, and both are in the same file.**

1. Calm deadpan "In this town" preset (`intown_v1`): **eleven_multilingual_v2, stability 0.55, similarity 0.75, style 0.0, speed 1.15, speaker boost on**, plain punctuation, no tags, takes ≤900 characters split per paragraph (VOICE_SPEC.md, above).
2. House narration v3 (current for every video in that kit): **eleven_v3, stability 0.0, style 0.35**, similarity 0.75, one request per paragraph, performed as written with inline `[emotion] [speaking quickly]` tags; no speed parameter because **"Speed is not available for the Eleven v3 model"** (VOICE_SPEC.md; ElevenLabs docs, below).

ElevenLabs' own documented starting point, for reference: "The most common setting is **stability around 50, similarity around 75, and keeping style at 0**" (https://elevenlabs.io/docs/eleven-creative/playground/text-to-speech). The UI speed range is 0.7–1.2 ("Extreme values may affect the quality"), and the current model line-up lists **Eleven v4 / v4 Turbo / v3 / v3 Conversational / Multilingual v2 / Flash v2.5**, with Multilingual v2 described as "Most stable on long-form generations" (same page).

So the premise in the brief is half right: `eleven_multilingual_v2` is a published, in-use choice for this lane. **`eleven_turbo_v2_5` is named in one internal-style recipe as "fast shorts cadence" (VOICE_SPEC.md, history section) but I found no creator post or vendor page in this genre that publishes turbo settings — UNCONFIRMED.**

The delivery target these settings serve, from the same file: 4.05–4.65 words/s after editing, ~0.18 s after a full stop, ≤3.5 pauses of 0.3–0.6 s per minute, pitch range ≥12 semitones (VOICE_SPEC.md). The competitor benchmark is lower: 3.7–4.2 words/s (COMPETITORS.md, cited in `GENRE_PRODUCTION.md` §3).

---

## 3. The bed — track, licence, and what to use instead

**Status: CONFIRMED (track identity and its commercial status). CONFIRMED (the licence consequence, from YouTube). UNCONFIRMED (a named royalty-free track that substitutes for it — only libraries are named by sources).**

**The track is real and it is "Numbers" by TEMPOREX.**

- Release data: "Numbers – Single", 16 May 2017, **℗ 2017 NBI**, 2:07, written by Joseph N. Flores (https://music.apple.com/us/song/numbers/1734345802 · https://www.shazam.com/song/1734345802/numbers). 165M+ Spotify streams (https://open.spotify.com/track/4GuZMzKXJSoWhwHUqRa0fm).
- Genre evidence: YouTube Content-ID music cards reading "Numbers / TEMPOREX" on four uploads including a 9.07M-view @GreenBroRants short; 17 of 18 viral story Shorts show "Original sound" because the bed is baked in (https://raw.githubusercontent.com/Harishisonline/rblx-animates-skill/main/skills/rblx-animates/references/MUSIC_PLAYBOOK.md).
- A second track in the same slot on the biggest "In this town" accounts: **saztt — "Pesadillas"** ("A looping beat about 8 to 12 dB under the voice: TEMPOREX "Numbers" or saztt "Pesadillas" on the big channels") (https://www.makeviral.ai/tools/in-this-town-ai-video-generator).

**Licence: there isn't one to use.** It is a commercial release on a label (NBI), not a Creative Commons or library track; the kit that documents it says so outright: "The channel's default bed is "Numbers" by TEMPOREX … **It is copyrighted, so it is not in this repository**" (https://github.com/Harishisonline/rblx-animates-skill). No public licence, no sync licence, no royalty-free release exists for it — nothing in the release metadata grants reuse, and I found no licensor page offering it.

**What that costs on a monetised channel, verbatim:** "Any Short that is over one minute in duration with an active copyright claim of any type, including manual claims, will be blocked globally on YouTube. The video will not be playable or recommended on YouTube, and will not be eligible for monetization." (https://support.google.com/youtube/answer/15424877). Under one minute it is not blocked, but a claim still routes the revenue to the rights holder. The same page gives the escape route: "You may also use royalty-free music from the YouTube Audio Library. **The royalty-free music won't receive a Content ID claim.**"

**What creators use when they cannot licence it** — the sources name routes, not tracks:

1. A different commercial song and the in-app picker (the playbook's "render without music, add the song natively" method) — same claim risk, different surface (MUSIC_PLAYBOOK.md §2).
2. **YouTube Audio Library** — royalty-free, no Content ID claim (YouTube Help, above).
3. **Pixabay music** or the YouTube Audio Library, for a dropped-in instrumental: "drop any instrumental in `audio/music.mp3` (free: YouTube Audio Library, pixabay.com/music)" (https://raw.githubusercontent.com/CocajolaOffical/town-story-engine/main/README.md).
4. **An original bed composed by the kit** — "otherwise the kit composes an original bed (`kit/tools/score.py`, numpy only, free to use)" (rblx-animates README).
5. Public-domain composition with a PD/CC0 *recording* (Chopin Nocturne Op. 9 No. 2 via Musopen) — the composition is free, the famous recording is not (MUSIC_PLAYBOOK.md §2).

If the channel needs the *sound* rather than the song, route 4 is the only one that is both free and claim-proof; nothing published says which royalty-free track actually reads as "Numbers" to a viewer. That specific substitution is **UNCONFIRMED** — I searched `royalty free beat similar to "Numbers" Temporex`, `"in this town" roblox royalty free music bed alternative`, and got sample-pack shops and Pixabay search pages, no named track in use.

---

## 4. Part 1 / Part 2 — does the cliffhanger actually raise retention?

**Status: CONFIRMED that the widely-repeated claim is repeated without data, and CONFIRMED that the one published dataset I could find points the other way. The claim itself is UNCONFIRMED.**

The claim, as the production pass found it: "Use cliffhangers and 'Part 1/Part 2' structures to encourage sequential viewing" (https://virlo.ai/agents/roblox-storytelling-cg2spb) — an assertion with no number attached.

Numbers, from an analytics vendor that publishes its own library counts:

- "videos posted as part of a series ("Part 1," "Day 12") reached **1.28 times** the views their account usually gets (**459 videos**). The typical video reached **2.26 times** (**51,125 videos**), so series posts landed about **43% lower**" (https://blossai.com/blog/part-2-series-content, 10 Sep 2026, updated 14 Nov 2026).
- Same dataset, the alternative that does work: "videos under 90 seconds that pointed viewers to another video reached **6.88 times** their usual views (584 videos), against **5.59 times** for videos that asked for nothing (35,459 videos), about **23% higher**" (same URL).
- And labelled chapters went with lower reach too: 1.12× usual views across 3,669 videos, "about 50% below the typical video" (same URL).

The pro-cliffhanger side, for completeness, is marketing copy with no method: "**67%** Return Rate — Viewers who watch Part 1 return for Part 2", "**4x** Follow Rate", "**+520%** Profile Visits", "**3-5** Optimal Parts" (https://tikomate.com/storytelling/series). No sample size, no date range, no platform export is shown on that page, so it cannot be used as evidence.

**What this means for the lane:** there is no published evidence that splitting a 60–180 s story into Part 1/Part 2 raises retention or subscriber conversion, and the only dataset with a stated n and denominator says series posts underperform a channel's normal video by ~43%. The defensible version of the tactic is the one the same dataset supports: keep every part **standalone**, and end by pointing at another complete video (+23%). If we split anyway, we are choosing a story device, not a growth lever, and should not book retention upside for it.

---

## 5. Platform policy, verbatim

### YouTube — "inauthentic content" (renamed 15 July 2025)

The rename notice, in full: "**July 15, 2025:** We're making a minor update to our "repetitious content" policy to better clarify this includes content that is repetitive or mass-produced. We are also renaming this policy from "repetitious content" to "**inauthentic content**." This type of content has always been ineligible for monetization under our existing policies…" (https://support.google.com/youtube/answer/1311392).

The operative definition: "Generic or repetitive content includes content that **looks like it's made with a template**, or that may feel repetitive to viewers after watching several videos in a row from the same channel."

The three prohibitions that describe a daily rule-of-the-town series, verbatim from the "not allowed to monetize" list on the same page:

> - "Videos where characters are put in the same situation over and over again with the same outcome (i.e., using a highly similar storyline template across multiple videos)"
> - "Image slideshows, **templated storylines**, or scrolling text with minimal or no narrative, commentary, or educational value"
> - "**AI-generated content made with generic or unoriginal templates** giving the impression of mass production without adding the creator's original, authentic insights or perspective"

And the carve-out that keeps a series alive, verbatim from the "allowed to monetize" list:

> - "Similar content, like **a series following a set of characters across episodes** or a channel that does product reviews, but **in which each video has a distinct storyline, focus, or concept**"

**What it means for a fully synthetic, templated series.** The policy does not ban AI, animation, or series. It bans *interchangeability*. A daily "In this town" upload where the only variable is the rule, delivered in the same 7-beat shape with the same narrator and the same bed, is the literal example in the second and third bullets. The pass condition is the carve-out: recurring cast and format, but a *distinct storyline* per video — different premise, different escalation, different ending mechanism — plus enough human-authored specificity that a reviewer cannot swap two episodes. Mass-produced is the trigger word, and cadence plus sameness is how a reviewer establishes it.

### TikTok — "unoriginal content"

Read in-browser from the live guidelines (released 25 August 2026, effective 24 September 2026; the page redirects to `tiktok.com/safety/en/policies-and-engagement/integrity-authenticity`).

Operative sentence, verbatim, under "Unoriginal Content and Intellectual Property Rights":

> "Content is also ineligible for the FYF if it includes **unoriginal or reused material without anything new**."

And the scope of the whole section, verbatim: "You should only post content you created or have the right to share."

Creator Rewards, the money rule, as quoted from TikTok's own support pages: content must be "filmed, designed, and produced entirely by yourself", and originality is one of four core metrics (https://ripclip.org/tiktok-unoriginal-content, citing https://www.tiktok.com/support/faq_detail?id=7581821550694013452 and https://newsroom.tiktok.com/introducing-the-new-creator-rewards-program).

**What it means for a fully synthetic, templated series.** The test is "anything new", and TikTok's examples of failure are re-uploads, watermarks from other apps, and minimally edited clips — not synthetic originals. A fully generated episode is *not* unoriginal in TikTok's sense as long as it is not a repost of someone else's material; the risk bites when the same file or a near-identical cut is posted repeatedly, or when the template is so fixed that the videos are duplicates of each other. Two practical consequences: never post a file carrying another app's watermark, and vary the episode enough that "reused material" cannot be argued. Note the asymmetry with YouTube: YouTube's rule explicitly targets *templated* series; TikTok's targets *reused* material. Same word "original", different test.

---

## 6. Moon Animator 2 — version, price, role

**Status: CONFIRMED.**

From the Creator Store listing (read 2026-12-02):

- Publisher **@xsixx**, asset **4725618216**, type Plugin, created 23 Feb 2020, **updated 29 Nov 2026**.
- **Price: $19.99**, shown with "✨ On sale for 33% off!" — so $19.99 is the discounted price at the time of reading, not necessarily list.
- **Version: V36000** — the description carries the build string `!V36000`, which is also how third-party mirrors label the current build ("Moon Animator 2 (v36000 latest)").
- 93% approval from ~30K votes, 1,956 reviews.

URLs: https://create.roblox.com/store/asset/4725618216/Moon-Animator-2 (canonical: `.../Moon-Animator-2-sale`).

Role in this pipeline: "Many Roblox story creators use Moon Animator 2, a Studio plugin by xsixx… Creators pick it because it can **animate several rigs, parts and the camera in one timeline**, which is handy for cutscene style shots" (https://www.bloxdevguides.com/guides/viral-roblox-animations/). It is the authoring tool, not a renderer: the shot is played back in Studio and screen-recorded (OBS at 1080×1920), then cut. It replaces Roblox's built-in Animation Editor for anything with more than one character or a moving camera — which is every story beat in this lane.

Caveat worth keeping: a guide that checked the listing on 5 Sep 2026 saw the same $19.99 and an "August 19, 2026 update" (https://www.tripo3d.ai/blog/moon-animator-roblox), so the price has been stable for months while the build has moved on. Buy from the listing only; the "$3" and "[CRACKED]" copies in search results are mirrors, not the product.

---

## 7. AI disclosure — what the platforms require, and whether the channels do it

**Status: CONFIRMED for both platforms' requirements and exact control names. UNCONFIRMED whether any named channel has the toggle on.**

### YouTube

Requirement, verbatim: "**We require creators to disclose AI-generated or -altered content that seems realistic.** Creators can make this disclosure during the upload process." The four triggers: makes a real person appear to say or do something they didn't; alters footage of a real event or place; "Generates a realistic scene that didn't actually occur"; "Creates music that's the main focus of the video" (https://support.google.com/youtube/answer/14328491).

Exact control, verbatim: "To disclose content that is AI-generated or meaningfully AI-altered, the **'AI use' setting** is available to creators using YouTube Studio… In the **Attributes** section, under **"AI use,"** select **Yes** if your content meets the disclosure requirements or **No** if not." The label then appears as "AI generated or altered"; for non-photorealistic or animated content it sits "in the expanded description", for photorealistic or music content it can also appear on the player. There is also an "**AI disclosure survey**" in Attributes used to correct a wrong automatic label.

The exemption that covers this lane, verbatim, from the "don't have to disclose" list: "Not realistic — … **Using an AI-generated or altered animation of a missile in a fully animated video**". Also exempt: "Caption creation", "Cloning one's own voice to create voice overs or dubs".

**So:** a fully animated, blocky, non-photorealistic Roblox-style series is in the exempt bucket. Disclosure becomes mandatory the moment a shot could pass for real footage, or when an AI-generated track is the main focus of the video.

### TikTok

Requirement, verbatim from the live guidelines: "we require creators to label **AI-generated or significantly edited content that shows realistic-looking scenes or people**. Unlabeled content may be removed, restricted, or labeled by our team, depending on the harm it could cause."

Exact control: on a video, **Add post → Next → More options (…) → "AI-generated content"** setting; the label then reads "**creator labeled as AI-generated**". TikTok can also apply its own "AI-generated" label from C2PA Content Credentials or its own effects, and that one cannot be removed (https://www.tiktok.com/support/faq_detail?id=7636670084747893268, as read and quoted by https://scenemixer.com/guides/how-to-label-ai-content-on-tiktok/; the TikTok page itself is JS-only and would not render for direct extraction). TikTok's examples put "Using artistic styles, like anime" and "Using generic text-to-speech (TTS) narration, when the TTS isn't a recognizable voice of a known individual" on the **no label needed** side, and "AI-generated audio mimics the voice of a real person" on the label side (https://getcartsignal.com/tiktok-ai-generated-content-rules, quoting the same guidelines).

**So:** the same conclusion as YouTube, by a different route — cartoon/anime-style synthetic video with a stock TTS voice does not trigger TikTok's label; a photoreal shot or a cloned real voice does. One difference the sources flag: TikTok gives no exemption for cloning *your own* voice where YouTube does.

### Do the channels disclose?

I checked the descriptions of three Gelo Stories uploads — "In This Town, Every House Has Its Own Rule!!!", "In This Town, If They Hear You... You Die", "In This Town, Everyone Is a Monster… Except Me" — via page data. All three carry the same keyword-only description ("roblox animation, roblox story, roblox shorts…"), with **no AI disclosure, no music credit, and no tool credit** (https://www.youtube.com/watch?v=wT7BC3Z6q1I · https://www.youtube.com/watch?v=4VbBsu89w0k · https://www.youtube.com/watch?v=qDs5QGB1ja0). TikTok video pages returned an empty document to the browser, so no equivalent check was possible there.

That is *absence of a statement*, not proof the Studio toggle is off: YouTube's non-photorealistic label is platform-rendered into the expanded description and does not appear in page data. **Whether any channel has "AI use" set to Yes, or TikTok's "AI-generated content" on, is UNCONFIRMED.** On the platforms' own text it is also not required for this look, which is the more useful finding: the lane's silence is consistent with the rule, not evidence of evasion.

---

# Actionable settings sheet

One page. Every number below is either a platform rule, a vendor's published figure, or a published pipeline's setting — the source is in the right column. Copy the left column.

## Picture

| setting | value | source |
|---|---|---|
| resolution | **720 × 1280** (9:16); genre standard is 1080 × 1920 — render 1080 × 1920 and downscale if quality allows | `GENRE_PRODUCTION.md` §2 (Noobman, in-this-town kit) |
| frame rate | **30 fps** | project spec; kit ships 60 fps (https://in-this-town.netlify.app/) |
| duration | **60–180 s** | project spec; YouTube Shorts cap 3 min (https://support.google.com/youtube/answer/15424877) |
| mean shot length | **1.15–1.30 s** | g russ 1.15 s (https://www.youtube.com/watch?v=ZMUP7EqbRgc); makeviral 1.3 s (https://www.makeviral.ai/tools/in-this-town-ai-video-generator) |
| cuts per 30 s | **17–30** | `GENRE_PRODUCTION.md` §3 table |
| first word on screen | **≤ 0.2 s** | INTOWN_FORMAT.md (cited in `GENRE_PRODUCTION.md` §3) |

## Captions

| setting | value | source |
|---|---|---|
| face | **Poppins ExtraBold** (SIL OFL); **Bangers** for display/hook words | https://raw.githubusercontent.com/Harishisonline/rblx-animates-skill/main/ASSET_LICENSES.md |
| case | **ALL CAPS**, one word at a time | https://www.clyper.io/guides/best-fonts-for-captions |
| cap height | **67 px** at 720 wide (scaled from 101 px at 1080) | Clyper "One word" style, https://www.clyper.io/guides/best-fonts-for-captions |
| outline | **8 px black** (scaled from 12 px at 1080) | same |
| position | **68% down the frame** = y ≈ 870 px of 1280; huss format uses mid-screen | same; https://www.makeviral.ai/tools/in-this-town-ai-video-generator |
| words on screen | **1** | same sources |

## Voice

| setting | value | source |
|---|---|---|
| engine | ElevenLabs, premade **Adam — "Adam - Dominant, Firm"**, id `pNInz6obpgDQGcFmaJgB` | https://raw.githubusercontent.com/Harishisonline/rblx-animates-skill/main/skills/rblx-animates/references/VOICE_SPEC.md |
| model | **eleven_multilingual_v2** | same |
| stability | **0.55** | same (`intown_v1`) |
| similarity | **0.75** | same |
| style | **0.0** | same |
| speed | **1.15** | same (UI max 1.2) |
| speaker boost | **ON** | same |
| alternative model | eleven_v3, stability 0.0, style 0.35, no speed param | same (house v3) |
| delivered pace | **4.05–4.65 words/s** (~243–279 wpm) | VIRAL_V6.md (cited in `GENRE_PRODUCTION.md` §3) |
| gap after full stop | **~0.18 s** | same |

## Mix

| setting | value | source |
|---|---|---|
| master | **−14 LUFS integrated**, true peak **≤ −1 dBTP** | AUDIO.md, https://raw.githubusercontent.com/Harishisonline/rblx-animates-skill/main/skills/rblx-animates/references/AUDIO.md |
| bed in master | **−19 LUFS** (stem ≈ −15 LUFS), **~3.4 LU under voice** | same |
| bed duck under speech | **3–7 dB** | same |
| duck envelope | **30 ms out / 250 ms in** on holds | same |
| boom | **+9 dB over the voice**, 5–10 per short, one per punchline | g russ, https://www.youtube.com/watch?v=ZMUP7EqbRgc |
| boom offset | peak on the cue frame; cue on the last word of the line; **±40 ms** QA tolerance | AUDIO.md (peak alignment, `audio_qa.py` gate) |
| other SFX | **−7 dB under the voice** | g russ |
| voice stem peak | **−1.5 dBFS** | AUDIO.md |

## Policy checklist before upload

| item | setting | source |
|---|---|---|
| YouTube "AI use" | **No** for fully animated non-realistic content; **Yes** if any shot could pass as real or AI music is the focus | https://support.google.com/youtube/answer/14328491 |
| TikTok label | **off** for cartoon-style + stock TTS; **on** ("More options → AI-generated content") if photoreal or cloned real voice | https://www.tiktok.com/safety/en/policies-and-engagement/integrity-authenticity |
| music | no commercial bed in any Short >60 s — global block | https://support.google.com/youtube/answer/15424877 |
| series shape | recurring cast allowed; **distinct storyline per video** required | https://support.google.com/youtube/answer/1311392 |
