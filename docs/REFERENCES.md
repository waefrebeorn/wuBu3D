# References — what was sent, what it is, what is adoptable

## "Our Mountains Stood Up" — @brooklyn9_84, 2026-11-30, 150 s, 1080×1440 (3:4)

**What it is.** Giants are the landscape. A village of blocky people lives on and around them: a ladder climbs into a
giant's ear, a timber village sits at a giant's feet, a canal runs past a giant's jaw. The "mountains" of the title are
the bodies. 5,905 likes, hard cuts, no dialogue.

**How it is made.** Two rendering languages hard-cut together:

- **Macro**: skin with real pores, earwax, nose hair, eyelashes, veins — photographic or photogrammetry-grade surfaces,
  lit by sky. The camera is centimetres from the surface, so a pore is a building-sized hole.
- **Blocky**: the tiny people are voxel/box avatars (the same family as our rig) with flat colours, ~40 px tall in wide
  shots, 3 px in macro shots, climbing ladders and hauling timber.

**Grammar worth stealing, in order of value to us:**

1. **Scale is the joke, and the camera is the proof.** The same object is a landscape in one shot and a limb in the next.
   The cut is only legible because the shapes rhyme: hair braid = mountain ridge, ear = cave mouth.
2. **One word per beat.** Captions are single words — `oldest`, `she`, `cloud`, `only`, `and`, `hammer`, `lady`,
   `walked`, `way`, `in`, `miller` — each held ~1–2 s, cut on the word, never a phrase. The sentence is assembled by the
   edit, so the viewer's eye never has to re-read a line.
