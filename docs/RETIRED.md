# Retired: `legacy/`

`legacy/render2.c` (559 lines) and `legacy/sim3.c` (529 lines) are **gone from the tree**. They were never built, never
included by anything, and every capability in them now has a module home or a gate. The last commit containing them is
**`2718398`** — `git show 2718398:legacy/render2.c` still gets them back if anyone wants to compare.

## Why this is a retirement and not a delete

The doctrine is *"we cannot have monolithic files"*, and these were the last two: 1,088 lines between them, a single TU
each, no header, no test, no build. Leaving them made the rule decorative — "no monoliths, except these two".

What made retirement safe was an audit, not an assumption. Grepping for `wubu_` against `wu_` proves nothing, so the
check was **by concept**, twenty of them, each against the whole of `src/`:

| concept | counterpart in `src/` |
|---|---|
| emissive | `wu_post.c`, `wu_frame.c` |
| bloom | `wu_post.c` |
| coc, dof | `wu_dof.c` |
| boids, collide | `wu_sim.c` |
| atlas | `wu_text.c` |
| capsule | `wu_mesh.c` |
| decal | `wu_render.c` |
| frustum | `wu_camera.c`, `wu_shade.c` |
| mblur | `wu_shutter.c` (sub-frame accumulation, not reprojection) |
| dither | `wu_shade.c` |
| grain, contrast | `wu_post.c`, `wu_frame.c`, `wu_ink.c` |
| ease | `wu_cartoon.c` |
| **fresnel** | **missing — reimplemented as `brdf_fresnel` in `wu_brdf`** |
| **ggx** | **missing — reimplemented as `brdf_ggx_d` in `wu_brdf`** |
| **catmull, bezier** | **missing — reimplemented as `catmull_rom`/`bezier3` in `wu_math`** |

The four gaps were reimplemented **from** the legacy code rather than moved out of it: read, then written fresh against
the module's own conventions, with gates that can fail (the GGX integral and peak, the C1 property, the pass-through
property). That is the SLERM move — the work is a reference, not a dependency.

## What was NOT verified

The twenty concepts above were each checked against the tree. The remaining functions were **not** compared one by one
for behavioural equivalence — a name that has no obvious concept match could still be unique, and that risk is real. It
is accepted here because the files were unbuilt and unreferenced, so nothing that ships depended on them; if a
capability turns out to be missing later, `git show 2718398:legacy/render2.c` is one command away.

## The gate that keeps it retired

`tools/size_gate.py` (in `make check`) fails on any hand-written file over **600 lines** across `src/`, `tools/`, `wua/`
and `wet/`, prints the largest either way, and treats a reappearing `legacy/` like any other file. Proven by writing a
700-line file and watching it report `OVER: 100 past the limit`.
