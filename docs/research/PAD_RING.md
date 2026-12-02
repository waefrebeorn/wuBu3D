# PAD RING — nine neighbours of the vertical Roblox-story lane

Hopped 2 Dec 2026 from the three home pads (`@waefrebeorn`, `@_robloxstories`, `@justblox12`).
Every pad below has a URL that loaded and a number that was read off a page, not remembered.

**How the numbers were made.** Follower counts read off the live profile page on 2 Dec 2026.
Length ranges from the last 25 uploads of each account (`yt-dlp --flat-playlist`).
Cadence from the actual video file: `ffmpeg` scene-detect at threshold 0.3, cuts counted, median
gap between cuts. Scene-detect misses a cut when two shots share a background, so **treat every
cut rate as a floor, not an exact count.** All nine measured files are 720x1280.

## The ring at a glance

| pad | platform | followers | episodes | cuts/min | median shot | caption unit |
|---|---|---|---|---|---|---|
| `@larpniverse` | TikTok | 910.2K | 6–137 s (med 75) | 20.7 | 1.60 s | one word, in-world |
| `@jexario` | TikTok | 261.6K | 65–159 s (med 130) | 25.4 | 2.23 s | one word, lowercase |
| `@neyroblox23` | TikTok | 80.2K | 64–96 s (med 79) | 30.9 | 1.68 s | one word, in-world |
| `@bellhollow.stories` | TikTok | 62.4K | **173–177 s, every time** | 40.7 | 1.37 s | 1–2 words, CAPS |
| `@thedrizzleshow` | TikTok | 49.8K | 61–157 s (med 110) | 38.2 | 1.48 s | one word, lowercase |
| `@stickpipexplains` | TikTok | 48.9K | 63–136 s (med 102) | 22.0 | 1.97 s | one word, CAPS |
| `@nr1chad` | TikTok | 28.8K | 63–147 s (med 100) | 33.0 | 1.50 s | word + onomatopoeia |
| `@blockotown` | YouTube | 217K subs | ~151 s | 45.8 | 1.37 s | one word, lowercase |
| `@plot.rush88` | TikTok | 11K | 34–287 s (med 110) | 36.6 | 1.05 s | one word, lowercase |

Read the table down the cut column: **nine accounts, all between 20 and 46 cuts per minute, median
shot 1.0–2.2 s.** Nobody in the lane edits slower than that, and nobody edits at 8 s either. This
is the tightest agreement in the whole ring.

---

## 1. `@larpniverse` — TikTok — https://www.tiktok.com/@larpniverse

- **Scale:** 910.2K followers, 31.5M likes. The breakout account of the wave.
- **Length:** 6–137 s over the last 24 uploads, median 75 s. Short teasers (6 s, 16 s) sit between
  full episodes, and both still pull millions of views.
- **Cadence:** 26 cuts in 75.3 s, ~21 cuts/min, median shot 1.6 s — but sampled frame by frame the
  rhythm is lurchy: three cuts inside two seconds, then a wide held for 2–3 s. It cuts *fast at the hook and
  slow at the payoff*, the reverse of what a trailer does.
- **Caption:** one word at a time, white bold lowercase, and the word **scales with the shot** — in
  an aerial street shot it appears as a thumbnail-sized `single` / `party` / `somewhere` lying on
  the road; in a close-up `except` fills the chest. Emphasis goes ALL-CAPS and thicker: `HUSS!`.
  Sampled at 0.6 s intervals, words changed on roughly every other frame — about one word per
  0.5–1.2 s, never a sentence, never a bottom-bar subtitle.
- **THE ONE THING:** the sound is the franchise. `huss huss huss` (the panting) is spoken *by the
  narrator* as a rhythmic hook, and the account's titles are mostly hashtags and fragments
  ("1347 Part 1", "Vamp takes credit", "Everyone is born with an item") — the story does not need
  a title, because the audio identifies it. Second signature: the giant avatar standing over a
  miniature town, wearing a shirt printed `in this town! (why do we live?)` — the genre jokes about
  itself inside the frame.

## 2. `@bellhollow.stories` — TikTok — https://www.tiktok.com/@bellhollow.stories

- **Scale:** 62.4K followers, 5.3M likes. Small account, 10.9M views on the episode measured.
- **Length:** 25 of the last 25 uploads are 173–177 s. **A fixed three-minute episode, every time.**
- **Cadence:** 118 cuts in 174.0 s, ~41 cuts/min, median shot 1.37 s. Densest of the TikTok pads.
- **Caption:** 1–2 words, UPPERCASE, sitting at chest height beside the speaker: `FIRST`,
  `SAID MOONPIE`, `THE CLOSET`. Still not subtitles — the full sentence lives only in the voice.
