# REF 20 — "When You Get Angry, You Age 1 Year" (@Stellan628605)

| field | value |
|---|---|
| url | https://x.com/stellan628605/status/2126996396918308958 |
| studied | 2026-11-29 21:30 UTC |
| posted | 2026-11-29 11:07 UTC |
| length | 138.18 s |
| raster | 1080x1920, 60 fps, 8,289 video frames |
| engagement at capture | **1,135 likes, 55 reposts, 70,956 views** — the biggest in the set |
| file | 125 MB |

## Measured edit

**74 cuts.** Mean shot **1.89 s**, median 1.73 s, min 0.19 s, **max 4.76 s** — and no long hold anywhere.

This is the same author as ref 16 (1.80 s mean, 73 cuts, 131 s), so Stellan has a signature: **fast, dense,
democratic cutting** with essentially no held shots. It is the opposite of ref 17 (7.7 s mean, 16.8 s max) and
ref 19 (3.5 s mean, 12.8 s max). Loudness −13.7 LUFS, consistent with the set's −10.6 to −16.7 band.

## What it looks like

- **Blocky Roblox-grade bodies with TEXTURED clothing.** The heads are plain blocks, but the torsos carry printed
  textures — a floral dress, a graduation gown, a plaid shirt, an orange jumpsuit. That single difference does more
  for "these are people" than any amount of face detail.
- **Dense suburban sets**: clapboard houses with lawns and hedges, a brick wall, a park playground with a wooden
  fort, umbrellas, a red **"FAMILY PICNIC"** banner — in-world signage doing the work a caption would otherwise do.
- **Props carry the premise**: a cane, a walker, a bucket. Ageing is shown by hair colour (orange → grey → white)
  and by the aid the character leans on, not by a line of narration.
- **Captions are lowercase single words** — `you`, `very`, `time`, `cane`, `loading`, `step` — small white type
  with a black outline in the lower third. They read as the narration stuttering past, not as subtitles.
- **Composition**: medium-wide, characters in a row, faces in the top third, environment filling the rest.

## Where our engine already matches

- blocky characters, hard cuts, one-word captions, in-world panels and tags, props that change state per shot
  (the hydrant's cap, the stop sign's shape, the centre line's colour).

## Where it does not (and what to do first)

| gap | cheapest fix in this engine |
|---|---|
| flat-coloured clothing | put a **pattern tile** on the torso box instead of a flat tint — `tex_quad_uv` already samples a tile; a 32x32 plaid or floral would read at 540 px |
| sparse sets | a house block with a door and two windows, a hedge row, a lawn quad: four new primitives, all `box_quads` |
| no props that change | we have this (`film_set_hydrant`, `film_set_signmode`, `film_set_centre`) — use it more often |
| cut rate | our why-films run 3.4 s mean; a **dense pass** at 1.9 s mean is a different edit, not a different film |

## What not to copy

The subject and the premise. "You age a year when you're angry" is their story; ours are the street's.
