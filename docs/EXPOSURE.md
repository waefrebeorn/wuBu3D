# Balancing a film's exposure, shot by shot

A film is not one exposure. THE MARK's fifteen shots, all rendered at the default 0.660, measured 110 to 161 mean luma —
a 51-level swing inside a single woodland — because the shots differ in how much open sky they see. A whole-film gate
(`filmstat`) cannot see that: the film's mean sat inside the band the entire time.

## The switch

Each shot may carry `"expo"` in the document (`films/<name>.json`):

```json
{ "dur": 1.6, "set": 3, "cue": "POINTED", "expo": 0.551, ... }
```

`filmc` collects those into `TOON_EXPO[]`, `tools/toon.c` reads `TOON_EXPO[fr.shot]` and hands it to
`film_post_frame`. Absent, the value is **0.660** — the number every shipped film was actually graded with (the `0.850f`
in the shot row is a different field; see the defect ledger). `expo` is an absolute scale, not a stop offset: 0.66 is the
film's neutral, 0.44 is a third less light, 1.0 is half again.

## The measurement, in order

```sh
# 1. one frame in the middle of each shot. The cut list comes from cutscan on a finished render, or from the
#    document's own durations; either way pick frames, not seconds, and stay away from the cut by ~10 frames.
F=32,86,137,186,234,285,332,383,437,486,531,578,627,686,759

# 2. render them in ONE process -- 15 startups would cost more than the frames
./themark /tmp/wu/sw.y4m /tmp/wu/x.wav --frames=$F

# 3. per-shot luma, one line each
ffmpeg -v error -i /tmp/wu/sw.y4m -f rawvideo -pix_fmt rgb24 /tmp/wu/sw.rgb -y
for i in $(seq 0 14); do
  dd if=/tmp/wu/sw.rgb bs=2764800 skip=$i count=1 status=none |
    bin/filmstat 720 1280 30 | grep "mean luma" | sed "s/^/shot $i /"
done

# 4. new_expo = old_expo * (target / measured) ** (1 / 0.49)
```

**The exponent is 0.49, not 2.2.** Measured on this film: dropping exposure from 0.660 to 0.575 (a 13 % cut) moved shot
13 from 161.3 to 152.9 (5 %), and 0.660 → 0.613 moved shot 0 from 143.2 to 138.1. Both give `luma ∝ expo^0.49`. The naive
"linear light, gamma 2.2" model predicts 0.45 in the *other* direction and gets the size of the correction badly wrong,
because ACES compresses the shoulder — which is exactly where most of a bright woodland frame sits.

Target **125** for a daylight woods: inside the 75–136 band with room on both sides, and close to the 120–130 the
reference shorts sit at for interior-lit material.

## Iterate exactly once more

The response is measured, not linear: after the first pass the four shots whose composition changed most (the ones that
gained a real ground behind them) landed at 107 instead of 125, and one more pass put them at 126.7 / 126.9. Two passes
converge; a third has never been needed and means the exponent is wrong for that film.

## Pitfalls that cost renders

- **`make themark` does not rebuild the film.** Use `make filmgen FILM=themark`. A stale binary will measure the old
  world and every number you take will look consistent, which is worse than an error.
- **Frame numbers, not seconds.** `--frames=686` is exact; `--from=22.8` gets rounded and lands on a different shot than
  you think (that is how a 0.55 test measured the wrong shot and looked like a no-op).
- **A shot index is not a beat index.** THE MARK has nine beats and fifteen shots; `TOON_EXPO` is indexed by shot.
- **Judge the frame, not the number.** A shot that hits 125 by crushing its highlights is worse than one at 132; check
  `clipped %` in `filmstat` (target under 1 %) and look at the frame.

## What the 15 numbers became

```
before  143.2 118.5 133.2 139.2 110.2 152.4 152.6 115.1 136.5 114.2 140.3 116.6 136.9 161.3 155.7
after   124.5 125.3 124.9 125.1 125.7 122.8 120.6 125.6 125.4 125.9 125.2 125.5 125.3 126.7 126.9
expo    0.500 0.734 0.580 0.528 0.847 0.441 0.437 0.779 0.553 0.789 0.520 0.757 0.551 0.522 0.566
```

Spread 51 → 6.3 levels. The keys span 1.9×, which is the honest size of the problem.
