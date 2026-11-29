# The pixel meter, and what it currently says

The bar set for this project is **98.9% of pixels matching a reference video, over the whole video**. A bar like that is
worthless without a stated measurement, so `tools/cmp_y4m.c` defines exactly one:

> **score = the fraction of colour-channel samples whose difference is within TOL levels** (of 255), over every frame of
> both files. `TOL` defaults to 16.

It refuses to compare files whose canvas, chroma format or frame count differ, because a number produced by comparing
different things is a number someone will quote.

## The meter had to be calibrated, and the first setting failed

A meter is only a meter if a *different* picture scores lower than the same picture. Control: render our film twice, once
at `--key=1.0` and once at `--key=0.9` — the same scene with the key light 10% down.

| TOL | control (differently lit render) | ours vs reference (first 4 s) |
|---|---|---|
| 64 | **1.0000** | — |
| 32 | **1.0000** | — |
| 16 | **1.0000** | 0.6490 |
| 8 | 0.9190 | 0.4091 |
| 4 | 0.8236 | 0.2376 |
| 2 | 0.7830 | — |

**At ±16 the meter cannot tell two different renders apart.** A 10% key change moves most samples by less than 16 levels,
so the default tolerance scored a genuinely different picture as identical. The default is kept at 16 only because it is
the "same colour to the eye" threshold; **progress is tracked at TOL 8**, where the control separates by 8 points.

Files compared to themselves score 1.0000 at every tolerance — that half of the control always passed, which is exactly
why it is not sufficient on its own.

## Baseline, measured

- Our film vs the reference's first 4 seconds, same canvas (384x288, 4:4:4, 96 frames):
  **0.6490 at TOL 16, 0.4091 at TOL 8, 0.2376 at TOL 4.**
- Mean absolute error 19.97 levels; worst frame 57 (0.4960), best frame 31 (0.7671).

The reference is *I Was His Present* — 1080x1920, 30 fps, 84.2 s, 2,525 frames. Our comparable slice is 96 frames at
24 fps, so the comparison is also different in frame rate; the honest long-run comparison resamples both to a common rate.

## Exposure calibration (step 0137)

Mean luminance is a crude statistic, but it is the one that decides whether a frame reads as daylight or as a lamp, and it
is stable enough to interpolate. Measured on the woodland set at 540x960:

| `--exp=` | mean luminance (0..255) |
|---|---|
| 0.85 (engine default) | **128.8** |
| 0.45 | 95.7 |
| 0.30 | 75.4 |
| 0.39 (shipped before the ambient term) | 88.4 |

After the hemispheric ambient landed (step 0139) the whole frame lifted and the sweep was redone:

| `--exp=` | mean luminance |
|---|---|
| 0.39 | 122.9 |
| 0.22 | 88.0 |
| 0.14 | 65.4 |
| 0.217 | 87.2 |

Third sweep, after the trunks were extended into the canopies and the sun lowered to ~62 degrees (both change the frame's
level because the ground now takes long shadows):

| `--exp=` | mean luminance |
|---|---|
| 0.350 (previous) | 103.9 |
| 0.235 | 81.3 |
| 0.290 | 92.7 |
| 0.263 | 87.3 |

Fourth sweep, after the shadow floor became per-set and the sun moved side-on so shadows fall across the frame:

| `--exp=` | mean luminance |
|---|---|
| 0.263 | 83.1 |
| 0.285 | 87.4 |
| **0.283 (shipped)** | **87.1** |

Reference target: the median mean luminance of five frames from the build-target short, **87.1**. Interpolating between
0.45 and 0.30 lands on 0.386; 0.39 measures 88.4 — a **1.5% error**. Exteriors default to that value when the caller has
not asked for a specific exposure; the interior keeps whatever it was given.

Two lessons worth keeping:
- **The material was not the problem.** Two rounds of darkening the grass changed nothing visible, because the frame's
  level is set by the exposure term, not the albedo. Measure the output, then move the knob that owns the output.
- **A three-point sweep beats a guess.** One render per point gives a curve, and the curve interpolated to a value that
  landed within 1.5% first time. Guessing had already cost two iterations and produced 48% error.

---

## Frame cost, with its conditions attached (540x960, woods, 240 frames)

| ms per drawn frame | condition |
|---|---|
| 736 / 716 | two renders racing on the same output path (self-inflicted) |
| 527 | one clean run, nothing else on the box |
| 303 | **not a real number** — a third of the frame was missing ground at the time |

The 303 is in the table on purpose. It was measured while the ground plane was anchored on the wrong camera, so the renderer
was doing less work than the picture needed; it read as a 2x win from a geometry change and was really a bug. Any timing
taken while another job is running is worthless — the same frames span 303 to 736 ms depending on what else has the core.

---

## What 98.9% would actually require

Pixel-identical reproduction of a specific Roblox video is not a renderer milestone, it is a re-creation with that video's
assets: its exact character meshes and face decals, its animation curves, its camera moves, its lighting rig, and its TTS
track. Our engine shares none of those assets, and it has no characters at all (`docs/GAPS.md`).

So the target is kept as the *bar*, and progress is reported as a curve at TOL 8 with the reference held fixed. The
honest sequence is: get characters on screen, get a sky behind them, get 20–30 shots instead of 3, then measure again. The
number will move because the picture moves, not because the meter was relaxed.

## Reproducing

```sh
make cmp_y4m
ffmpeg -i ref.mp4 -t 4 -vf "scale=384:288,format=yuv444p,fps=24" -frames:v 96 -f yuv4mpegpipe target.y4m
./cmp_y4m ours.y4m target.y4m --tol=8 --csv=curve.csv
```
