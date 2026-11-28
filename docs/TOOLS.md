# Tools that decide things

Every entry here answers a question the engine cannot answer about itself. They are gates, not demos: each one either
prints a number that can be argued with or exits non-zero when the claim fails. The older `demo_*.py` and `verify_*.py`
files are verification scripts from earlier phases; the list below is what the current work stands on.

Run them from the repository root. Every C tool links the engine directly:

```sh
SRC=$(ls src/wu_*.c | grep -v -e wu_main.c -e wu_tests)
gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/<tool> tools/<tool>.c $SRC -lm
```

| tool | the question it answers | the number it prints |
|---|---|---|
| `raster_ref.c` | did an inner-loop change alter the image? | FNV hash of the pixels + covered count; **`4b769e2962d17153`, 282,478 px** is the baseline |
| `tilebench.c` | is the frame raster or shader? does threading help? | `--decompose` interleaves three configurations in one process and reports raster / +shade / +fog |
| `shadebench.c` | is the per-pixel cost the shader or the G-buffer? | `shade_pixel` alone in ns/px, with `--lights=` and `--fog=` to subtract parts |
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
