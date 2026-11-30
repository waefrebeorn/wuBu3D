# SLERM: RAINISTO — concepts, goals, gaps, and the rebuild

**Subject.** Roope Rainisto (@rainisto) — Creative AI Lead at Supercell, Helsinki. AI artist (REWORLD/500-piece
collection, "LIWA", the Fellowship post-photography show), Dreambooth/Flux style trainer, and the author of
**BeatBandit**, an AI writers' room. He does not make blocky shorts; he builds the pipeline that feeds people who do.

Sources read for this: `beatbandit.ai` (the whole product page, the Station One sample project), his thread archive on
Thread Reader App (BeatBandit launch thread, ChatGPT-images thread, the Dreambooth style threads), and his posts on
MCP integration with Runway / Higgsfield / LTX.

---

## 1. His apps, in the order they were built

| app | what it is | the idea under it |
|---|---|---|
| **Dreambooth style studies** (2022) | trained SD1.5 on photographic *styles* — "Film Camera", "Broken Camera", Black portraits — and on *people* (Andy Griffith in Top Gun, Emma Stone as Gollum) | a style is a token you can hold, not a prompt you retype |
| **REWORLD / LIWA** (2022–) | art collections, post-photography, curated shows | AI output as gallery work, not content |
| **BeatBandit** (2025–) | a writers' room: idea → beats → characters → scenes → screenplay pages → rewrite → 3D staging/shot list/storyboard → publish (PDF, Final Draft, Fountain) | "A chat remembers a conversation. BeatBandit remembers a *story*." |
| **MCP wiring** (2026) | BeatBandit MCP + Runway MCP + Higgsfield MCP, driven from Cursor: "take shot 12 from BeatBandit and use Seedance through Higgsfield to make a video" | the agent is the director; the tools are hands |

## 2. The workflow he actually runs (seven stages, from his own page)

1. **Idea** — a conversation, not a blank page. The agent asks what a writers' room asks: *who wants what, what gets in
   their way, what does it cost them.* From the answers it drafts the first beats and characters. Nothing saves until
   you apply it.
2. **Beats** — eight key beats across Act I / II-A / Midpoint / II-B / III (Opening Image, Catalyst, Break Into Two,
   The Black Box, All Is Lost, Final Image…), each carrying a scene and page number. A **Beat Library** maps those
   structures across 16 well-known films.
3. **Characters** — a card per character with fields that are deliberately *specific*: Overview, **Ghost/Wound**,
   **Specific texture** ("chews unsweetened dried mango at 03:00; wears her dead brother's fleece vest with the name tag
   unstitched"), **Flaw**, **Character arc**.
4. **Scenes** — "a scene list where each scene causes the next". Causality, not a sequence of events.
5. **Pages** — formatted screenplay in the writer's voice; every scene carries *what it is for*: the beats it serves,
   what the character wants, where it turns.
6. **Rewrite** — **Revise** takes a change ("Marcus gave the order") and finds every beat, character field and page it
   touches, showing each before/after, applied or dismissed one by one. Plus Room Review, Polish, Continuity Audit.
7. **Visualize / Produce** — 3D staging, shot list, storyboards, reference images, audio cues, then out to video.

## 3. Concepts worth stealing (these are the load-bearing ones)

- **The project is the context.** Beats, characters and pages live in one object the model reads from, so a suggestion
  knows the whole story. This is the single design decision the entire product rests on.
- **Proposals, never overwrites.** Every AI change arrives as a before/after diff with Apply / Dismiss; hand edits are
  free and save as you type; every beat keeps versions ("Version 2 of 3 · Current · Restore").
- **Specificity is a field, not a hope.** "Specific texture" is a named slot in the character card, which is why the
  pages have dried mango and a brass torque wrench in them instead of "trauma".
- **Beats carry scene and page numbers.** Structure is addressable, so a revision can say *which* beat moved.
- **Templates by format**: feature, 60-minute TV, 15-minute short, TikTok micro-series, and — the biggest user request —
  **micro-drama** (Duanju/ReelShort): a 50-episode season arc, episode list and a screenplay per episode.
- **Pay per use, credits never expire**, price shown before every AI action. No subscription.

## 4. Goals he states

- Story creation must speed up 100× to match production. "Writing a screenplay can't take months if producing it takes
  weeks."
- Hundreds of companies build AI *production* tools; almost none help people write a *good story* — and "a polished
  production and fancy visuals are irrelevant if your story… well, sucks."
- Avoid sounding like generic AI: pages come from *your* beats, characters and chosen writing voice.

## 5. Gaps he names himself (verbatim from his posts)

1. **The edit is unsolved.** "The actual edit still needs to be done by hand, and this now takes most of the time.
   Maybe one day AI can also give a reasonable first edit, but that problem is far from trivial."
2. **Production is faster than story** — the whole reason BeatBandit exists.
3. **Tooling tax** — he spent days learning Vercel + Blob + Clerk, using ChatGPT/Jules/Codex to debug it.

## 6. Gaps I see that he doesn't (the SLERM wedge)

- **His pipeline exports *descriptions*; shots are regenerated by a model each time.** Consistency comes from reference
  images and re-rolls, so a shot is never twice the same and a revision can silently change a frame you already
  approved. Mine is deterministic: the same EDL renders the same frames.
- **Beats → shots is a jump, not a mapping.** A beat knows its scene and page; nothing knows its *duration, camera or
  cut count*. The references I measured (17 films, 8 accounts) run a mean shot of **1.409 s, sd 0.112** — that number
  can drive a shot allocation per beat, which is a computation, not a prompt.
- **Because shots are computed, the first edit can be computed too.** His hardest open problem is the one my
  architecture gets for free: if each shot has a declared duration and a beat, the assembly is arithmetic.
- **No quality floor.** Nothing in his stack checks that the result *looks* like the reference lane. I have a vision
  loop and 17 measured films; a spec check on luma/saturation/caption geometry per frame is cheap.

## 7. What SLERM builds, in my stack

Not a fork, not an API client — a re-implementation with the determinism he lacks:

```
sb/                       story engine (python, no deps)
  beat.py                 premise -> interrogate -> 8 beats (beat library as data)
  chars.py                character cards, with the "specific texture" field mandatory
  scenes.py               scene list enforcing causality (each scene has a because-field)
  pages.py                Fountain output, one file per act
  project.py              one JSON per project: beats, chars, scenes, pages, versions, proposals
  edl.py                  beats -> shots -> durations -> EDL (json) for the C renderer
wb                        CLI: sb new / sb beats / sb chars / sb scenes / sb pages / sb edl / sb check
```

The renderer consumes `edl.json`: one shot record per cut with `beat`, `dur`, `camera`, `set`, `caps`. Film 10's script
becomes the first regression case: same number of shots, same captions, same 46.7 s.

**Definition of done for this rebuild:** `wb edl` on the premise of film 10 produces an EDL whose shot count and total
duration land inside the measured band (mean shot 1.409 ± 0.112, length 60–145 s), and `film10` renders it without a
hand-written `film10_build.py`.
