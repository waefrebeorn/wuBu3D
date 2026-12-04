# The accent hue: the genre keeps one colour and mutes the rest

Researched while looking for what makes a 60 s vertical short read as *designed* rather than *rendered*, after the user
sent a reference (26 shots, 720x1280, a girl in a yellow raincoat, 59.6 s).

## What the reference does

Measured with `shotqa` on the 26 shots: **saturation 0.201-0.328** for the grey-blue rain world, and **0.530-0.595** on
the shots whose subject is yellow. Luma 79-132, clipping 0.12-0.32 %. In other words the frame is muted everywhere
except the thing the story is about: raincoat, then barrel, then car, then tunnel, then coffee cup -- the same hue,
carried hand to hand through the film.

That is not a coincidence of palette. The style literature names it:

- *"One saturated accent color, reserved for the story. The corpus-wide color discipline: the plot-critical prop owns
  the only saturated accent in a muted grade."* -- [higgsfield style skill](https://github.com/OSideMedia/higgsfield-ai-prompt-skill/blob/6a6a5dd105d285782dd6992692be4d8b3825ca13/skills/higgsfield-style/SKILL.md)
- *"The protagonist has one accent colour that pops in every lighting set. Line colours are dark versions of their
  fill."* -- [80s cel anime style](https://github.com/VisualxIntelligence/motion-tools-and-skills/blob/main/prompts/film-styles/cel-anime-80s/STYLE.md)
- Cel shading itself is *quantised* light: *"conventional smooth lighting values are calculated for each pixel and then
  quantized to a small number of discrete shades"* -- [Wikipedia: cel shading](https://en.wikipedia.org/wiki/Cel_shading)

## Why it was a gap here

The engine had exactly one colour dial, `pp.saturation`, applied uniformly. A film could be saturated or muted, but it
could not say **this object is the story** -- so every frame of ours sits at 0.38-0.62, within the corpus band
(0.354-0.613) and with no accent structure at all. Note that this reference sits *below* that band on purpose: it is a
style outlier, so its 0.21-0.33 is not a new target for luma/saturation, but its **structure** (muted world, one
saturated hue) is available regardless of where the mean lands.

## What was added

`film_post_accent(Frame*, hue_deg, keep_deg, world)` -- hue in degrees, a cone of `keep_deg` either side left alone,
everything outside scaled toward its own luma by a factor that falls from 1.0 at the cone edge to `world` at 180 deg
away. Document keys: `"accent": <deg>`, `"accent_keep": <deg>`, `"accent_world": <0..1>`, compiled by `filmc` into
`TOON_ACCENT_DEG` / `_KEEP` / `_WORLD`.

- **Off by default** (`-1`), and off is pixel-identical: a document that never writes `accent` renders exactly the grade
  it was measured with.
- **After the grade, before the rain**, so the mute acts on graded colour and never on the rain falling through it.
- Saturation is scaled around each pixel's own luma, so muting cannot change exposure -- the per-shot `expo` keys stay
  valid.

## Open

No film uses it yet. A capability that only exists in code is not a look; the first document to set `accent` needs a
frame checked against the reference's structure (muted world + one saturated subject) before it counts as done.
