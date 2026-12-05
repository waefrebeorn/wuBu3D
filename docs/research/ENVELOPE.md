# The envelope that never reached the film

## Symptom
Nobody's mouth moved. `WU_DUMP_TIMELINE=1` printed `env 0.550` on every frame of every shot — the Python builder's flat
stand-in — while the header on disk contained a real measured envelope (1555 samples, 0.000 to 0.705).

## Two bugs, one cause
1. **`TOON_ENV_N` was written as a literal 1**, while the table below it was written with the real sample count. Two
   answers to "how long is the envelope": `sizeof` inside `env_at()` saw the truth, every guard that used the macro saw a
   single sample. `tools/filmc_emit.c` now emits the count from the same variable that sizes the table.
2. **The build threw the voice away.** `tools/%_script.h: films/%.json bin/filmc` ran `bin/filmc $< $@` — no `--words`,
   no `--voice`. So a header built by hand with the voice was silently regenerated without it by the next `make`, and the
   result is a film with no word track, a flat envelope, and mouths that never open. Nothing in the log said so.

## The fix
- `tools/filmc_build.sh` is now the build's only route from a document to a header. It looks for sidecar files —
  `vo/<film>_words.txt`, `vo/<film>_voice.wav`, `vo/<film>_seconds.txt` — and passes `--words`, `--voice`, `--seconds`
  when they exist. Films without them behave exactly as before.
- `filmc` prints `NO ENVELOPE (...)` instead of quietly filling 0.55 when the reader refuses a wav, and
  `WU_ENVDBG=1` prints what the reader accepted (offset, frame count, channels, rate).
- `WU_ENVDBG=1` in `toon.c` prints the table's first samples and its true length once per run.

## Evidence
After the fix, the same film reports `N=1555 first=1555 samples: 0.000 0.000 0.001 0.003` and the per-frame timeline
walks 0.000 → 0.283 → 0.705 across a line instead of holding 0.550 — the voice is now inside the film the renderer draws,
which is what drives both the mouth box and the body's talk pose.

## Do not
Do not regenerate a film header with a bare `filmc film.json out.h` and then judge the mouth or the captions: that header
has no voice in it. Use `make filmgen FILM=<name>`, which goes through the sidecars.
