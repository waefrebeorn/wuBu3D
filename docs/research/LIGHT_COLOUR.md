# The document could not colour its own light

`FilmLight` has carried `key[3], fill[3], rim[3]` since it was written, with the comment "the shot's own lighting". Three
things were true and none of them agreed:

- `filmc` never parsed a colour key, so no document could state one and every emitted shot row carried zeros.
- `toon.c` hardcoded `lr.key = (1.0, 0.96, 0.90)`, `fill = (0.62, 0.68, 0.82)`, `rim = (0.78, 0.80, 0.92)` unconditionally,
  so even a record that held a colour would have been overwritten on the way to the rig.
- `FilmSky` could paint a backdrop but could not tint anything standing in front of it.

So every film this engine has ever rendered was lit with the same white-ish key, whatever the story and whatever the set.
The palette of a film was a property of the C code, not of the document.

## What now exists

- `{"key": [r,g,b], "fill": [...], "rim": [...]}` per shot, parsed into `ShotPlan`/`Shot`, emitted as the last three
  triples of every `TOON_SHOT` row. **Zero means the renderer's default**, so every document written before this is
  unchanged -- byte-identical, because the branch is `has_lc ? shot : default`.
- `{"sky": {"amb_from_sky": 1, "horizon": [r,g,b]}}` tints the set's ambient by the sky's hue while preserving its level.
  It is applied in a wrapper around `film_light_build`, and the sky record is now copied into `FilmShot` unconditionally
  (it used to sit inside `#if TOON_SKY_ON`, so a document that turned the backdrop off and asked for the ambient would
  have got a zeroed record: a switch that changed nothing when on).

## Measured, on twobit frames 60-90 (62 frames, ffmpeg signalstats SATAVG)

    neutral key (defaults)      10.227
    sodium key + warm ambient   11.754      (+15%)
    warm ambient only           10.329      (+1%)

The ambient tint alone is nearly worthless, which is worth writing down: `amb_sky` is 0.15 and the key is 0.85, so a
document that wants a colour has to move the KEY. The ambient knob exists for a slight grade, not for a palette.

Frame 80 of twobit, after: warm brown floor and ceiling, warm faces, the teal and blue costumes reading against the
warmth instead of sitting in grey.

## Not done

The key's INTENSITY and the fill/rim balance are still the renderer's, per set. A document can colour the light but not
yet shape it.
