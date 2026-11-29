# Reference 12 — "He Lowered a Thousand Men Down His Wall" (@Jizelle_patriot)

1080x1920, 30 fps, **60.12 s**, 1,803 frames, 605 likes. Probed and framed: six frames at 1 s, 10 s, 23 s, 37 s, 50 s, 58 s.
Source: https://x.com/jizelle_patriot/status/2126706125932478967

## What it looks like

Not the boxy Roblox figure the rest of the set uses. This is a **stick-limbed style**: a rounded white head with a drawn face,
a thin dark body with a coloured tunic, and stick arms and legs, moving through a low-poly 3D world. The trope is the Trojan
horse, told with almost no animation budget:

- stone wall with ranks of identical tiny soldiers hanging from ropes
- a wooden horse in the desert at night, warm braziers, a thin moon
- three-shot gags: two generals and a small soldier under a red tent
- captions in white with a black outline, bottom-centre, a phrase at a time ("men in", "last arrow.", "them.", "nights")

## What is worth taking

1. **Crowds are the cheapest spectacle.** The ranks of soldiers are one small figure instance repeated in rows. At that size
   nothing but the silhouette reads, and the row spacing does all the work. This is the same trick as the bare-trunk treeline:
   repeat one cheap thing, let the count carry the scale.
2. **Night is a colour rule, not a light count.** Every frame is warm pools (torch, brazier, fire) inside a blue-grey field,
   with the sky only a shade above the ground. Our engine already has everything needed: a low sun replaced by a dim ambient
   with warm point lights, plus fog in blue.
3. **Captions do the storytelling.** The animation is barely moving in most shots; the phrase-at-a-time caption track is
   carrying the narrative. `film_desc_words` already builds exactly this kind of track.
4. **Stick limbs read as character at any size.** Our blocky six-box body needs hands and feet modelled; a stick figure needs
   a line. If a future character is needed at small scale or in quantity, a stick variant is far cheaper per instance.

## What it does not change

The build target for this project is still the 28-shot reference profile in `REF_SHOTLIST.md` — a blocky-interior look. This
short is a second style, useful for the night lighting rule and the crowd trick, not a replacement for the target.
