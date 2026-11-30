# REF 21 — "Future Devil" (@Stellan628605)

| field | value |
|---|---|
| url | https://x.com/stellan628605/status/2126998793040310368 |
| studied | 2026-11-30 |
| length | 157.57 s |
| raster | 1080x1920, 60 fps, 9,455 video frames |
| engagement | **4,579 likes, 142 reposts, 156,203 views** — the biggest in the set by an order of magnitude |
| file | 108 MB |

## What the pictures say

This is the quality bar. My frames are correct; these are *designed*.

1. **Cloth is printed, not tinted.** A quilted jacket, a checked shirt, a plaid tunic — visible weave and check at
   screen size. A flat-tinted torso is the single biggest reason my characters read as toys.
2. **Hair is built, not capped.** Layered ginger curls with a fringe and separate locks catching light; a purple bob
   with a cut edge. One box on the skull cannot do this.
3. **Faces carry emotion.** The 110 s frame is a crying face — brows angled up and in, mouth open and drawn down,
   tears under the eyes. Expression is geometry plus brow angle, and I have only the neutral set.
4. **Light has a colour and a direction.** A blue night street with a lit window; a warm orange interior with
   shelves in shadow; a red-lit bar. Nothing is neutral daylight, which is exactly what my street films are.
5. **Sets are dressed to the frame edge.** A bookshelf packed with individual spine-coloured books, a library table
   with stacked volumes, a bar counter with stools and bottles. Density reads as production value more than
   resolution does.
6. **Props do the storytelling.** A soup bowl, a book, a bundle carried over the shoulder.
7. **Captions stay out of the way** — small white words, bottom centre, one or two at a time.

## What it costs to get there, in this engine

| gap | what it needs |
|---|---|
| printed cloth | **done**: `mk_torso` pushes the shirt front as a 6x5 grid of abutting quads in two shades — check without a texture pipeline, and no coplanar pair to z-fight |
| hair with locks | extend `build_hair` into named styles (curls, bob, fringe) — it is already 12 boxes, they are just in one cluster |
| emotional faces | a brow angle and a mouth shape per beat; the eyes/brows/mouth boxes exist, the poses do not |
| coloured light | the city rig is daylight-neutral; a night/interior rig with a colour cast is a second branch, like `WU_SET_WOODS` |
| dense props | books, stools, bottles, shelves — boxes and discs, all of which this engine already draws |

## What not to copy

Their story. "Future Devil" is an original narrative with its own characters; the street films are about the street.
Borrow the production value, never the plot.
