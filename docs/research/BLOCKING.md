# Blocking grammar — measured from the direct-file One Piece montage (2026-12-07)

Source: user-supplied `video_08c886115eaf.mp4` — 74.0 s, 848x624, 30 fps, 2218 frames,
15 MB. Measured with perceive.py (5 contact sheets at ~0.925 s + shot-start sheets) and
read frame-by-frame. It is an opening-credits/recap montage, not a continuous scene; the
blocking grammar below is what the cuts do.

## Measured grammar

- **Cut rate:** 109 hard cuts in 74 s (mean 0.68 s; bursts of 0.1–0.3 s shots at 16–18 s and
  36–37 s, holds to 5.8 s). Sampled shot-starts: **19 of 19 cuts are complete setup changes**
  — subject, location, distance and angle all reset. No reverse-angle continuations.
- **Scale alternation:** ECU ↔ EWS adjacent with no gradual steps (face fills frame → ship
  deck corridor → single portrait → crowd wide → eye-only ECU within 5 s at 8–12 s).
- **Height flips for power:** worm's-eye low angles recur (chin-up portrait 4.4 s, flag on
  icy building 6.0 s, giant creature 11.8 s, sky-fall 16.4 s, top-hat figure 10.2 s, mast-top
  figure 13.9 s); high angles for geography/vulnerability (deck overhead 6.5 s, plaza 8.3 s,
  rooftop legs 17.0 s); eye-level frontal portraits between.
- **Axis flips every cut:** behind-subject (running away down canal 0.9 s, over-shoulder
  2.8 s/24.0 s) ↔ frontal-to-lens (3.7 s, 10.2 s, 12.0 s) ↔ strict profile (5.6 s, 9.3 s) ↔
  overhead corridor. The viewer is never settled in one spatial relationship.
- **Fragment crops are the default, not the exception:** ≥50% of sampled frames crop bodies
  by the frame edges — boots dangling (4.6 s), one eye (5.6 s/15.7 s), torso without head
  (29.6 s, 66.6 s), half-face (63.8 s), face to all edges (24.9 s, 27.8 s). Information is
  revealed piecewise across cuts (the green kimono arrives in pieces at 61.9 s + 66.6 s).
- **Foreground obstruction builds the depth layer:** giant limb/rock filling the foreground
  (1.9 s, 19.4 s), silhouette shoulder ~40% of frame (24.0 s), hat brim (63.8 s), railing
  (71.2 s), hand holding the WANTED poster (60.1 s), ice rocks framing edges (33.3 s).
- **Deep single-direction movement:** away into depth (canal to ship vanishing point),
  toward camera down the deck corridor, charging straight into the lens (40.7 s, telephoto
  stacked ranks). Camera is mostly static within a shot; energy comes from the cut and from
  subject movement through the lens axis.
- **Dutch/rolled shots are rare energy markers:** ~90° roll screaming faces (35.1 s),
  ~30° action/poster tilts (56.4 s, 60.1 s), upside-down sky shot (16.4 s). Most horizons
  are level, so the tilts stand out.
- **Flash/punctuation frames reset blocks:** whiteout (11.1 s, shot-start 30.1 s), black
  fade (43.5 s), kanji card (64.7 s), near-black smoke (65.7 s), red-eyes-on-black (72.1 s).
- **Text as staging:** location card in an ornate box over the establishing shot (39.8 s),
  burned-in character name labels over a group portrait (25.9 s), WANTED poster insert
  cropped by the holding hand (60.1 s).

## Deltas fired (GAPS section I)

Built 2026-12-07 from this study: `roll` (Dutch tilt applied last in the camera solve and in
the vis probes), `flash` (white/black punctuation frames at a shot head), `fg_on`
(foreground occluder slab placed from the shipped camera basis), measured by `blocking_gate`.

Still open, honestly: fragment-insert shots as a shot class (our vis/subject doctrine holds
the whole subject ≥80% in frame — an ECU fragment deliberately violates it and needs its own
exempt `want` class); location/name cards as a titles device (the HUD panel primitive exists,
no shot-record location text); extreme authored eye heights are possible via the record's
camera arm — worm's-eye/crane coverage is a staging choice, not a capability gap.
