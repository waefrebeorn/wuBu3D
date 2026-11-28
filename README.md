# WuBu3D

**A C11 renderer and film assembler. A film is data, and the picture and the sound come from the same data.**

No GPU, no engine dependency, no scripting required: `src/` is 50 modules of C11 and links against `libm`. The
scripting hosts that exist (Lua, and a .WET applet) drive the same C core rather than reimplementing it.

The claim is small enough to check in a minute:

```bash
make wu3d && ./wu3d          # 362 assertions, 0 failed, no warnings with -Wall -Wextra
```

---

## A film is a shot record

A shot names a set, a camera and a sound cue. The list of shots *is* the edit:

```c
WuFilm *f = film_new(8, 24.0f);
FilmShot s = {0};
s.set = WU_SET_SIGN; s.cue = WU_CUE_THUD; s.cue_gain = 0.85f;
/* camera and lens go here */
film_add(f, 1.2f, 2, &s);        /* 1.2 s, on twos */
```

`film_at(t)` answers *which shot, which frame, did the frame change*. `wu_cut` owns time — boundaries, durations,
on-twos quantisation — and `wu_film` owns content. There is one set of durations, so the soundtrack cannot drift from
the picture when a shot is re-timed.

```bash
gcc -O2 -std=c11 -Isrc -o /tmp/film_cut tools/film_cut.c src/wu_*.c -lm
/tmp/film_cut /tmp/f.y4m /tmp/f.wav    # 3 shots, 4.000 s, 96 frames, 82 of them new updates
```

Three ways to declare the same record, all driving the same C core:

| host | source | run |
|---|---|---|
| C | `tools/film_cut.c` | `/tmp/film_cut out.y4m out.wav` |
| Lua (Wua) | `examples/film.lua` | `make host && ./wu3d_host examples/film.lua` |
| .WET applet | `wet/film.wet` | `make wet && ./wu3d_wet wet/film.wet` |

---

## What is measured

Every number below is asserted in the suite or printed by the program that produces it.

| what | number |
|---|---|
| assertions | **362 passing, 0 failing**, no warnings under `-Wall -Wextra` |
| modules / public functions | 50 / 311 — no hand-written file over 530 lines |
| a film from a record | 3 shots, **4.000000 s**, 96 frames, **82 drawn / 14 held** on twos |
| the hold costs nothing | hold vs `--no-hold`: **byte-identical streams**, 8636 ms vs 9841 ms |
| synthesised sound, no sample library | thud + whoosh + tick through a delay and an 8-line FDN → **−22.6 dB mean, −1.3 dB peak** |
| the reverb's own claim | reports RT60 **1.50 s**, measures **1.35 s** from its impulse response |
| text | frame caption and in-world tile byte-identical, **38,577 ink px** each |
| an assembled frame | mean luminance **97.4** over **91 %** of pixels, byte-identical when built twice |

---

## How this is built, and what it means for you

Two rules run through the tree, and both exist because of defects that shipped green:

> **A gate that passes with and without the fix is not a gate.**
> **A number can pass while the image is wrong — render it and look at it.**

`docs/DEFECTS.md` is the register: sixteen defects found by *looking*, each with why the tests missed it and the gate
that now catches it. They were not typos — they were silent fallbacks (an ambient constant standing in for a light rig
that had never once been set; a forward draw on a deferred frame whose pixels were then overwritten from an empty
buffer) and untested assemblies. The suite ends with an assembled-frame gate for exactly that reason.

Three counters turn preconditions into observable failures instead of comments nobody reads:

| counter | fires when |
|---|---|
| `draw_path_warnings()` | a mesh is drawn on the wrong path for its frame |
| `mix_rate_mismatches()` | a clip's sample rate differs from the mix's — refused, not played fast |
| `film_cue_truncations()` | a cue outlives its shot and is faded at the edge |

---

## Layout

```
src/        50 C11 modules, one subject each (film, cut, texture, glow, audio, dsp, space, ramp, ink, …)
tools/      probes and demos: film_cut, sfx_sheet, ramp_sheet, glow_sheet, card_sheet, inventory
wua/        the Lua host, split into engine / bindings / tests / main
wet/        the .WET applet host: an editor over the film record
examples/   film.lua — the edit as a script
docs/       STEPLOG, DEFECTS, STYLE_STELLAN, RESEARCH_100, ENGINE_INVENTORY, MIGRATION
renders/    NOT in the repository — the tools write here on your machine
```

`make wu3d` builds the suite. `make host` builds the Lua host (fetches Wua). `make wet` builds the applet host
(fetches WET and links the same Wua — one VM in the tree). Nothing else is required.

---

## Status, honestly

**Working:** rendering, the film record, on-twos holds, synthesised sound design, delay and FDN reverb, text and
in-world signage, emissive surfaces, audio mixing with rate checking, three scripting hosts.

**Not done:** there is no way to author a light rig from data — `f->lights[]` is filled by hand at each call site,
which is the gap the register's entry 6 came from. Colour space is documented as entry 12 and *not* gated: a
double-gamma image passes the luminance band because it is only grossly wrong. Meshes and the deferred G-buffer agree
(entry 7), but only because there are now two entry points and a counter — the API still lets you choose the wrong one.

## Licence

MIT for this code. The ~ WuBu ~ name and doctrine belong to WaefreBeorn.

> "to slerm is to raise the floor standards, do not feel bad you are on here, understand that time
> marches forward, do not become a boomer"
