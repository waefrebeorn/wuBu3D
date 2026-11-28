# Reference study — Stellan, "Forty Years of Paper"

x.com/Stellan628605/status/2126315687753011297 — 174.1 s, 1078x1920, 60 fps, 105.2 MB, 2,496 likes,
100 retweets, 1 reply. Audio: AAC stereo.

## Measured
- **122 cuts** at scene threshold 0.45 -> mean shot **1.43 s**. This is fast-cut short-form pacing, not
  film pacing; a 174 s film is a hundred-plus shots.
- 9-frame contact sheet (`paper_sheet.png`): blocky Roblox-derived figures, big expressive faces
  (blue spiky hair, plain eyes/mouth), detailed sets (brick shopfront, road markings, forest, sky).

## What the style actually is
1. **Type inside the world.** "DRINK MORE MILK" on a billboard, "GIVE ALL YOUR MONEY TO VANCE STERLING"
   as a sign, single-word captions ("long", "moms", "car", "glue"). The story is carried by readable
   text, not voice-over. This was the biggest gap in wu3d: the engine had no text at all.
2. **Flat, saturated lighting** with strong ambient; night scenes go deep blue with stars, sunset scenes
   orange, horror beats pink/purple. Scene colour is a mood switch, not a physical model.
3. **Static or slow camera**, one idea per shot, cut before the idea is exhausted.
4. **Faces are decals on a block head** — a sphere/box with an eye and mouth card, not a rigged face.

## Closed in wu3d because of this reference
- `draw_text3d` + 5x7 bitmap font (A-Z, 0-9, space, . : !), billboarded or wall-aligned, unlit by
  default so a sign reads at any exposure. Gate: "MILK" -> 108 quads / 383 lit px; spaces -> 0 quads.
- Ink must run **before** type: every glyph edge is a silhouette, so the outline pass was darkening the
  sign it was meant to frame.

## Still missing for this style
- Face decals (eye/mouth cards) — `two_sided` exists, no placement helper.
- Per-scene colour grading (night/sunset/horror presets).
- Caption system in-engine (currently the film pipeline burns them in Python).
