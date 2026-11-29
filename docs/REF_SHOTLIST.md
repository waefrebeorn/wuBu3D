# The target video, shot by shot

*I Was His Present* — 1080x1920, 30 fps, 84.17 s, 28 shots. Frames at `docs/ref_sheets/`; one still per shot extracted at
the midpoint of each cut found by scene detection. This is the build spec: every row is something wuBu3D has to be able
to draw before a pixel comparison means anything.

## What the film is

A boy with orange curly hair has a birthday, goes into the woods with a bow, climbs a tree, falls, and the police come to
the house where his family is. Two interior setups, one exterior woodland, one street, one living room.

## Cast

| # | who | look |
|---|---|---|
| 1 | **Ryan** (protagonist) | orange curly hair, pale skin, white t-shirt + green trousers; variants: camo hoodie, green party hat |
| 2 | older man | brown hair, moustache, white t-shirt |
| 3 | woman | brown hair, white shirt with a flower decal |
| 4 | police officer | navy uniform, cap, badge, utility belt |

## Sets

| # | set | what is in it |
|---|---|---|
| A | bedroom / dorm | bunk bed with rails, dark walls, wooden door, magenta neon strip |
| B | interior room | window with daylight, pale walls, bed edge |
| C | woodland | grass ground, tall trunks, canopy, low branches, vine lattice fence |
| D | street | asphalt road, grass verge, white police car with a light bar, large two-storey house facade |
| E | living room | sofa, shelves with clutter, rug, warm interior light |

## Props

wrapped present (box + ribbon + bow), bow (archery), party hat, tree trunk with climbable branches.

## Shot list

| shot | t | set | subject / action | framing |
|---|---|---|---|---|
| 0 | 0.00–2.20 | A | Ryan standing, white tee | medium, eye level |
| 1 | 2.20–3.37 | B | Ryan with party hat | medium, eye level |
| 2 | 3.37–6.20 | B | close on face, hand to chin | close-up |
| 3 | 6.20–9.20 | B | Ryan in camo | close-up |
| 4 | 9.20–12.60 | B | close on face | close-up |
| 5 | 12.60–15.57 | B | Ryan in camo + party hat, holding a bow | medium |
| 6 | 15.57–18.70 | B | wrapped present, hands | insert / close |
| 7 | 18.70–21.67 | B | Ryan and the older man | two-shot medium |
| 8 | 21.67–30.70 | B | Ryan in camo | medium |
| 9 | 30.70–31.57 | B | close on face | close-up |
| 10 | 31.57–33.37 | B | Ryan shouting, hands up | medium |
| 11 | 33.37–37.63 | C | Ryan walking away into the trees | medium, from behind |
| 12 | 37.63–38.60 | C | extreme close, eye / light through leaves | insert |
| 13 | 38.60–39.93 | C | figure up a tree | wide, low |
| 14 | 39.93–45.00 | C | Ryan on hands and knees on grass | medium, high angle |
| 15 | 45.00–45.67 | C | Ryan walking in the woods | medium, behind |
| 16 | 45.67–46.80 | C | Ryan reaching up the trunk | medium |
| 17 | 46.80–57.73 | C | Ryan behind branches | medium |
| 18 | 57.73–60.77 | C | face through branches | close-up |
| 19 | 60.77–62.53 | C | face, leaves and lattice | close-up |
| 20 | 62.53–67.27 | C | vine lattice fence | insert |
| 21 | 67.27–68.77 | B/C | the woman | medium |
| 22 | 68.77–73.10 | C | Ryan in the woods | close-up |
| 23 | 73.10–73.77 | C | Ryan climbing the trunk | medium, low |
| 24 | 73.77–80.70 | C/D | Ryan lying on the grass | wide, high |
| 25 | 80.70–82.00 | D | police officer beside the car | wide |
| 26 | 82.00–82.77 | D | officer from behind, facing the house | medium |
| 27 | 82.77–84.17 | E | living room | wide |

## What wuBu3D must gain to draw this

1. **Four characters, not one box-body.** Hair as a mass of blocks (orange, curly), a face decal on the head quad, clothing
   colour as the identity. `film_cast.c` has the rig; it needs hair, a face and per-character colours.
2. **Five sets.** We have a room, a wall and boxes. Woodland (ground + trunks + canopy + branches) and street (road + house
   + police car) are new geometry entirely.
3. **Camera language**: wide / medium / close is 80% of this film's cutting, and close-ups put a head at 60% of frame
   height — our portrait shot list tops out at a medium.
4. **Two-character framing** (shot 7) and a vehicle (shot 25).
5. **Caption style**: single lowercase words, lower-left, small, on a dim pill — different from the centred caps the
   engine currently draws.

Nothing about the pixel bar changes what to build first: characters and the woodland set cover 19 of 28 shots.