3. **Caption style**: heavy sans, yellow fill (approx #FFD400), 1.5 px black outline, lower-third, centred, never over a
   face.
4. **No establishing shot.** The geography is learned from three hard cuts. Nothing is explained.
5. **Sound of the edit**: cut lands on the word, not on the action.

**What we do NOT take from it:** the macro photographic skin. Our renderer is a CPU rasteriser with no texture budget and
a deliberately flat surface language; a pore-level face would be a different engine. The *scale contrast* can still be
done with our own blocks — a giant built from the same box vocabulary at 20× scale reads correctly and stays in style.

**Adoptable here, now:** word-at-a-time captions (point 2 and 3). Our film currently sets whole phrases in one card, which
is why a viewer reads a line instead of watching a cut. Chunking the existing caption strings into 1–2 word cards on the
shot's beat is a code change in the caption pass, not a new asset.

## "Everyone's Footprints GLOW At Night" — @_RobloxStories, 2026-11-30, 138 s, 576×1024 (9:16)

**What it is.** The same technical family as our film: blocky Roblox-style avatars in a night street, but with an
emissive world — footprints and handprints glow cyan, later red, and the glow paints the pavement, the doorframes and the
characters. Ends with spindly "creatures" standing in red light.

**What is exactly like us, and confirms a choice:** single-word captions in heavy sans, yellow fill, black outline,
lower-third — `night`, `one`, `house`, `know`, `change`, `creatures`. One word per beat, cut on the word. This is the
second independent reference using that grammar and it is now the house style.

**Technique worth stealing, in order:**

1. **Emissive marks on the ground as the light source.** The glow is not a post effect floating over the pavement: the
   footprint decal is emissive, and the pavement's colour comes from it. Our engine has a bloom pass and a deferred
   G-buffer with albedo, so an emissive decal layer that also brightens the surface under it is the honest version.
2. **Night palette = one saturated hue plus deep blue.** Each shot carries a single saturated accent (cyan, red, magenta)
   against a blue-black ambient, rather than filling the dark with many colours. This is the cheapest way to make a night
   frame read as designed.
3. **Long low shadows.** The key is near the ground and far to one side, so shadows stretch across frame and the ground
   plane stays visible.
4. **Interiors exist.** One shot is a hallway with a striped runner and a wardrobe; the film cuts exterior to interior
   without an establishing shot, exactly like the mountains piece.

**Adoptable here, now:** (a) one-word captions — being implemented in `tools/film2_build.py`; (b) an emissive ground-decal
pass for night shots, where the decal contributes to the surface colour, not just an overlay; (c) the single-accent night
palette: pick one saturated hue per night shot and let everything else sit in the blue.

## "Only Their Boots Come Back" — @brooklyn9_84, 2026-12-01, 132 s, 1080×1440 (3:4)

Same creator as the mountains piece, same grammar, different world: a medieval village under a storm, giant stone statues
of the villagers standing on plinths, lightning striking a tower, a crowd on a bridge.

**Technique, in order of stealability:**

1. **God rays as geometry, not post.** Visible shafts fan from behind the statues and from the storm break — each shaft is
   a hard-edged cone of light density, not a soft glow. On a CPU rasteriser this is a cheap cone with additive blending and
   a fade toward the camera, and it does more for scale than any amount of detail.
2. **Lightning as a polyline**, bright core plus a bloom halo, branching twice at most. Three segments per branch reads as
   lightning; more reads as a scribble.
3. **Stone as a material, not a colour**: statues are the same blocky rig in a grey with a darker crevice tone and no
   specular — the silhouette stays identical to the living characters, which is what makes "these are us" land.
4. **Low-angle hero framing** on the statues: camera at knee height looking up, horizon low in frame.
5. **Captions again**: one word, yellow fill, black outline, lower third — `war`, `storm`, `crack`, `not`, `fake`, `a`, `out`.
   Third reference in a row with identical caption grammar. It is the house style; no more debate.

**Adoptable here:** additive god-ray cones for any exterior hero shot; lightning polyline with bloom; a stone material
variant of the cast (same mesh, grey albedo, no specular) for statues and monuments in the town.

---

## 2026-12-01 — "In this town, on the first day of every month, cows start dancing" (Divine Ishimwe, X, #robloxstories)

The hook is one sentence and it contains all four things in order: **a place** ("this town"), **a rule with a clock**
("the first day of every month"), **an absurd subject** ("cows"), and **an action that breaks the rule** ("start
dancing"). 30 likes, 3 replies. Our film2 hook — "At 9:14 I stopped walking." — is the same shape with the clock first,
which is why it works; the difference is that this one's absurd subject is not a person.

What it asks of the engine, and what it does not:

1. **A non-human cast.** Every rig in this tree is a person: torso, two arms, two legs, a head with a face. A cow is a
   body on four legs with a head that is mostly muzzle, and none of the cast's proportions transfer. This is the first
   reference that needs a *creature* builder rather than a pose of the human one.
2. **A mass event, cheaply.** The joke is not one dancing cow, it is a town of them, so the creature has to be cheap
   enough to draw eight or ten times in one frame — boxes and one gait cycle, not a skinned mesh.
3. **The clock is diegetic.** "First day of every month" is stated once and never shown; the caption grammar carries it.
   Same lesson as every other reference: one word, yellow fill, black outline.

**Adoptable here:** a box critter (body, four legs, neck, muzzle, horns, tail) with a shared walk and a shared
"dance" cycle, drawn through the same cast path as the crowd so it inherits contact shadows and occlusion; and the
four-part hook (place, clock, subject, break) as the generator's opening beat shape.

## 2026-12-01 — a Roblox-Blender animation skill: 5 seconds cut into 4 shots (Shlcy, X, @CY160909)

A Chinese-language post describing a skill that does writer, script review, art direction and cinematography in order.
The worked example is the useful part: **a 5-second opening is split into 4 shots**, each with a stated duration and a
stated reason for the cut. 1.25 s a shot.

That is a number this tree can be measured against, and measured it was (`tools/pace.c`, which reads the shot table
out of the generated header):

    film2   23 shots, 59.720 s, mean 2.597 s, median 2.700 s, longest 4.740 s, 6 over 3 s
    why     17 shots, 58.260 s, mean 3.427 s, median 3.520 s, longest 5.660 s, 9 over 3 s
    toon    15 shots, 47.121 s, mean 3.141 s, median 3.000 s, longest 5.830 s, 7 over 3 s
    film10  12 shots, 46.740 s, mean 3.895 s, median 3.700 s, longest 5.980 s, 12 over 3 s

Every film in the tree cuts at half to a third of the reference rate, and every one of them holds a single frame for
four to six seconds somewhere. The reference is not a different genre: it is the same vertical, the same boxy cast,
the same caption grammar. It is cut faster because a hold that long stops being a shot and becomes a pause for the
viewer to leave on.

**Adoptable here:** a hold limit in the generator. A beat that runs past 3 s gets cut into two shots at its own
midpoint, the second one taking the next class from the ladder, so a long beat becomes a long *sequence* instead of a
long freeze. The reason-per-cut is the other half: our table carries a framing class and no why, and the reference
carries the why.