- **THE ONE THING:** a **named recurring world with a cast.** Titles run "A second red sun appeared
  over Bell Hollow this morning", "the man in the long coat can't open a window", "the clock grows a
  new wooden man for each person taken" — same town, same monsters, new rule each episode. The
  measured episode is `The Word, Part 1`, narrated in first person by an 11-year-old ("I'm Theo.
  I'm 11. Our family word is moonpie"), and it ends mid-cliffhanger with the thing at the door
  copying his mother's voice. It is the only pad in the ring that reads like a **season**, not a
  string of gags.

## 3. `@jexario` — TikTok — https://www.tiktok.com/@jexario

- **Scale:** 261.6K followers, 9.7M likes.
- **Length:** 65–159 s, median 130 s — the longest median in the ring.
- **Cadence:** 50 cuts in 118.3 s, ~25 cuts/min, median shot 2.23 s. The slowest cutter here; shots
  breathe, and the camera does the work with slow push-ins rather than cuts.
- **Caption:** one lowercase word per shot, mid-frame, yellow-bottomed: `people`, `inspecting`,
  `island`.
- **THE ONE THING:** **the funnel.** Every single caption ends `Learn how to make these:
  blockframeacademy.com` — the story is the advert for a course. And the rule is always a *body
  transformation* (neck grows when you say no, nose grows when you fall in love, footprints glow,
  humans and animals switch roles at night), which is the cheapest possible thing to draw with
  primitives: one rig, one parameter, animated.

## 4. `@neyroblox23` — TikTok — https://www.tiktok.com/@neyroblox23

- **Scale:** 80.2K followers, 6M likes. Bio: "Hi, I'm Neyro I make Roblox animations for…"
- **Length:** 64–96 s, median 79 s — a short, uniform episode.
- **Cadence:** 33 cuts in 64.5 s, ~31 cuts/min, median shot 1.68 s.
- **Caption:** one word at a time, in-world, same school as larpniverse.
- **THE ONE THING:** **the countable rule.** "every time someone says your name, you get $1" (13.3M
  views), "every time someone gets your name wrong, you get $1" (2.1M), "every time you fart, you
  get $1". A rule with a *ledger* in it — the viewer can do the arithmetic while watching, which is
  a retention machine no other pad here has. The measured episode (`you're not allowed to clap`)
  ends on an unopened door: open loop, no resolution, next part implied.

## 5. `@blockotown` — YouTube — https://www.youtube.com/@blockotown

- **Scale:** 217K subscribers; recent Shorts median 6.75M views (`Heads Up` 12M, `Trade Day` 8.1M).
- **Length:** ~2:31 on the Short measured; every upload in the same 2.5-minute pocket.
- **Cadence:** 115 cuts in 150.8 s, ~46 cuts/min, median shot 1.37 s — **the fastest cutter in the
  ring, and the only one at 60 fps.**
- **Caption:** one lowercase word, in-world (`75`, `time`, `pulled`), same grammar as the TikTok pads.
- **THE ONE THING:** **titles are objects, not rules.** `Early Bird`, `Dibs`, `Heads Up`,
  `Slowpokes`, `Too Cool`, `Trade Day` — two-word nouns with an emoji, and the "in this town" rule
  is held back for the first spoken line. Every other pad puts the rule in the title and spends the
  episode proving it; Blocko names the *thing* and lets the rule be the reveal. It is also
  the only pad in the ring whose numbers come from YouTube rather than TikTok, so its 6.75M median
  is a distribution fact, not a TikTok one.

## 6. `@thedrizzleshow` — TikTok — https://www.tiktok.com/@thedrizzleshow

- **Scale:** 49.8K followers, 3.5M likes; 13.4M views on the measured episode.
- **Length:** 61–157 s, median 110 s.
- **Cadence:** 58 cuts in 91.1 s, ~38 cuts/min, median shot 1.48 s, tight object close-ups (a burger
  fills half the frame at the 50% mark).
- **Caption:** one lowercase word at a time: `Once`, `on`, `the` — the narration broken into single
  words spread across cuts, so the caption sequence reads as a slowed sentence.
- **THE ONE THING:** **the POV remix.** It is a direct parody of larpniverse's party story — same
  opening line, same town — but the payoff is failure: he trains to wrap burgers, gets asked "can you
  cook a burger?", and does not get the job. Then the same account re-shoots the same joke from
  other seats: "(the neighbor's POV)", "(the cameraman's POV)", "(the burger guy)", "Including me".
  One set, one joke, N characters — the cheapest content engine in the ring, and the only pad that
  trades on *being* derivative.

## 7. `@stickpipexplains` — TikTok — https://www.tiktok.com/@stickpipexplains

- **Scale:** 48.9K followers, 1.5M likes. Display name "Dale's Tales".
- **Length:** 63–136 s, median 102 s. Numbered parts run to PART 6 and a FINALE.
- **Cadence:** 24 cuts in 65.6 s, ~22 cuts/min, median shot 1.97 s — second slowest.
- **Caption:** one word, CAPS, sometimes a timecode instead of a word (`6:58` sits where a caption
  would): `HER`, `THE`.
- **THE ONE THING:** **the audience votes on the next beat.** The measured episode ends with the
  narrator addressing the viewer directly: "do I take his path and find out where he comes from, or
  go back and eat the breakfast… One or two, whatever most of you pick. That's what I'll do before
  they come looking." Titles carry the mechanic: "Everyone bullies me, you pick my glow up! (PART 4)
  Vote and follow for…". Nobody else in the ring hands the plot to the comments.

## 8. `@nr1chad` — TikTok — https://www.tiktok.com/@nr1chad

- **Scale:** 28.8K followers, 1.8M likes. Display name "blockman".
- **Length:** 63–147 s, median 100 s.
- **Cadence:** 38 cuts in 69.0 s, ~33 cuts/min, median shot 1.50 s.
- **Caption:** one word, plus **onomatopoeia as a caption**: `HUSS!` in big orange over a soccer
  field, `kick`, `dark`.
- **THE ONE THING:** **the sound is borrowed, not owned.** The measured episode reuses larpniverse's
  huss-panting and its exact three-beat structure ("everybody plays video games all night except
  me… then came the biggest game of the year"), and it is also the ring's cautionary tale: 5.3M
  views on that episode, while the twenty uploads after it sit between 1.4K and 11.8K. A pad that copied
  the format without the audio or the world.

## 9. `@plot.rush88` — TikTok — https://www.tiktok.com/@plot.rush88

- **Scale:** 11K followers, 564K likes.
- **Length:** 34–287 s, median 110 s. **The only pad that goes past 3 minutes** (4:47 on "all of us
  walk backwards").
- **Cadence:** 88 cuts in 144.1 s, ~37 cuts/min, median shot 1.05 s — the shortest median shot of
  the eight measured, i.e. it cuts like a montage but runs long.
- **Caption:** one lowercase word in-world: `kids`, `behind`, `for`. Red "Plot Rush" watermark
  bottom-left on every frame.
- **THE ONE THING:** **the setting carries the horror, not the rule.** The measured episode is titled
  "In this town nobody goes home" but the body is about a school where recess never ended in 1986 —
  title and premise don't match, and the video still did 7.2M. Its real signature is duration: it
  holds a mood for four minutes in a lane where everyone else is done in 90 seconds.

---

## Hops that led nowhere

Searched and did not find, in the order the hops failed:

- **X as a map.** All three home pads have X accounts in the low thousands — `@justblox12` 3,719,
  `@_robloxstories` 3,361, `@waefrebeorn` 702 — and two of the three bios are a token contract
  address (`CA: …`). `@larpniverse`'s X account has 512 followers against 910.2K on TikTok. X
  profiles also return only one post each through the public reader, so **no cross-platform
  follower picture exists** for this lane. The audience is on TikTok; X is a shopfront.
- **`plate`, `BroR`, `Gef`, `Emori Films`** — four names that a reddit thread (r/youtube, "How do
  they make the in this town videos") gives as the *animators* behind these formats. Reddit is
  blocked for this reader ("Website Not Supported"), and YouTube search for "plate roblox animation"
  returns Baseplate *compilations*, not a channel. **Unverified, so not on the ring** — but this is
  the most promising hop left: the people who actually rig and render, as opposed to the people who
  front the accounts.
- **`@aseefa.bhutto553`** — 5M views on a "giant hand takes the nicest house" episode, but 14.5K
  followers, bio "Pakistan Zindabad", no animation in the bio. Reads as a personal account riding
  the sound, not an author. Dropped.
- **`@londonhailey7`** — 4.6M views, 15.3K followers, no bio, one visible breakout. Could not
  confirm authorship or a second format. Dropped.
- **`@mearsho`** — 1.35M views on a 12-second clip that is *an edit about* the genre ("This edit is
  referring to a popular series where creators make a Roblox-type video"), not a story. It is the
  ring's commentary layer, not a pad in the lane.
- **The making-of.** Every "how to make these" source found is third-party: course funnels
  (blockframeacademy), AI generators (StoryToonAI, MakeViral, oVideo), and tutorial channels
  promising "Claude makes these in one prompt" — while the community thread asking how it's actually
  done goes unanswered. **No creator in the ring has published their pipeline.** What is known is
  only what the files show: 720x1280, 30 fps (60 for Blocko), 1–2 s shots, 3D text in world space.
- **No dated history.** TikTok profiles expose no growth curve and no first-post date for the wave;
  the earliest hard date found anywhere is larpniverse's 13 Nov 2026 upload.

## What the ring agrees on

Nine accounts, nine owners, one grammar. These are the genre's rules, not one creator's taste:

1. **The first spoken line is a rule, and it is a rule with a cost.** "In this town, everybody goes
   out partying except me." "In this town, you're not allowed to clap your hands." "In this world if
   you touch water you rust." The frame is six words, the second clause is a prohibition, and the
   cost is physical (rust, disappear, freeze, be taken).
2. **A deadpan first-person child narrator, past tense, no wink.** "I'm Theo. I'm 11." "I'm the
   deepest sleeper in town." Nobody in the ring performs the joke; the narrator reports it. The
   voice is the only through-line between episodes, and it is the same voice in register across all
   nine — a flat, slightly bored kid recounting something that already happened.
3. **Three beats, and the third beat is public vindication.** Rule → the narrator's discipline or
   loophole → a crowd that laughed is silenced. larpniverse scores 50 points in front of the town;
   Blocko's sister wakes him at 12:00 and the rain stops; Drizzle's version deliberately *fails* the
   third beat, which only works because the other eight keep it.
4. **One word on screen at a time, never a subtitle.** Every pad burns in a single word (two at
   most) and it sits **inside the scene**, scaling with depth — tiny over an aerial, chest-high in a
   close-up. Case varies (lowercase for larpniverse / jexario / blockotown, CAPS for bellhollow /
   stickpipe). Full sentences exist only in the audio. This is the single biggest difference from a
   normal talking-head short, and it means the caption layer is *scene geometry*, not a text overlay.
5. **Twenty to forty-six cuts per minute, median shot 1.0–2.2 s.** Measured on all nine downloaded
   files, no exceptions. A beat is not an angle on the lead — it is the object the line is about.
6. **720x1280, 9:16, 30 fps** (60 on Blocko). Not one pad in the ring ships at another aspect.
7. **60–180 seconds is the episode, with outliers only at the edges.** Medians cluster 75–130 s;
   the fixed-3-minute pad (bellhollow, 173–177 s on 25 of 25 uploads) is the most disciplined, and
   the 4:47 pad (plot.rush88) is the exception that proves the ceiling.
8. **The episode ends before the resolution.** A door unopened, a question asked, a choice handed to
   the comments, "(Part 2)" in the caption. The next part is the product; nothing in the ring ends
   clean except the parodies, which end on a refusal.
9. **The world is a stock suburb or a stock school with one absurd addition.** Same house kit, same
   street kit, flat lighting, one giant object (a floating avatar, a hippo's mouth, a wall in the
   sky). Budget goes into the *one* strange thing, not into the set.
10. **The panting is the shared audio signature.** `huss huss huss` recurs spoken in larpniverse,
    nr1chad, thedrizzleshow and neyroblox23 — four accounts, one sound, functioning as a genre
    watermark the way a laugh track once did.

## Pads we should study next

Ranked for a pipeline that draws blocky characters at 540x960:

1. **`@bellhollow.stories`** — the only pad with a fixed episode length (174 s) and a named recurring
   cast in one town. If we want a *series* rather than a film, this is the spine: 41 cuts/min over
   174 s is 118 shots per episode, which is a budget we can actually plan at 540x960.
2. **`@blockotown`** — the fastest cutter (46/min, 1.37 s median) and the only 60 fps pad. Study the
   two-word object title (`Dibs`, `Heads Up`): it proves the hook can be a noun instead of a rule,
   which is a cheaper first frame for us than a rule line.
3. **`@jexario`** — the body-transformation rule (neck grows, nose grows, footprints glow) is the
   most render-friendly idea in the ring: one rig, one parameter. Also the funnel
   (blockframeacademy.com in every caption) — the only pad that monetises the *how*.
4. **`@larpniverse`** — the in-world word caption at its most legible, and the pacing lesson: fast
   cuts at the hook, held wides at the payoff. Its `except` filling the chest in a close-up is the
   exact behaviour we want from `draw_text3d`.
5. **`@thedrizzleshow`** — the POV-remix engine: one set, one joke, N seats. The cheapest way to turn
   a single 540x960 scene into six uploads.
6. **`@stickpipexplains`** — comment-gated branching, i.e. retention designed into the last line.
   Worth copying the *structure* of the final address even if we never run a poll.
7. **`@neyroblox23`** — the "$1 per X" countable rule. Best hook templates in the ring, and the
   arithmetic hook survives a silent autoplay feed, which ours must.
8. **`@plot.rush88`** — the 4:47 episode. Study it only to find where our patience breaks; it is the
   upper bound, not the target.
9. **`@nr1chad`** — not for the format (borrowed) but for the warning: 5.3M then 1–11K on the next
   twenty uploads. Whatever the algorithm rewarded there, it stopped rewarding.
