# Five reference shorts, measured

Supplied by the user as reference material. Each was watched frame by frame — contact sheet at a 3–3.5 s sampling
interval, saved under `docs/ref_sheets/` — rather than read from its caption. Canvas, fps and frame count are exact
(`ffprobe`); shot-timing claims are ±3 s because that is the sampling interval.

| film | author | canvas | fps | duration | frames | likes* | captions | palette |
|---|---|---|---|---|---|---|---|---|
| Every thanksgiving there's a plus one | @justblox12 | 720x1280 | 30 | 107.6 s | 3,227 | 1,205 | big centred ALL CAPS, 1–4 words | warm amber interior, teal accents |
| Your Superpower Is Your Opposite | @Stellan628605 | 1080x1920 | 60 | 137.6 s | 8,259 | 1,339 | single words, lower-left, small | saturated blue/orange; villain dark + white emissive |
| Everyone Lives In One Tower | @Stellan628605 | 1080x1920 | 60 | 162.3 s | 9,740 | 997 | as above | cold cyan interior, neon red signage |
| Breakfast give you superpower | @justblox12 | 720x1280 | 30 | 155.3 s | 4,658 | 1,214 | as "Opposite" | bright daylight, saturated, high key |
| Every Kid Is Born On The Moon | @Stellan628605 | 1080x1920 | 60 | 130.2 s | 7,815 | 460 | as above | lavender/purple interior, black sky, blue Earth disc |

\* at capture time.

## What they have in common

1. **9:16 is composed, not cropped.** Subject centred with headroom; sets are tall (shelves, stairwells, tower shafts,
   bunk rows) rather than wide. Same conclusion as the aspect-ratio comment in `film_cut.c`, but as the whole film.
2. **Hard cuts every ~1.5–3 s.** 107 s of film is 35+ shots; 162 s is 40+. No long take, no camera move carrying a shot.
3. **Captions carry the narration, word by word.** Text changes *within* a shot and the sentence runs across a cut
   ("ONE PERSON AT" / "LOOKING"). This is the signature of the format — now implemented (`film_caption`).
4. **Blocky characters, decal faces.** Identity is hair and clothing decals; crowds are instances of one body.
5. **Emissive surfaces + bloom**: neon "NO ASCENT", lit tower windows, a glowing spinach can, blue crystals.
6. **Interiors read by bounce**; exteriors read by sun and sky. The room gets its shape from ceiling pools plus a floor
   bounce (`--bounce`); *Breakfast* is the daylight case and *Moon* is the night/sky case.
7. **A HUD layer separate from captions**: countdown ("12:00" → "11:59") and a "FINISH" bar pinned to the top.
8. **Legible text on 3D surfaces**: "TOAST FLAKES", "BREAKFAST GAMES CHAMPION", and in *Moon* a greeting card reading
   "Earth is amazing / Wish you were here. — Nova" plus a "TRIP TO EARTH / 3 DAYS" sign. That is `text_face_to_buffer`'s
   job, and nothing in our film uses it yet.
9. **A sky body as a compositional element.** *Moon* hangs a large blue Earth disc in the black sky in most shots, in the
   upper third, with the subject low — the reverse of a room's framing. We have fog colour and a lit box, no sky.

## What that implies for wuBu3D, in order

1. ~~Caption track on the film record~~ — **done**: `film_caption(fl, text, t0, dur)` / `film_caption_at`, drawn through
   the Anton atlas at 0.74 height; a test proves a cue survives a cut.
2. ~~9:16 canvas~~ — **buildable** (`make film_vert`, 540x960) but **the composition is wrong**: the constant horizontal
   field puts the vertical field near 90°, so the frame is empty wall over empty floor. Evidence:
   `renders/film_vert_f20.png`. Fix belongs in the shot record (distance or a vertical-framing factor), not the lens.
3. **HUD layer** — time-driven numbers and bars drawn from the record. Not started.
4. **Sky body / backdrop** — an emissive disc plus star field behind the geometry, positioned per shot. Not started.
5. **In-world signage** — `text_face_to_buffer` into a quad's texture. Built, never called.
6. **Shot counts in the tens** — the record supports it; the C list is a three-shot demo.
7. **Instanced crowds, a daylight rig.** Not started.
