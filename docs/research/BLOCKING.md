# Blocking grammar — measured from the direct-file whole-series recap (2026-12-07)

Source: user-supplied `video_08c886115eaf.mp4` — 74.0 s, 848x624, 30 fps, 2218 frames,
15 MB. **Correction to the first read (same day):** at 1 fps sampling this looks like one
opening montage; at full density it is the entire series compressed — concatenated saga
openings/recaps back to back, roughly 9.6 s per era block, ending hard on a roaring-face
ECU with no end card.

## Measured structure

- **Cut counts (three independent measures):** ffmpeg scene detection: **915 cuts at
  scene>0.15** (521 at >0.25, 228 at >0.4). Frame-to-frame mean-abs-diff at 106x78 grey:
  **2,128 of 2,220 frames differ strongly from their predecessor** — effectively every frame
  is a new image. perceive.py's default threshold reported 109 cuts; that was the
  under-count that produced the first (wrong) read.
- **370 frames sampled at 0.2 s spacing, all read:** no two adjacent samples share a camera
  setup; the same character recurs only in different setups (Luffy ×6 in the Wano block
  alone: legs ECU, back wound, tiny-on-Big-Mom, strain CU, Gear 5 full, young-Luffy hill).
- **Era blocks in saga order, ~9.6 s each:** East Blue→Alabasta (0–9.6 s) → Skypiea→Wano
  sword logo (9.6–19.2) → Enies Lobby→Fish-Man Island (19.2–28.8, ONE PIECE logo bumper ×4)
  → Marineford/Impel Down→Fish-Man Island (28.8–38.4, logo card) → Punk Hazard→Dressrosa
  (38.4–48.0, logo ×2 across a white→black fade join at ~44 s) → Dressrosa→Whole Cake
  (48.0–57.6, Dalton + Brulee location cards) → Whole Cake→Wano/Gear 5 (57.6–67.2) →
  Wano tail (67.2–74.0, hard cut to black mid-roar, no end card).
- **Per-opening circuit (repeats every block):** crew introduction round (each Straw Hat:
  reaction ECU + heroic low-angle full shot + action insert), villain reveals (ECU grins,
  low angles), geography establishes (ship/sea, snow castle, desert ruins, town, arena),
  then the logo bumper or a flash join into the next era.

## Measured grammar

- **Scale alternation at frame rate:** ECU↔EWS adjacent with no gradual steps; ~55–60% of
  sampled frames are CU/ECU faces, ~25% medium/full introductions, ~15% wides. The cut
  itself is the zoom.
- **Height flips for power:** worm's-eye low angles recur every block (chin-up portraits,
  flag/dome, giant creature scale reads, mast-top figure, ship figurehead); high angles for
  geography/vulnerability (deck overhead, plaza, rooftop legs, arena aerials); eye-level
  frontal portraits dominant between.
- **Axis flips every cut:** behind-subject (canal run-away, over-shoulder silhouettes,
  back-of-head crowd views) ↔ frontal-to-lens direct address ↔ strict profile ↔ overhead
  corridor. No reverse-angle continuity anywhere in 370 samples.
- **Fragment crops are the default:** ≥50% of sampled frames crop bodies by the frame
  edges — boots dangling, one eye, torso without head, half-face, mouth-only, hand-only,
  legs-only. Characters are revealed piecewise across cuts (kimono in pieces at 61.9 s +
  66.6 s; a face built from eye/mouth/nose fragments). Information is deliberately withheld
  and assembled by the cut.
- **Foreground obstruction builds the depth layer in flat animation:** giant limb/rock FG,
  silhouette shoulder ~40% of frame, hat brim, railing, hand holding the WANTED poster,
  ice rocks framing edges, sword blade diagonal FG, smoke billowing toward lens.
- **Movement through the lens axis:** away into depth (canal to ship at vanishing point),
  toward camera down the deck corridor, charging straight into the lens with telephoto
  stacked ranks. Camera mostly static within a shot; energy = cut + subject on axis.
- **Dutch/rolled shots are rare energy markers:** ~90° roll screaming faces (35.1 s in the
  1 fps pass), ~30° action/poster tilts, one upside-down shot. Most horizons stay level.
- **Flash/punctuation frames reset every block:** whiteouts, black fades, kanji card,
  red-eyes-on-black, full-frame fire/smoke/texture inserts — used as joins between eras.
- **Text as staging, per block:** ONE PIECE logo bumpers in circular vignettes between eras
  (×6+), character name cards on introductions ("Dalton — The King of the Cherry Blossom
  Kingdom", "Gyaro/Macro/Tansui" labels), location cards ("Brulee's Mirror World" boxed
  overlay, Chinese location box over the snow-ruins establishing shot), WANTED poster insert
  cropped by the holding hand. Cards ride ON the shot, never as separate dialogue.

## Deltas fired (GAPS section I)

Built 2026-12-07 from this study: `roll` (Dutch tilt applied last in the camera solve and in
the vis probes), `flash` (white/black punctuation frames at a shot head), `fg_on`
(foreground occluder slab placed from the shipped camera basis), measured by `blocking_gate`.

Still open, honestly: fragment-insert shots as a shot class (our vis/subject doctrine holds
the whole subject ≥80% in frame — an ECU fragment deliberately violates it and needs its own
exempt `want` class); location/name cards as a titles device (the HUD panel primitive exists,
no shot-record location text); era-block logo bumpers (the recap's structural device — a
circular-vignette title card between blocks); extreme authored eye heights are possible via
the record's camera arm — worm's-eye/crane coverage is a staging choice, not a capability gap.
