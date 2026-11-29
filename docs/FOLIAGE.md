# Foliage, for a blocky woodland

What the low-poly and forest-art literature says, and what each rule changed in `film_sets.c`. Gathered rather than
invented, because the first canopy was three big boxes and read as a slab.

## 1. Foliage is silhouette, not surface

Eastshade's forest notes: "I don't think it's an exaggeration to say foliage textures are 90% silhouette. Spend all your
texture creation time iterating on the silhouette." PolyMason's guide frames the same thing as a budget: get the outline
right with as few triangles as possible, then spend what's left on the canopy.

**In the engine:** the canopy went from 3 large boxes to 5 smaller lumps *spaced so sky shows between them*. A hard edge on a
big box is the thing the eye picks out; several smaller masses break it with no texture at all.

## 2. Two greens, alternated between lumps — never mixed inside one

Same source. A canopy built from four near-identical greens averages into one mass at any distance.

**In the engine:** exactly two greens (`74/124/60` and `58/102/46`), alternating by lump index.

## 3. Not every tree needs a canopy

Eastshade and Phosphor Games both: in dense forest the canopy is already full, so extra trees with leaves cost thousands of
triangles and change nothing. Bare trunks between the full trees add density for a fraction of the cost and improve the
illusion of depth. Phosphor: "these foliage-free trees do three different things: they fill in areas between the
leaf-having trees, they create the illusion of a densely packed forest without piling geometry on top of each other, and
they reduce polycount."

**In the engine:** the 30-instance treeline (15–36 m out) now draws `s->bare` — a trunk only — instead of the full tree.

## What this does not fix

The canopy is still boxy up close, which is a style choice the reference shares; and the grass shows banding where the
ground strips meet, which is a UV/mapping problem in the floor strips and not a foliage one.

## Sources

- PolyMason, *How to make low poly trees for games* — https://polymason.com/guides/how-to-make-low-poly-trees
- Eastshade Studios, *Art Tips for Building Forests* — https://www.eastshade.com/art-tips-for-building-forests/
- Phosphor Games, *Creating Dense Foliage in VR, Part 2* — https://www.phosphorgames.com/post/creating-dense-foliage-in-vr-part-2
