# Opaque structs — the rule, the measurement, and the one exemption

**The rule: handles are opaque, values are open.**

A type with a `X *x_new(...)` constructor is a *handle* — callers hold a pointer and call functions. Its definition
belongs in the `.c`, so the header cannot become a place where every caller reaches in.

A type like `Frame` (pixels, G-buffer, lights) or `V3` is a *value* — callers index its fields on every pixel of every
frame. Hiding those behind accessors costs indirection in the hottest loop in the engine and buys nothing, because the
data is not a secret: it is the interface.

Measured state: **11 heap-constructed types, all opaque; 50 value types open by design.**

## Why the measurement is a rule and not a count

The obvious metric — "how many sites read each struct's fields?" — does not survive contact with real code. `Cloth` has
fields named `x`, `y`, `z`; counting `\.x` across the tree reports **405 accesses in 50 files**, including files that
have never heard of cloth. `ParticleSystem` scored 213 the same way. A number produced by that count is noise dressed as
evidence, and it is the third measurement this project has caught lying (see also `dupcheck`'s missing directory and the
`nav` module count).

So the gate checks the one property that is decidable from a header alone: **a type that has a constructor must not
expose its fields**. `tools/opaque_check.py`, run by `make check`.

## The exemption, printed on every run

`Scene` is `{ Node *root; int count; }` and has `scene_new`. It stays open, and the header says why:

> Node is already the public tree type, so hiding its two structural fields would mean 79 accessor call sites for nothing.

The exemption is a marker in the header (`wu-opaque-exempt: <reason>`), and the gate **prints it every run** rather than
skipping quietly. An exemption you cannot see is indistinguishable from a hole.

## Negative controls this gate has actually failed

Three, and the first two are the interesting ones:

1. Adding `Frame *frame_create_probe(...)` — **passed**, because detection keyed on the `_new` suffix. A gate defeated by
   a naming convention is defeated by the first person who names things differently.
2. Re-run with any-returning-pointer detection — **still passed**, because the typedef regex matched only
   `typedef struct { ... } Name;` and missed `typedef struct Tag { ... } Name;`, which is how `Frame` is declared.
3. After both fixes — **failed correctly**: `Frame: has a constructor and 26 fields exposed in wu_frame.h`, then passed
   again on revert.

## Already opaque, for reference

`WuCut`, `WuFilm`, `WuRig`, `WuSheet`, `WuMix`, `WuDelay`, `WuVerb`, `Grade`, `FilmSets`, `Wu` (the ABI handle),
plus the engine-internal `Engine`.
