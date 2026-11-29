# FILM 6 — "Why Stop Signs Are Eight-Sided"

Sources: Wikipedia *Stop sign* §History (accessed 2026-11-29), which cites Slate (Vanderbilt, 2010) for the 1914
origin, the AASHO 1922 standardisation, and the 1954 revision to the 1948 MUTCD.

## Checked facts

- **1914, Detroit**: police sergeant Harold "Harry" Jackson, working a busy intersection, took a rectangular
  piece of plywood, **cut the corners off** to give it a distinct shape, and wrote STOP on it.
- **1915**: stop signs adopted across Michigan.
- **1922**: a rural-dominated committee backed by AASHO met to standardise the sign and **chose the octagon**.
  The stated reason: *the unique eight-sided shape lets a driver facing the BACK of the sign know that oncoming
  drivers have a stop sign*, so it cannot be confused with any other sign.
- The committee's own formula: *"The shape of the sign will indicate what it will mean."*
- US stop signs were **yellow from 1927 until 1954**; red came with the 1954 revision of the MUTCD.
- Retro-reflective sheeting was first required by the 1948 MUTCD; the sign's bottom is set 2½ ft above the road
  crown.

## The answer, in one line

The shape is the message: **eight sides is a silhouette no other sign has, so you can read a stop sign from
behind, at speed, without reading a word.**

## Beats (one-word captions)

1. `Behind` — "You are looking at the back of a stop sign."
2. `Shape` — "You still know what it is. That is the whole design."
3. `1914` — "Detroit, 1914. A police sergeant with a piece of plywood."
4. `Corners` — "He cut the corners off, so it would not look like anything else."
5. `1922` — "In 1922 a committee had to standardise it."
6. `Eight` — "They chose eight sides — a shape nothing else uses."
7. `Back` — "So from behind, a stop sign is still a stop sign."
8. `Yellow` — "And for thirty years, American ones were yellow."  (1927–1954)
9. `1954` — "Red came in 1954, with the manual that also required reflectors."
10. `Rule` — "'The shape of the sign will indicate what it will mean.'"
11. `Eight` — "Eight sides. Because the shape has to work when the words do not."

## Staging notes

- The proof is a **silhouette test**: show the back of the octagon, then the back of a square and a circle, and
  let the caption name them. The audience reads it instantly.
- The 1914 beat wants a **saw and a sheet of plywood**, not a meeting room — the story is one man making his
  job easier.
- The colour beat is the only place the film changes palette: warm yellow signage, then a red one.

## Engine needs

Nothing new: the city set has a sign post and `box_quads`/`disc_quads` can make an octagon (8-sided disc) and a
circle. The one addition is an **octagon** helper — `disc_quads(..., segs=8)` already produces one if the tile
is flat-coloured, which is exactly what a sign back is.
