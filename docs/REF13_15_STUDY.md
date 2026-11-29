# References 13, 14, 15 — three in one sitting

| # | title | author | canvas | rate | length | frames | likes |
|---|-------|--------|--------|------|--------|--------|-------|
| 13 | The Knocker Copies Your Voice | @Stellan628605 | 1080x1920 | 60 | 157.08 s | 9,423 | 509 |
| 14 | In This Town, There's A Giant Haystack… And One Golden Needle | @_RobloxStories | 576x1024 | 30 | 115.80 s | 3,473 | 226 |
| 15 | In the Town, everyone's Halo shows how good they are | @0xFrosteeze | 576x1024 | 30 | 152.18 s | 4,565 | 781 |

All three are longer than the target short (84 s) and all three are the same format: blocky Roblox avatars, a sentence broken
into two-or-three-word captions, one idea per clip.

## 13 — the horror beat, done with a silhouette

A boy at a red-lit door; a tall black creature with tendrils standing in the frame; snow; a suburban street; a hallway with a
red rug and a cracked blue door. The horror is carried entirely by **one all-black mesh**: no texture, no lighting detail,
just a silhouette in the shape of a person that is wrong at the edges.

That is the cheapest possible monster and it is worth naming as a technique: **a mesh with albedo 0 renders black under any
rig**, because every term multiplies by albedo. No unlit shader is needed to get a shadow creature.

## 14 — the crowd and the giant object

A haystack the size of a house, children in rows searching it, a Christmas scene, a parade. Two things do the work:
- **scale by proportion**: one enormous object next to normal-sized people says "giant" with no camera trick;
- **crowds are repetition**: a dozen identical blocky figures with different shirt colours, spaced in rows.

Daylight is saturated, the sky is blue with visible cloud, and the ground is a warm dirt path. Captions sit mid-frame, one or
two words at a time.

## 15 — polish, halos and interior lamps

A town called HALLOWELL: arched doorways, stone and brick, warm hanging lanterns, and characters whose **halo** — a thin disc
above the head — tells you their rank before anything is said. Close-ups with soft background, gold-trimmed uniforms.

Two transferable ideas:
- **the halo**: one primitive, above the head, colour-coded, and it carries a whole character sheet's worth of meaning;
- **a warm interior lamp against a cool wall** is the same lighting rule as reference 12's night, at room scale.

## What was tried and rejected, so it is not tried again

Clouds. Reference 14 has them and our woodland had a bare gradient sky, so seven flattened boxes were placed and rendered
three times: at 12 degrees they read as grey shelves running *through* the treeline; above the canopy they read as ceiling
beams, because a mesh's underside faces down, takes ground ambient, and comes out **darker than the sky** — and a cloud
darker than the sky is not a cloud. The engine has no emissive mesh and the woodland's 9 m canopies leave only a strip of
sky. Clouds belong in an OPEN set, where there is sky to put them against. Removed, with the reasoning left in
`tools/film_sets.c` where the code would have gone.

## What is worth building next, in order

1. **An open set** (field or town street): wide sky, ground plane, a few buildings, a crowd of instances. That is where
   references 14 and 15 live, and it is the set our target's exterior shots are missing.
2. **The halo** — a thin emissive-ish disc above the head, colour as identity. One primitive, large payoff.
3. **The silhouette creature** — a mesh at albedo 0. Already possible with today's shader; needs a set that wants a monster.
