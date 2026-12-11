# WuBu3D

**~ WuBu ~** — a 3D engine that renders video on the CPU. Any length, any resolution, no GPU, no engine dependency,
nothing borrowed.

`src/` is 55 C11 modules — 8.7k lines of C and 5.5k of headers — linking against `libm`. It does the whole job itself: transform, raster
(forward and deferred), shadow maps, G-buffer, BRDF shading, ambient occlusion, sky, post, text and ink, synthesised
audio with delay/FDN reverb, and frame-exact film timing. Resolution is a field on `Frame`; length is a loop over the
edit. A 4K vertical frame and a 480p horizontal one take the same path, and neither needs a driver.

The claim is small enough to check in a minute:

```bash
make wu3d && ./wu3d          # 652 assertions, 0 failed, no warnings with -Wall -Wextra
make check                   # every gate below, including two that render and compare bytes
```

---

## What it is, and what it renders

An engine, not a toy renderer and not one film. The outputs are films, and they have been vertical shorts in one
internet lane — but nothing in the architecture knows that. `Frame` carries `w` and `h`; `Film` carries a list of cuts
with durations; a 12-second clip and a 20-minute one run the same code.

**Capability, proven rather than asserted:**

| claim | how it was checked |
|---|---|
| any resolution | the same film script built at 540x960, 720x1280 and **2160x3840**: 3.684 s wall / 3.312 s user for one 8.3-megapixel film frame, 24,883,247-byte y4m, one core. The generated header is `#ifndef`-guarded so `-DTOON_W`/`-DTOON_H` override it, and `WU_W`/`WU_H` set the size of the demo and the benchmark at runtime with no rebuild: `WU_W=2160 WU_H=3840 ./wu3d --bench 1 1` → **279.94 ms/frame forward, 195.29 ms/frame deferred** on the 41-primitive bench scene |
| any length | the edit is data: shot list + durations, no fixed frame count |
| no GPU | `ldd` reports **libm and libc only** (pthread is part of libc on this glibc); no GL, no Vulkan, no driver. Every pixel comes out of the CPU |
| thread-deterministic | the demo renders **byte-identical at 1, 3 and 4 threads** (md5 `35e2c487dbbf7f43f9c6140efad570fe`), which is what makes `--threads` a measurement knob rather than a source of drift |
| four numbers | resolution, frames, seconds, hardware — the doctrine's test, applied to itself |

## Two rules that cost the most to learn

**A measurement without its parameters is not a measurement.** The corpus said the lane cuts every 1.44 s, and that
number got quoted for weeks. It came from a decoder running at **2 frames per second**, where no shot shorter than
0.5 s is visible and every shot length is a multiple of 0.5 — the "standard deviation of 0.109" that made it sound
precise was the quantisation step. The same film at 30 fps, threshold stated, is a different number. Everything in
`docs/REFERENCE_CORPUS.md` now names its frame rate and its threshold or it does not get written down, and
`tools/corpus_stats.sh` regenerates the derived numbers instead of letting them be copied by hand.

**Vision is the arbiter; the profiler is only a pointer.** gprof misattributed time three times on this binary — a
stale `gmon.out`, a symbol the binary never calls, and the bloom hidden inside a phase that it never charged. The
replacements are wall-clock phase timers inside the frame (`WU_PROF=1`) and a pixel differ, so "where did the time
go" and "did that edit change the picture" are both answered by instruments that cannot flatter themselves.

## Speed, measured

Min-of-three user CPU per 40 frames (`--from=300 --to=339`):

| change | user time |
|---|---|
| baseline | 8.472 s |
| fixed-point bilinear — 8.8 weights, 32-bit accumulator, one conversion at the end | 6.549 s |
| bloom at quarter resolution — max-pooled threshold, bilinear up | 6.181 s |
| affine fast path — no divide and no multiply-by-z when all three 1/w agree | **5.697 s** |

**33% off**, with the picture changed in 147 values out of 1.55 M (every one of them a texel edge). The sky cache was
worth 1.6–1.9x on its own; `sky_noise` and `blur_rgb_f32` left the top of the profile entirely.

What did **not** help: rewriting `dot(n,d)/sqrt(d2)` as `dot(n,d)*rsqrt(d2)` measured neutral, because gcc already
emitted the instruction and the divides overlapped. Kept because it is strictly less work, not because it was faster.
That distinction is the whole discipline — a change that cannot be shown to help is not a speedup, it is a rewrite.

## Tools

- `tools/wu_ydiff.c` — two y4m files, per pixel: how many values moved, mean absolute error, worst pixel, whether
  they are identical at all. 0.08 s for 1.5 M values.
- `tools/wu_refstat.c` — cut rate and grade for a reference film from an ffmpeg pipe, no intermediate files. Reproduces
  the original Python **field for field** (106 frames, 32 cuts, mean 1.61, sat 0.403 at fps=2), and takes the frame
  rate, the merge gap and the threshold as arguments instead of inheriting them.
- `tools/corpus_stats.sh` — the corpus statistics, computed from `docs/REF_INTAKE.json`.
- `WU_PROF=1 ./film10 out.y4m cues.wav --from=300 --to=339` — per-frame phase timing: clear+sky+light, set, actor,
  shade, finish, post, write. The first and last were added after a profile summed to 136 ms of a 370 ms frame: what is not
  timed is where the time hides.

