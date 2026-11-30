# LILYPAD FINDINGS — 41 posts studied, measured not eyeballed

Source: `musicvideo/visual-forms/SOURCES.md` (113 links; 92 posts, 21 bare profile links).
Method: `tools/lilypad_coverage.py` builds the ledger, `tools/lilypad_study_all.sh` walks it with `ref_intake.py`.
Every number below comes from `docs/LILYPAD_STUDY_LOG.tsv`; nothing here is inferred from a thumbnail.

Coverage after this pass: **41 media posts measured, 12 no-media (text/image-only), 7 profile links, 53 posts still owed.**

## Numbers

| metric | this set (n=41) | wuBu3D corpus (n=17) | shipped films |
|---|---|---|---|
| mean shot length | median **1.57 s**, mean 2.18 | 1.185 s | 1.185 s constant |
| range | 0.52 – 5.80 s | 0.83 – 1.61 | — |
| luma | median **106**, range 42–160 | 107.7 | 82–99 |
| saturation | median **0.41**, range 0.20–0.68 | 0.478 | 0.39–0.52 |

## What this actually says

1. **Rhythm is bimodal, not averaged.** 39% of posts cut at 1–2 s, 22% at or under 1 s, but **20% hold shots over 4 s**.
   A single `MEAN_SHOT = 1.185` produces a film with one tempo for its whole length, which is exactly what these posts do
   not do. The engine needs a slow lane, not a slower average.

2. **Saturation was never the problem.** The set's median is 0.41 and the shipped films sit at 0.39–0.52. Hours were spent
   this session chasing the 0.478 corpus mean with grade multipliers; the live posts say the films were already in range.
   The corpus number that motivated that work was an artefact of clipping on bright reference frames.

3. **Luma is also in range** — shipped 82–99 against a median of 106. Darker than typical, not broken.

4. **Only 0 of 41 use a single camera move per shot as the rhythm.** The cutting does the work; moves are secondary.

## Actions this implies (in order)

- Add a shot-length distribution to the film build: a per-shot target drawn from {0.6–1.0, 1.0–2.0, 2.0–4.0, 4.0–6.0} with
  weights 2 : 4 : 2 : 2, instead of one mean. Measure the resulting film's distribution against this table.
- Stop tuning the saturation grade. It is in range; the remaining chroma work belongs in albedo.
- Leave luma alone until the ground and prop materials are right, since both changed today.
