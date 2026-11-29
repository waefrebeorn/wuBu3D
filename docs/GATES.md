# GATES — what each one opens, and whether it has been shown able to fail

Written after two gates reported clean while a duplicate 609-line host implementation sat in a directory they never
opened. **The question to ask of a passing gate is not "is it right" but "what does it read"** — both defects were
file-list defects, and both looked like green ticks.

| gate | opens | count | negative control |
|---|---|---|---|
| `pedantic` | `src/*.c` `tools/*.c` `wua/*.c` `wet/*.c` | **145 TUs** | injected a GNU braced-group into `tools/film_sets.c` → `FAIL`, naming file:line |
| `header_check` | **every** `src/*.h` | 54 | a header using `M4` without including `wu_math.h` → `FAIL`, "needs #include" |
| `size_gate` | `src` `tools` `wua` `wet`, `*.c` and `*.h`, limit 600 | 149 files | padded `film_sets.c` to 872 lines → `FAIL`, "272 past the limit" |
| `test_census` | `src/wu_tests*.c` | 47 functions | added an uncalled `wu_test_zz_orphan` → `FAIL`, "NOT RUN" |
| `include_check` | each project `#include` in `src/*.c`, proven by deleting it and compiling | 54 includes | the proof **is** the control: a finding means the file compiles without it |
| `alloc_check` | every `frame_alloc(&x)` / `frame_release(&x)` pair, per function, in `src` `tools` `wua` `wet` | 554 functions | proven by a real leak: a slice that took the release with it made an unrelated glow check fail |
| `dead_modules` | `usage_audit` module rollup vs `docs/dead_modules.baseline` | 15 of 50 | both directions proven: a new orphan module → FAIL; a live module added to the baseline → FAIL |
| `host_gate` | builds `wua/` host, runs it | 26 checks | (build failure is its own control: the binary must link) |
| `abi_gate` | `libwu3d.so` dynamic symbol table, via `dlopen` + `dlsym` | 14 exported of 15 dyn syms | if a name is missing or localised, `dlsym` returns NULL and the probe fails |
| `lua_gate` | C record vs Wua script, byte compare | 51,094,467 B | proven twice: a shot whose exposure drifted → mismatch; and removing the `sky_*` binding keys (item 17) → same mismatch |
| `film_sky_gate` | the per-shot `FilmSky` reaches the picture, vs a build with the call compiled out | 34,884 px, 154 disc | the control is a second binary (`-DWU_FILM_NO_SKY`): it prints no count and a different frame hash, so the gate fails if the pass is disconnected |
| `wet_gate` | `.wet` applet vs `examples/film.lua` | 6.40 s / 6.00 s | proven earlier: applet must track an edited script |
| `flags_gate` | 8 picture-changing flags vs a baseline hash | 8 flags | proven here: `spec` staged in a stale `film_lua` → `FAIL` until the binary was rebuilt |
| `dupcheck` | `src/*.c` `src/*.h` `wua/*.c` `wua/*.h` | 485 functions / 131 files | found **47** real findings the moment `wua/` was added |

## Holes this audit closed
- **`pedantic` covered 72 of 99 units** — `tools/` (21 files, including the film host and the set builder, the two most
  edited files in the tree) had never been warning-checked. Zero warnings existed; nobody had looked.
- **`header_check` globbed `wu_*.h`** and therefore never opened `wuapi.h`, the one header carrying the .NET P/Invoke
  contract.
- **`dupcheck` globbed `src/wu_*.c`** — so it could not see `wua/`, where an entire second host implementation lived.

## Still unproven
`host_gate`, `lua_gate` and `wet_gate` have been seen to fail for real reasons in earlier work, but not from a
deliberately injected fault in this pass. Their controls are recorded above as "proven earlier" rather than "proven here":
that distinction is the whole point of the table.
