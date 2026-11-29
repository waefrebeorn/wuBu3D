# FILM 5 — "Why Manhole Covers Are Round"

Verified against Wikipedia's *Manhole cover* §Shape (accessed 2026-11-29), which attributes the question's fame
to Microsoft's job-interview puzzle (Poundstone, *How Would You Move Mount Fuji?*, 2003).

## The claims, and whether they hold

| claim | status |
|---|---|
| A round cover cannot fall through its own circular opening; a square one can, inserted diagonally | **True by geometry** — any chord of a circle ≤ its diameter; a square's diagonal is √2 × its side |
| A Reuleaux triangle (or any curve of constant width) would also never fall in | **True**, and it is the interesting part: round is not the *only* answer |
| Round is chosen because it is easier to make | **True** — lathe-turned castings, no rotation needed to seat, can be rolled, quarter-turn locks |
| Same width means less material for a circle than a square | **True** — area of a circle inscribed in a square is π/4 ≈ 78.5% of it |
| Round tubes are the strongest shape against earth pressure | **True** as an engineering rule of thumb |
| "Cast iron covers weigh 45–135 kg" | **True** (Wikipedia; the weight keeps them seated in traffic) |

The film's *hook* is the Microsoft interview question. The film's *twist* is the Reuleaux triangle: the round
shape is not the only safe shape, it is the cheap one.

## Beats (one-word captions, ref 19 grammar)

1. `Interview` — "Microsoft used to ask this in job interviews."
2. `Why` — "Why are manhole covers round?"
3. `Circle` — "A round cover cannot fall into its own hole."
4. `Diagonal` — "A square one can. It goes in on the diagonal."
5. `Maths` — "Every line across a circle is shorter than the circle."
6. `Reuleaux` — "And a Reuleaux triangle works too — a shape of constant width."
7. `Cheap` — "Round is not the only safe answer. It is the cheap one."
8. `Lathe` — "You can turn a round casting on a lathe."
9. `Roll` — "You can roll it down the street."
10. `Turn` — "You can lock it with a quarter turn."
11. `Weight` — "And it is heavy enough that traffic will not lift it."
12. `Round` — "Round. Because it is the cheapest way to make a lid that cannot fall in."

## The shot that sells it

A square cover **tipping into its own hole** in three-quarter view, then a round cover **refusing** to — rotated
through several angles while it stays on top. Both need a disc primitive the engine does not have yet:
`mk_disc()` — a triangle fan, 24 segments, so the round cover is visibly round at 540 px.

## What to build

- `mk_disc(verts, n, cx, cy, r)` returning a fan, plus `disc_quad` drawing via `tex_tri`.
- A `WU_SET_HOLE` set: asphalt with a circular hole (a disc-shaped hole is a ring of quads), the square hole
  next to it, a curb, a lamp post, and a low camera that can sit at road level without filling the frame with
  white — the failure mode from film 2.
- The two covers as separate meshes so one can be animated into the hole across a shot.