## A film is a shot record

A shot names a set, a camera and a sound cue. The list of shots *is* the edit:

```c
WuFilm *f = film_new(8, 24.0f);
FilmShot s = {0};
s.set = WU_SET_SIGN; s.cue = WU_CUE_THUD; s.cue_gain = 0.85f;
film_add(f, 1.2f, 2, &s);        /* 1.2 s, on twos */
```

`wu_cut` owns time — boundaries, durations, on-twos quantisation — and `wu_film` owns content. There is one set of
durations, so the soundtrack cannot drift from the picture when a shot is re-timed. The same record can be declared in
C, in Lua (`examples/film.lua`) or as a `.WET` applet, and all three drive the same C core: the C and Lua versions
render **byte-identical**, 96 frames, 31,851,111 bytes.

## What is measured, not claimed

| what | number |
|---|---|
| assertions | **652 passing, 0 failing**, no warnings under `-Wall -Wextra` |
| modules | **64 translation units, 54 headers, 344 public functions**; largest hand-written file 477 lines; no function written twice |
| C11 only | `make pedantic` — **0 warnings** across 63 units under `-std=c11 -pedantic` |
| no god headers | every one of 54 headers compiles alone; `wu_main.h` pulls 16 project headers, not 50 |
| the edit is data | C and Lua records render **byte-identical** — 96 frames |
| a film from a record | 3 shots, **4.000000 s**, 96 frames, **82 drawn / 14 held** on twos |
| synthesised sound | thud + whoosh + tick through a delay and an 8-line FDN → **−22.6 dB mean, −1.3 dB peak** |
| reverb honesty | reports RT60 **1.50 s**, measures **1.35 s** from its impulse response |
| multi-pass export | beauty + Z + normals agree on **30,373 pixels**, depth 5.562–8.914 m |

> **A gate that passes with and without the fix is not a gate.**
> **A number can pass while the image is wrong — render it and look at it.**

`docs/DEFECTS.md` is the register: sixteen defects found by *looking*, each with why the tests missed it and the gate
that now catches it. They were not typos. They were silent fallbacks — an ambient constant standing in for a light rig
that had never once been set; a forward draw on a deferred frame whose pixels were then overwritten from an empty
buffer. Three counters turn preconditions into observable failures instead of comments nobody reads:
`draw_path_warnings()`, `mix_rate_mismatches()`, `film_cue_truncations()`.

## Layout

```
src/        50 C11 modules, one subject each (film, cut, texture, glow, audio, dsp, space, ramp, ink, …)
tools/      probes, the film builders, and the measurement tools
wua/        the Lua host, split into engine / bindings / tests / main
wet/        the .WET applet host: an editor over the film record
examples/   film.lua — the edit as a script
docs/       STEPLOG, DEFECTS, REFERENCE_CORPUS, REF_INTAKE.json, SLERM notes
renders/    films and exported frames, inspectable without a build
```

`make wu3d` builds the suite, `make film10` the short-film renderer, `make host` the Lua host, `make wet` the applet
host. Nothing else is required.

### The gates

`make check` runs all of them; each prints its number and exits non-zero on failure.

| gate | what it refuses to accept |
|---|---|
| `pedantic` | any warning, under `-std=c11 -pedantic`, across every unit |
| `headers` | a header that does not compile on its own |
| `dupcheck` | the same function written twice, or two near-identical ones past Jaccard ≥ 0.85 |
| `lua_gate` | a C record and `examples/film.lua` that are not the same film — fails if they differ by one byte |
| `wet_gate` | an applet whose numbers do not move when the script does |
| `flags_gate` | a flag that parses and does not reach the pixels; or an export that perturbs the film it exports |

## Status, honestly

**Working:** rendering, the film record, on-twos holds, synthesised sound design, delay and FDN reverb, text and
in-world signage, emissive surfaces, audio mixing with rate checks, three scripting hosts, and a measured 33% speedup
on the main loop.

**Open, and listed rather than papered over:** the hair is a flat lid with no side coverage; the contact shadow throws
a black spike behind and between the legs, which reads as a hole in the ground; the legs end without feet; the arms are
the same teal as the torso and only a one-pixel seam separates them.

**Closed by looking:** the plaid was reported as "bold stripes" for two sessions and that was a misread — the verdict
came from a 3x crop that had drifted onto the character's face, not the shirt. At full frame the shirt renders as a
fine check, which is what a viewer sees. Two patches were made to "fix" it before anyone looked at the whole frame;
they are in the tree and they are harmless, but they were solving a problem that the crop had invented. The lesson
is not "the pattern was fine" — it is that a crop is a claim about where the defect is, and it needs the same
verification as any other claim. Cut detection in this lane has no ground truth yet — my
detector and ffmpeg's own scene detector disagree by 5x on the same footage, both defensibly, because a pose change
reads as a cut to a human and as a small pixel difference to a machine.

There is no way to author a light rig from data — `f->lights[]` is filled by hand at each call site. Colour space is
documented and *not* gated: a double-gamma image passes the luminance band because it is only grossly wrong.

## Licence

MIT for this code. The ~ WuBu ~ name and doctrine belong to WaefreBeorn.

> "to slerm is to raise the floor standards, do not feel bad you are on here, understand that time
> marches forward, do not become a boomer"
