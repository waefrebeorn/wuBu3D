# Four reference shorts, measured

Supplied by the user as reference material. Watched frame by frame (contact sheets at 3–4 s intervals) rather than read
from captions; canvas, fps and frame counts from `ffprobe`. All four are vertical, narrated, caption-driven
Roblox-adjacent animation, and together they define the format this engine is trying to hit.

| | Every thanksgiving there's a plus one | Your Superpower Is Your Opposite | Everyone Lives In One Tower | Breakfast give you superpower |
|---|---|---|---|---|
| author | @justblox12 | @Stellan628605 | @Stellan628605 | @justblox12 |
| canvas | 720x1280 | 1080x1920 | 1080x1920 | 720x1280 |
| fps | 30 | 60 | 60 | 30 |
| duration | 107.6 s | 137.6 s | 162.3 s | 155.3 s |
| frames | 3,227 | 8,259 | 9,740 | 4,658 |
| likes at capture | 1,205 | 1,339 | 997 | 1,214 |
| captions | big centred ALL CAPS, 1–4 words | single words, lower-left, small, on a dark pill | same as previous | same as previous |
| palette | warm amber interior, teal accents | saturated blue/orange; villain dark blue + white emissive | cold cyan interior, neon red signage | bright daylight, saturated, high key |

## What they have in common

1. **9:16 is not a crop.** Every shot is composed for the vertical canvas: subject centred with headroom, sets tall
   (shelves, stairwells, towers) rather than wide. This is the same conclusion the aspect-ratio comment in `film_cut.c`
   records — keep the horizontal field, derive the vertical from it — but here it is the whole film, not one test.
2. **Hard cuts every ~1.5–3 s.** 107 s of film is 35+ shots; 162 s is 40+. No long take, and no camera move carries a
   shot — motion inside a shot is character-scale, not camera-scale.
3. **Captions carry the narration, word by word.** All four change text *within* a shot, and the sentence routinely runs
   across a cut ("ONE PERSON AT / LOOKING" is one sentence over two shots). This is the format's signature and it is
   inexpressible as a property of a shot.
4. **Blocky characters, decal faces.** R6-style blocks with a face texture; identity comes from hair and clothing decals.
   Crowds are *instances* of one body (the tower film's citizens) — a renderer feature, not an art one.
5. **Emissive signage + bloom.** "NO ASCENT" in red neon, the guild sign, lit windows on the night tower, a glowing
   spinach can. `wu_glow` exists and is wired; nothing in our film uses it at sign scale.
6. **Interiors read by bounce.** Ceiling pools plus a floor bounce are what make a room a room — the observation behind
   `--bounce`. The fourth film adds the opposite case: **blue sky, sun shadows, grass, fences**, i.e. a daylight rig.
7. **A HUD layer, separate from captions.** *Breakfast* runs a countdown ("12:00" → "11:59") and a "FINISH" progress bar
   pinned to the top of the frame for the whole race. Captions are narration; a HUD is diegetic information, and the
   record has no notion of it.
8. **Legible text on surfaces.** "TOAST FLAKES", "BREAKFAST GAMES CHAMPION" — signage read in perspective, which is what
   `text_face_to_buffer` was built for and what nothing in our film uses yet.

## What that implies for wuBu3D, in order

1. ~~A caption track on the film record~~ — **done**, `film_caption(fl, text, t0, dur)` / `film_caption_at(fl, t, &a)`,
   drawn through the baked Anton atlas at 0.74 of the frame height. Boundary first proven by a cue that straddles a cut.
2. ~~A 9:16 canvas~~ — **buildable** (`make film_vert`, 540x960), but **the composition is wrong**: the constant
   horizontal field puts the vertical field near 90°, so the frame is empty wall above empty floor. Evidence:
   `renders/film_vert_f20.png`. The fix is per-canvas framing in the record (distance or a vertical-framing factor), not
   a wider lens.
3. **A HUD layer** — time-driven numbers and bars drawn over the frame, from the film record rather than from the host.
   Not started.
4. **Shot counts in the tens, not three.** The record supports it; the C list is a three-shot demo.
5. **Instanced crowds, in-world signage, a daylight rig.** Not started.

Timing claims are ±3 s because that is the sampling interval; counts and canvases are exact.
