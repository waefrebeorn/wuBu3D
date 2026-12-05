# Reference study: two 140 s / 78 s Roblox-story shorts (`@_robloxstories`, `@gracepeter89128`)

Both are 480x852, 30 fps. Sampled as contact sheets at one frame per 2 s and read by eye, not by metric.

## What both do that this engine does not

**1. The film is a montage of places, not a scene.**
Reference 1 visits nine or more sets in 140 s — cathedral corridor, dust yard, beach at sunset, stained-glass chapel,
classroom with a blackboard, packed assembly hall, stadium, fountain plaza, night bedroom, ruined ground. Reference 2
visits ten in 78 s: a back room with a weighing scale, a night shopfront, a beach and a pool, a stadium bench, a dinner
table, a lake dock, a bedroom, a surgery room, a shop whose sign reads "We buy Sundays", a night street with bicycles.
`twobit.json` says `set: 5` on all sixteen shots. The engine can build the other sets; the document never asks. **The cut
between places is most of the energy in both references and none of the energy in ours.**

**2. Props carry the story, and the camera goes to them.**
A scale labelled HAPPINESS with a coin slot and a dial; a clipboard whose table reads YEAR 2025 · $OLD down the page; a
framed photograph with a glossy reflection; a register with a brass bell. Each is given its own close shot — object at
centre, character out of focus or absent. Our props are scenery. In these films a prop is a character with one line.

**3. Light is practical and specific.**
Reference 1: low warm sun, bloom, visible shafts through windows, dust, sparks. Reference 2: night interiors lit by lamp
pools and neon windows, heavy vignette, blue grade with warm practicals as the only bright thing. Our frames are flat
daylight on all surfaces, which is why they read as a test render rather than a photograph of a place.

**4. Faces are the acting.**
Both casts have large eyes with visible lids and brows that slant, and a small mouth that changes shape. The performance is
eyebrows and head turns, not limb motion. Ours has two dots and a slot on a yellow block; the rig can move the head and
the body, and the face is not wired to anything.

**5. One word per shot, and the punctuation is the rhythm.**
White sans in reference 2 lower-middle, gold serif in reference 1 centred, one word per shot, commas and full stops kept
("happiest" / "a counter." / "here." / "one" / "take" / "groceries" / "The city is" / "wall."). The film is a sentence
handed over a word at a time, and the shot changes when the word lands. Our caption system already does one word per shot
in a white sans at 0.865 — that part is right.

**6. Crowds and background bodies.**
A hall of dozens, stands full of spectators, a family around a table. Even reference 2's quiet shots have a second or
third body. Every shot of ours is two men, which is the single largest reason ours looks like a rig test.

## Concrete gaps, in the order that would change the picture most

1. **Set variety** — data only. Author `set:` per beat across at least five distinct sets in one film. Nothing in the
   engine blocks this today.
2. **Practical + directional light with bloom and vignette** — post/lighting work. Without it no set reads as a place.
3. **A crowd primitive** — many low-detail bodies placed around the set, so a frame has a world in it.
4. **Face channels** — brow slant, lid height, mouth shape driven by the same envelope that already opens the mouth.
5. **Prop close-ups** — a shot whose subject is an object: camera to the prop, cast out of frame.

Ordering matters: 1 and 2 change every frame; 3 and 4 change what the frame can say; 5 is the cheapest and most
reference-like once 2 exists.
