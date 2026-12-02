# REWORK — a devil's-advocate audit of this pipeline, and what it should become

Written after a session in which I shipped five versions of one 33-second film and made it worse twice. The
audit is below the line, and every claim in it is something that happened here, not something I suspect.

## What the system actually is right now

A Python script per film (`film2_build.py`, `film3_build.py`, `film4_build.py`, `film5_build.py`,
`film8_build.py` — each 400–700 lines, each a copy of the last) writes a C header: a shot table, a caption
table, word timings, an envelope. A C11 rasteriser (`film4`, built from `toon.c` + ~50 modules) reads the header
and renders frames plus a cue wav. `ship_film.sh` muxes the generator's real mix and refuses a silent file.
Gates in shell/python assert pixel statistics. `wuBu3D-publish.sh` mirrors a whitelist into the public repo.

It works. It is also the reason for every wall in this session.

## The seven failures this session produced, and what they were really caused by

| what happened | root cause |
|---|---|
| Four camera experiments (look point, actor mark, re-authored cams, nudge pivot) changed **nothing**, and two made the frame worse | The builder's `cam`/`look` are *hints*; the renderer's `toon_shot_cam` re-derives the lens. Two opinions about where the camera is, in two languages, with no test that they agree. |
| `want = -1` (insert) was written for months and never read | Same class: a field crosses the boundary and nothing asserts the other side consumes it. |
| A prefix match made `rule2` (a split of `rule`) inherit the `rule` insert → six door shots, the actor gone | Beat names are strings with no contract about splitting; `align_beats` invents `name2` and no code knows. |
| The map of the film (`frame 600 → shot 10 → x 0.59`) had to be reverse-engineered with `grep` and a python parse of the generated header | There is no timeline export. The header *is* the timeline, and it is C source. |
| `docs/research/*` was written, cited, measured — and never published, all session | The publisher's whitelist was one level deep. Nothing asserts that what was produced was shipped. |
| Three shipped defects (caption across a chest, `THE BASEMENT` over an empty room, subject at the frame edge) all passed every gate | Gates measure proxies (ink width, subject height fraction, luma). None reads the picture for meaning. |
| My only semantic judge is my own eye on ~3 stills per film | No model, no rubric, no sampling discipline — and looking at three frames is exactly how an 18-shot film hides two bad ones. |

The common thread: **every stage is trusted by convention rather than by a check at the seam.** Python emits,
C consumes, a shell script ships, and the only feedback is a human looking at a PNG.

## The second thing the audit says: the films are one-offs, not a catalogue

Five builders, each written for one film, each re-solving: beat grammar, caption splitting, gap timing, TTS
assembly, mix construction (noise bed + drone + speech gate), insert application, staging. The mix bugs I fixed
today (bed and drone filling every written gap) exist in five files, and I fixed them in one.

A genre that runs on a **recurring cast, a recurring town and a fixed beat grammar** is being built as if every
episode were a novel.

## What it should become — five stages, each with a seam check

1. **SCRIPT (data, not code).** A film is a `film.yml`: title, cast ids, set ids, and an ordered list of beats
   `{line, gap, object, shot_intent}`. No Python. Validated by a checker that enforces the measured grammar:
   line word counts 4–7, total 55–70, gaps 1.5–2.1 s with the longest before the last two lines, payoff not a
   question. *A script that fails the checker never reaches a renderer.*
2. **COMPILE (one compiler, many films).** `compile_film.py` turns the YAML into the embedded header **and** a
   `timeline.json` — shots with frame ranges, camera, cast marks, caption cards, word times, audio events. The
   header is generated from the JSON, never hand-written, and the JSON is the thing QA reads.
3. **RENDER (no opinions).** The C renderer takes the header and draws it. Every field it reads is declared, and
   a `--audit` mode prints, per shot, what it *did* with each field — camera, marks, class, aim — so a knob that
   is silently ignored shows up as "declared, unused" instead of as four wasted experiments.
4. **QA (models + geometry, before shipping).** Per film: object-ID pass for the subject's bbox → centring,
   headroom, edge clipping; CLIP/SigLIP text–image similarity between each caption and the frames it covers →
   "does the picture show the line"; EBU R128 loudness and true peak; cut-on-word tolerance from the word table.
   A film ships only when all four pass, and the report is a table, not a paragraph.
5. **PACKAGE AND PUBLISH (asserted).** Title, cover frame chosen from the QA atlas, and a publish step that
   verifies by fetching the raw file at the commit SHA — for every artifact that the run produced, enumerated
   from the run's own manifest rather than from a hand-maintained whitelist.

## What to cut

- Four of the five builders. One compiler, one film.yml per episode.
- The shell gates that assert sizes and ink widths as *blocking* checks; keep them as reports, move blocking to
  QA stage 4.
- The hand-written `INSERTS` dictionaries; an insert is a shot whose `shot_intent` names an object, and the
  compiler resolves object → eye/aim from the set's geometry table.
- Any env switch that changes the picture (`WU_CAP_STYLE`, `WU_CYC`, `WU_FORCE_FRAC`, `WU_GUARD_FIXED`, …):
  these are how a film can differ from the thing that was measured. Keep them for controls only, and have QA
  record the value of every switch in the report.

## Order of work

1. `film.yml` schema + checker (grammar only, no renderer) — a day, and it is the thing that makes scripts good.
2. `compile_film.py` emitting both the header and `timeline.json` from `film.yml`, reproducing film4 exactly.
3. `--audit` in the renderer: declared-but-unread fields, and per-shot aim/class printout.
4. QA stage 4, starting with the two cheapest checks that would have caught the defects we shipped: subject
   centring from the object-ID pass, and caption–frame CLIP similarity.
5. Cover frame + publish manifest.

Each stage has a check at the seam, and none of them require me to look at a PNG to know whether it worked.
