# What we are making: cartoons

The engine is general. The output is **cartoons** — drawn characters, staged frames, timed motion, sound.

"Roblox story short" is one popular instance of that form, and popularity is not a specification. It is what you get
when the same construction is repeated often enough by enough accounts; the repetition makes a convention look like a
rule. The references are evidence about what that convention currently is, not a law about what a cartoon can be.
Where a reference disagrees with a measurement, the measurement wins. Where a measurement disagrees with the eye, the
eye wins and the measurement gets fixed.

## What is measured, and what each number changes

| measurement | what it actually tells you about the drawing |
|---|---|
| **mean shot length** | the rhythm. It decides how many drawings you owe per minute and how much has to be readable at a glance |
| **animation cadence** (share of frames that are new drawings) | whether motion is on ones, twos or held — limited animation reads as effort, full animation reads as fluidity, and the choice is a style |
| **luma** | the value range. A cartoon at 65 is dark and moody; at 110 it is bright and flat |
| **saturation** | how far the palette is pushed. 0.35 is muted and photographic; 0.61 is poster-like |

## What the calibrated corpus says so far

Measured at **30 fps, threshold 12** — the setting that reproduces the hand-counted 1.5 s mean shot. Frame rate and
threshold are stated because a number without them is not a measurement; the same films read 1.44 s at 2 fps and
2.31 s at 30 fps with the old threshold.

| film | duration | cuts | mean shot | luma | sat | new drawings |
|---|---|---|---|---|---|---|
| jizelle_patriot | 53.1 s | 33 | 1.56 s | 65.1 | 0.401 | 95% (~28.5/s) |
| 2126642634718323026 | 71.9 s | 60 | 1.18 s | 107.3 | 0.431 | — |
| justblox12 | 108.6 s | 83 | 1.29 s | 109.7 | 0.490 | 93% (~28.0/s) |
| roxisstory | 64.5 s | 49 | 1.29 s | 79.3 | 0.613 | — |
| emilycarteas | 66.9 s | 66 | 1.00 s | 108.8 | 0.394 | — |

**Mean shot is 1.154 s across 16 calibrated films** (median 1.165, range 0.80–1.59) — not the 1.44 s the corpus
claimed for weeks and not the 1.04 s I "corrected" it to. The spread is real: stellan628605 cuts every 0.83 s,
jizelle holds for 1.56 s. Durations run 53 s to 8 minutes, so this is a *pace*, not a length: a six-minute cartoon
cuts faster than a one-minute one, not slower.

**Saturation spans 0.39 to 0.61 and luma 65 to 110** — a factor of nearly two in colour push, so there is no single
"correct" grade, only a range this lane lives inside.

## The cadence number, with its caveat

93–95% of frames differ from the previous one, which reads as ~28 new drawings per second at 30 fps — i.e. not
limited animation on twos, but continuous change.

**The caveat matters:** a frame-to-frame difference cannot tell a redrawn character from a moving camera or codec
noise. So what this actually establishes is that *nothing holds still*, not that the characters are being redrawn 28
times a second. Separating the two needs the difference measured inside a shot with a static camera, or a
motion-compensated difference. Until then, treat 93–95% as "no held drawings visible", not as "animated on ones".

## Character construction, read off the frames

Nine frames sampled every four seconds from jizelle_patriot's short, looked at directly. This is what the drawing
actually is — not what "Roblox style" implies:

- **Head is a rounded box, not a sphere.** Wider than tall, flat top, gently rounded corners — a superellipse. It reads
  as a *loaf* with soft corners. This is the single biggest difference from an engine that starts with a ball.
- **There is no neck.** The head sits directly on the torso and overlaps it. Any gap between head and shoulders destroys
  the read instantly, because the silhouette stops being one shape.
- **Proportions are ~2.5 heads tall**, with the head about **40% of the figure's height**. Chibi, but squared off, not
  round-chibi.
- **The hat does the work.** A dome plus a wide flat elliptical brim that extends well past the head on both sides, and
  the brim throws a hard shadow band across the top of the face. That band is why the character reads at thumbnail size.
- **No black line work.** Shapes are separated by flat fills, a subtle darker rim, and a soft occlusion gradient toward
  the bottom of each form. There are no outlines to fall back on, so the silhouette has to be correct.
- **Arms are tapered tubes that end in a rounded cap.** A hand appears only when it is holding something (a cigarette);
  otherwise the arm simply stops. Legs are short stubs — the figure is usually cropped at the waist or knee.
- **The face is a fixed kit:** two large oval eyes with a black pupil, short thick brow strokes, a single-line mouth,
  and pink blush discs on some characters. Faces are what vary; the body is reused.
- **One model, many characters.** The same torso and limbs appear across the cast, differentiated by moustache, glasses,
  blush and hat. That is model reuse with a face swap, which is why a cast of eight costs one construction.
- **Value structure is a dark plate with one warm light.** Deep blue-black backgrounds, layered flat silhouettes for
  depth, and a single warm source (lantern, flame) that falls off across the face and rims the brim.
- **Framing**: the figure fills 60–90% of frame height in mediums, and head-only close-ups fill the frame; the eyeline
  sits slightly above centre.
- **Captions are single words**, bold sans, bottom of frame — "his", "a", "silly", "cigarette." — not full sentences.

## What is not measured yet

- **pose-to-pose structure** — how many drawings a gesture is built from, and where the extremes sit
- **silhouette readability** — whether the figure reads as a shape with the colour removed
- **staging** — how much of the frame the figure occupies, and where the eyeline sits
- **camera behaviour inside a shot** — locked off, drift, or move
- **model construction** — how the character is built: parts, proportions, how the head is jointed

These are the answers that decide whether what comes out is a cartoon rather than a render of boxes. They get measured
from the corpus, on frames, by looking — not inferred from a style name.

## Framing: what the shots were actually doing

The shot list carried three named framings — `close` 0.60, `wide` 0.15, `medium` 0.32 — where the number is the
subject's height as a fraction of frame height. The reference form puts the figure at **60–90%** of frame height in a
medium. So the engine's "medium" was framing the character at a third of the height the form uses, and its "wide" at a
quarter of that. Two thirds of the frame was road.

Worse, the camera was aimed at a **constant**: `(-0.55, 0, -2.0)`, while the body was drawn at `(-1.60, 0, -2.90)`.
`WU_ACTOR_DEBUG=1` prints both (`actor at (...)  world y 0.03..2.14  cam (...)`), which is how that was found — not by
reading the code, by making the renderer say where it put the actor and where it put the eye. The subject was off-centre
and the lens distance was computed for a spot nobody stood on.

The fix keeps the authored angle and changes only distance: travel along the shot's own eye→subject ray until a **2.11 m**
subject fills 0.62 of frame height. 2.11 m is the drawn silhouette's height (`world y 0.03..2.14`), not an estimate — the
constant in `film_framing.c` had been 1.92, then 1.80 before it, and both framed the figure ~10% smaller than asked.

What not to do, learned by doing it: deriving the camera outright with `framing_cam` forces azimuth 0 and put the lens
**inside a bench** — the bottom half of the frame became the interior of a yellow box. A shot's angle is a deliberate
choice (three-quarter, side, from behind); only its distance was wrong.
