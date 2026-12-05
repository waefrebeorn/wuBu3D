# Hair was placed against a head that was not the one built

## Symptom
Every close-up showed a black band across the brow with bare skull above it — a balding man in a headband. Three separate
attempts to raise the cap moved the artefact without removing it, and the last one left a bright sliver of skull along the
top edge.

## Cause
The skull is built in `cast_build_body` as:

```c
mk_rbox(m, v3(o.x, hcy, o.z), v3(hw, hh, hdp), 0.26f * hh, 7, ...);
```

so its top face is at `hcy + hh`, and `hh` is **0.30 u**. `build_hair` had its own copy of the head: `top = hcy + 0.15f * u`.
The cap was therefore placed exactly one half-head below the crown — 15 cm — and the exposed skull above it read as a
bald crown with a band under it. Raising the cap in small steps could not fix it because the error was half a head, not a
few pixels.

## Fix
`build_hair(m, o, u, hcy, hh, hair)` — the skull's centre **and** its half-height are passed from the call that builds the
skull, and the cap derives `top = hcy + hh`. Nothing in the hair builder knows the head's size any more.

## The rule this file keeps breaking
A builder must not reconstruct a dimension from its own constants. It takes the centre and the extent from whoever built
the mesh:

- torso: `mk_torso` takes half-extents; the call passed a full width, so every body was twice as wide as authored
  (`BODY_EXTENTS.md`), which in turn invalidated nine arm offsets tuned against the wrong face plane.
- head: `build_face` used `hh 0.28` and derived its own centre 1.63 while the skull is centred at 1.76 — the face was
  13 cm low and sized for a head that does not exist.
- hair: `top = hcy + 0.15` against a skull whose half-height is 0.30.

Three of the loudest "this looks wrong" complaints in this project came from one habit: a number believed instead of
measured. When a dimension is needed in a second place, pass it through, or print it first.
