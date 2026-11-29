# Tools that decide things

Every entry here answers a question the engine cannot answer about itself. They are gates, not demos: each one either
prints a number that can be argued with or exits non-zero when the claim fails. The older `demo_*.py` and `verify_*.py`
files are verification scripts from earlier phases; the list below is what the current work stands on.

Run them from the repository root. Every C tool links the engine directly. **Measure in process CPU time, not wall
time**: this container is throttled to a fifth of a core (a busy loop measures cpu/wall 0.20), so a wall-clock
min-of-N reports the throttle window — that is what turned a 24 ns/px shader into the "149 ns/px floor" item 11 was
written around. `shadeab` and `shadebench` use `CLOCK_PROCESS_CPUTIME_ID` for exactly this reason; `tilebench` still
reports wall time, and its numbers should be read with that in mind.

```sh
SRC=$(ls src/wu_*.c | grep -v -e wu_main.c -e wu_tests)
gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/<tool> tools/<tool>.c $SRC -lm
```

| tool | the question it answers | the number it prints |
|---|---|---|
| `raster_ref.c` | did an inner-loop change alter the image? | FNV hash of the pixels + covered count; **`4b769e2962d17153`, 282,478 px** is the baseline |
| `tilebench.c` | is the frame raster or shader? does threading help? | `--decompose` interleaves three configurations in one process and reports raster / +shade / +fog |
| `shadebench.c` | is the per-pixel cost the shader or the G-buffer? | `shade_pixel` alone in **CPU** ns/px, with `--lights=` and `--fog=` to subtract parts |
| `shadeab.c` | which part of the shader costs what, and did a change to it actually help? | twelve variants (dot / sqrt / old rim / new rim / engine at 0-2 lights ± fog, counted and not, old fog) interleaved in one process, min-of-N **CPU** ms, plus the quantised output hash of each (reset per pass, so it is a property of the image and not of `--reps`) so "identical image" is printed; links `tools/shade_old.c`, the pre-item-11 shader frozen as its own TU, as the baseline to beat. `make shadeab` |
| `fogab.c` | what the fog term costs, piece by piece | nine variants of the fog block (libm `fmaxf` vs select, public entry vs inline core, ready check vs none) interleaved in one process, min-of-15 **CPU** ms, each hashed against the shipped shape. `make fogab` |
| `shadowab.c` | what the shadow sampler costs a pixel — the chain a no-map pixel used to walk, and a real lookup's price | seven variants interleaved in one process, min-of-15 **CPU** ms: `noshearly` (the shipped ternary) vs `noshchain` (the pre-item-13 path), the sampler on a 256² map at 1 tap / 3x3 PCF / blocker search, and `shade_pixel` with and without a map. Item 13 printed `0.97 / 5.60` ns/px for the first pair and **+37.90** for the lookup inside the body. `make shadowab` |
| `grad16.c` | does 16-bit output carry more levels on a *rendered* frame? | unique red levels at 8 vs 16 bits; exits **3** when there is no gain |
| `min_includes.py` | which `#include` lines are unnecessary? | removes one line at a time and re-validates with `gcc -fsyntax-only -Werror=implicit-function-declaration`; greedy to a fixpoint |
| `dupcheck.py` | is any function written twice? | Jaccard pairs + exact duplicates; exits **1** on any finding |
| `film_cut.c` | can the engine assemble and edit a whole film? | writes y4m + wav; `--blur` for a 180° shutter, `--grade=` a 3D LUT look, `--boil=` hand-drawn camera jitter, `--exr=N` beauty+Z+normals, `--lua=` takes the edit from a Wua script, `-DWU_FILM_W/-DH` for another canvas |
| `flags_gate.sh` | is every film flag actually connected to the pixels? | renders twice with no flags (identical), then each flag (must differ), then `--exr` (must write a file **and** leave the picture unchanged); a flag that parses and does nothing fails |
| `exr_probe.c` | what is really in the multi-pass EXR? | reads it back through the engine: size, Z min/max and covered count, normals count, beauty mean; can dump the beauty plane as a PPM |
| `usage_audit.py` | which modules does the product never call? | per-function call sites split into production / tests-only / never; **24 of 54 modules had no production consumer** when this was written |
| `film_sheet.c` | does motion look right in a stream? | writes a stream and lets ffmpeg be the judge |
| `probe_box.c` | is `mk_box`'s normal array aligned with its face array? | per-face normal vs winding — this is what found 4 wrong faces out of 6 |
| `probe_tex.c` | what did `tex_quad` actually put on that row? | sample values, instead of reasoning about them |
| `ramp_sheet.c` | where is the band boundary, and is it visible? | a sheet to LOOK at; a number can pass while the image is wrong |
| `card_sheet.c` / `sign_sheet.c` / `font_sheet.c` | does in-world text read at this size? | rendered sheets at the real projection |
| `sfx_sheet.c` | does the engine's audio code make a usable sound? | a 48 kHz wav, checked by RMS windows |
| `pxhash.h` | (shared) the one pixel hash | `pxhash()` and `pxcovered()` so two tools cannot disagree about what "identical" means |

## Measuring on this box

Four cores are shared, and the same build has reported **111 ms** and **30 ms** minutes apart. Therefore:

- **Never compare two builds run one after the other.** Render them alternately inside the same loop, or in the same
  process, and report the **minimum** of N — never a mean.
- **A single frame cannot prove a crop.** Step 0094 records the mistake: shot 1 at 9:16 looked empty and I blamed the
  narrow field; the same shot at 4:3 is equally empty. Compare both before concluding anything about framing.
- **A hash alone is not an image.** `raster_ref` prints the covered pixel count beside the hash for exactly this
  reason, and `ramp_sheet`/`sign_sheet` exist to be looked at.
- **A module appearing in `usage_audit`'s "tests only" list is not an unconsumed module.** The listing is per *function*
  grouped by owner, so `wu_shade` shows up because a handful of its functions are only exercised by gates — while
  `shade_pixel` runs on every pixel of every frame. Counting distinct module names in that listing produced "44 modules
  with no production consumer" against a previously computed **24**; the 44 was a parsing artifact and nearly went into
  `UNUSED.md`. Per-function bucket counts (`production` 137 / tests-only 168 / never 46) are what the tool reports;
  module-level claims need their own computation.
- **One render per output path.** Two `film_cut` runs pointed at the same `.y4m` interleave their frames into one file:
  ffmpeg then reports `Invalid data found when processing input`, the frame count looks wrong, and the file keeps
  **growing** after the job that "finished". The symptom points at the writer; the cause is two writers. Give every
  concurrent render its own path — and when a y4m will not demux, check `wc -c` twice before reading any code.
