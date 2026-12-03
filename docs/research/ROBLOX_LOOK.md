# The Roblox look: what makes those rooms read, as parameters

Research pass on how @_robloxstories / @0xFrosteeze-class scenes are lit and dressed, reduced to numbers we
can put in the rasteriser. Every value below is tagged:

- **[official]** — Roblox Creator Docs, a sample place, or a reference page.
- **[published]** — a devforum or third-party guide that states the value.
- **[transcript]** — said or shown in a tutorial video (mm:ss given), compiled in a source that also checked
  the on-screen property values.
- **[live]** — measured in Studio by the compiler of those notes (clamps, read-back behaviour).
- **[inferred]** — our judgement. Marked because it is not cited and should not be treated as a fact.

The short version: the look is **not** a texture pack. It is one warm key with real shadows, a cool ambient
filling the shadows, several small emissive sources with a controlled halo, a floor that takes a specular
hit, air with a little density, and 16–20 props per room. Roblox's own docs say the same thing from the other
side: "Without materials, this scene could still have some interesting depth, silhouettes, and lighting, but
with our materials and texture systems, we can really bring the room to life" [S28].

---

## 1. Lighting service

`Lighting.Technology` is legacy. The current control is `LightingStyle` (`Realistic` | `Soft`) plus
`PrioritizeLightingQuality`; `Realistic` is what the old **Future** setting became, and it is what gives
per-light shadows, light bleed and specular highlights [S1][S24][S31]. A place built by Rojo
starts on engine defaults — `GlobalShadows` off, both environment scales 0, grey ambients, no Sky or
Atmosphere [S26] — so every value below is a deliberate write, not a default.

### The two recipes, as a block

| Property | Warm interior (room, daytime story scene) | Night street | Source |
|---|---|---|---|
| `LightingStyle` | `Realistic` | `Realistic` | [S1][S4] |
| `GlobalShadows` | `true` | `true` | [S1] |
| `Brightness` | `2`–`3`; `44` when the sun through a window is the only light | `0.2`–`0.5` | [S13][S25][S24][S26] |
| `Ambient` (indoor fill) | `83, 70, 57` warm (default `70,70,70`) | `5, 5, 10` | [S4][S25] |
| `OutdoorAmbient` | `70, 70, 70` neutral; `156,136,176` at dusk | `15, 15, 25` | [S26][S5][S25] |
| `ColorShift_Top` | `223, 190, 28` (golden), `255,170,100` (sunset) | leave near white | [S26][S25] |
| `ClockTime` | `15.6` (official cabin); `17`–`17.8` golden hour | `0` or `22`–`23` | [S4][S5][S24][S25] |
| `GeographicLatitude` | `323` (official sample, optional); `20`–`41.7` typical | same | [S4][S24][S26] |
| `ExposureCompensation` | `+0.5` (official cabin); `+0.2` golden | `−0.4` | [S4][S24][S26] |
| `EnvironmentDiffuseScale` | `1` (required for PBR to read); `0.45` if you want more contrast | `0` (black corridor) – `0.45` | [S4][S26] |
| `EnvironmentSpecularScale` | `1` — at `0`, metalness has **no effect at all** | `1` on a wet night; the lamp specular *is* the effect | [S4][S31] |
| `ShadowSoftness` | `0.1`; range 0–1, only valid under `Realistic` | `0.05`–`0.1` [inferred: harder edges read better under lamps] | [S13][S1] |

### What each one is actually doing

- **`Ambient` vs `OutdoorAmbient`.** `Ambient` tints anything the sky cannot see (indoors, under cover);
  `OutdoorAmbient` tints shaded outdoor surfaces. Changing `OutdoorAmbient` leaves the inside of a cafe
  alone; changing `Ambient` is what recolours the shadows on the floor [S1][S4].
- **Warm key, cool shadow.** The cabin sample moves `Ambient` from `70,70,70` to `83,70,57` and the only
  visible difference is the hue of the shadow on the floor [S4]. The tutorial that states the rule plainly
  is DatBoiEle's: ambient tints the shadow, `ColorShift_Top` tints the light [S26 @00:03:38].
- **`Brightness` vs `ExposureCompensation`.** Raising `Brightness` lifts light and shadow together and
  makes the room murky; raising `ExposureCompensation` biases the bright end only, so the space reads
  brighter without washing out the darks [S4]. That is why the official cabin uses `+0.5` exposure rather
  than a bigger sun.
- **The sun's angle is a staging decision.** The cabin is aimed at `ClockTime 15.6` so the sun rakes in
  through the window and lands on the only door — the light source is the exit sign [S4].
- **`EnvironmentSpecularScale = 0` kills metalness.** Roblox's own guidance: with the scale at 0, metalness
  has no effect; for correct reflections set both scales to 1 and both ambients to `(0,0,0)`, then add
  artistic ambient back if it is too contrasty [S31, quoting the docs]. Practically: reflections first,
  ambient second [S26 @00:05:48].
- **Local lights carry the interior.** Official sample values, all worth copying: candle `PointLight`
  `Brightness 0.7`, `Color 255,202,156`, `Shadows` on; desk lamp `SpotLight` `Face Bottom`, `Angle 140`,
  `Brightness 4`, `Color 255,238,202`, `Range 12`, `Shadows` on, plus a `PointLight` `Range 12`,
  `Color 142,157,125` for the light leaking through the green hood; radio `SurfaceLight` `Brightness 2`,
  `Color 146,255,251`, `Range 4` [S4]. Campfire: `Range 48`, `Brightness 2`, `Color 255,179,73` [S5].
- **Ceilings and light leaks.** `Realistic` detects indoor space per-part, so enclose the room in parts at
  least 1 stud thick (the sample uses 2.5) or outdoor light bleeds through mesh walls [S4].
- **Ranges.** A street lamp point light is illustrated at `Range 8` and `12`; a spotlight's `Angle` is
  illustrated at `30` and `75`, max `180` [S6]. Light `Range` is clamped to **120** on write [S26][S32].

---

## 2. Atmosphere and the post stack

### Atmosphere

`Atmosphere` and the legacy `Fog` properties are mutually exclusive — fog properties are hidden while an
`Atmosphere` exists [S12]. Use `Atmosphere`.

| Property | Interior | Night street | Daylight exterior | Source |
|---|---|---|---|---|
| `Density` | `0.5` (official cabin) | `0.5`–`0.85` | `0.3`–`0.4` | [S4][S24][S26] |
| `Offset` | `0` | `0.25` | `0` | [S26][S24] |
| `Haze` | `1`–`2.8` | `3`–`5` | `1`–`2` | [S2][S25][S26][S13] |
| `Glare` | `0`–`1` | `0` | `0.2`–`1` | [S25][S26][S24] |
| `Color` | warm `255,180,120` | near-black | `255,200,255` (docs example) or a pale blue | [S24][S2] |
| `Decay` | `255,90,80` (warm falloff) | black | `255,255,255` | [S2] |

Why `Density 0.5` inside a room: at `0` the cabin is "cold and dark despite having local light sources"; at
`0.5` it is "warm and hazy", and the haze takes its hue from the skybox [S4]. That is the single cheapest
depth cue in the whole look — it is aerial perspective applied to a 4 m room, and it works because it
lifts the shadowed walls toward the atmosphere colour instead of toward grey.

`Glare` and `Decay` only do anything when `Haze > 0`, and `Decay` additionally needs `Glare > 0` [S2].
Script clamps seen live: `Density` and `Offset` max 1, `Haze` and `Glare` max 10 [S26][S27].

### Post effects

Two distinct Bloom regimes, and picking the wrong one is why a lot of "cinematic" Roblox footage looks like
a smeared phone photo:

| Regime | Threshold | Size | Intensity | Use | Source |
|---|---|---|---|---|---|
| Lamp-only halo | `0.9`–`1.5` | `24` | `0.4` | night, neon, pendant lamps; only the emissive and the sky bloom | [S26][S24] |
| Soft global blend | `~0.03` | `24` | `1`, then pull back | daylight interiors, painterly | [S26 @00:07:37] |
| Oversized halo | low | up to `560` | low | a single light that must visibly spill | [S17] |

The deciding condition is stated in the notes that compiled these: low threshold for a soft blend over the
whole frame, high threshold when only lamps and neon should glow [S26].

- **ColorCorrection:** official cabin `Contrast 0.05`, `Saturation 0.1` [S4]; devforum `0.1`/`0.1` [S13];
  night `Saturation −0.4`, `Contrast 0.15` [S25]; horror `−0.7`/`+0.2` [S24]. Move in `0.05` steps
  [S26 @00:08:09].
- **SunRays:** the official indoor sample uses `Intensity 0.023`, `Spread 0.266` — much subtler than
  tutorials suggest; golden-hour guides use `0.15`/`0.6` [S4][S24].
- **Blur:** menus only. In-scene blur is a bug, not a grade [S3].
- **DepthOfField:** `FarIntensity` under `0.2` if used at all; it reads well in a still and badly in motion
  [S24].
- **ColorGrading:** `TonemapperPreset Default` is the post-2019 vivid look, `Retro` the flatter pre-2019 one
  [S3]. The reference accounts read as `Default` [inferred from their saturation].

---

## 3. Materials: what makes a surface read as wood, fabric or plaster

### PBR values (Roblox's own reference table)

| Surface | Roughness | Metalness | Source |
|---|---|---|---|
| Glossy wood (varnished counter, beam) | `0.2`–`0.3` | `0.0` | [S8] |
| Worn wood (floorboards, crates) | `0.7`–`0.9` | `0.0` | [S8] |
| Cotton / canvas / denim (gingham, apron) | `0.8`–`0.9` | `0.0` | [S8] |
| Wool / linen (rug, throw) | `0.9`–`0.96` | `0.0` | [S8] |
| Silk / satin | `0.4`–`0.6` | `0.4`–`0.6` | [S8] |
| Glossy leather | `0.2`–`0.4` | `0.0` | [S8] |
| Painted metal (lamp shade, tin) | `0.3` | `0.0` | [S8] |
| Pure metal (fixtures, trim) | `0.2`–`0.3` | `1.0` | [S8] |
| Glass / mirror | `0.0` | `0.1` | [S8] |
| Plaster (matte dielectric) | `0.6`–`0.8` | `0.0` | [inferred from the same matte band] |

Roblox suggests adding about `+0.1` roughness to anything authored in Substance, because Studio's Fresnel
term reads glossier than the DCC preview [S7].

### The mechanisms

- **`MaterialVariant` vs `SurfaceAppearance`.** `MaterialVariant` is a reusable, tileable material applied
  to many parts/terrain (lives under `MaterialService`); `SurfaceAppearance` is per-mesh, UV-mapped, and
  cannot be swapped at runtime because the engine preprocesses it [S9][S7]. Duvall Drive uses all three
  layers: `SurfaceAppearance` for one-off meshes (a marble statue), `SurfaceAppearance` with a shared
  **trim map** for repeated wood details on furniture and architecture, and `MaterialVariant` where a
  material must cover parts and terrain alike [S28].
- **Trim maps are the trick behind "carved wood everywhere".** One wood trim sheet, UV'd creatively across
  frames, furniture and architectural elements, gives a whole house the same grain for one texture's memory
  [S28]. Keep the trim map clean of recognisable detail — stains and grime reveal the repeat immediately
  [S28].
- **Wood grain runs along the longest length of the plank** — floorboards, beams, counter edges. Getting it
  wrong is the single most-cited build error on the devforum [S19].
- **Texture scale is in studs, not UV units.** `Texture.StudsPerTileU/V` sets the physical size of one tile;
  resizing a part changes the *repeat count*, never the texel size [S10]. A grid/gingham variant is authored
  at `StudsPerTile 8` [S26 via Jalapeno]; a rug pattern reads right at 2–4 studs per motif [inferred].
- **Fabric that hangs needs alpha, not geometry.** `SurfaceAppearance.AlphaMode = Transparency` cuts lace,
  netting and curtain hems out of the colour map; set `MeshPart.Transparency = 0` for hard cutouts so depth
  occlusion still works, and `≥ 0.02` only for soft gradients [S7]. Duvall Drive reuses one transparent
  fabric albedo and tints it per room instead of making a second texture [S29].
- **Tinting beats new textures.** Final texel = `ColorMap × SurfaceAppearance.Color`, so a near-white
  colour map tinted per object is the cheap variation route [S7].
- **Texture budget.** Duvall's leather set ships normal 1024 / colour 512 / roughness 256 / no metalness
  map [S28]; the general guidance for surfaces is 512 px, one size per PBR set [S26 via Roblox Learn].
- **A grunge overlay kills tiling.** A decal/texture of dirt over a tiled wall is the documented fix for
  visible repetition [S30].

### How much is texture, how much is light

Roblox's own framing: materials add "a dimension of realism", but the same scene "could still have some
interesting depth, silhouettes, and lighting" without them [S28]. The inverse is equally true — "adding
texture maps without suitable lighting, or adding dramatic effects to flat materials, usually leaves the
scene looking artificial" [S31].

Our read of the two reference accounts [inferred]: at 1080×1920 on a phone, what identifies "rich Roblox
room" is (1) light direction and colour temperature, (2) many small props breaking every silhouette,
(3) specular and emissive points, (4) texture detail — in that order. Textures win only in close-up. That
ordering is what the ten changes in §6 are built on.

---

## 4. Night and wet

### What Roblox actually does (and does not)

- There is **no screen-space reflection on parts**. The feature request has been open since 2023 with
  ~14k views, and its own workaround is "duplicating and flipping the parts in a scene — at the cost of
  massive amounts of added geometry" [S14].
- `BasePart.Reflectance` "determines how much a part reflects **the sky**" — not other geometry, not lamps
  [S11]. This is why a `Reflectance 1` puddle reflects a skybox and nothing else [S15].
- `Realistic`/Future gives per-light shadows, light bleed and specular highlights [S4][S5]. On a smooth
  surface, what looks like a reflection of a lamp is the lobe of that lamp's specular — the devforum thread
  comparing it to "realism" concludes the "reflections are just areas that look like the reflection of
  light" [S33].

So a wet cobbled street in Roblox is built from four things, in order of payoff [published practice]:

1. **A wet PBR variant.** Roughness `0.05`–`0.15` on the stone, metalness `0`, `EnvironmentSpecularScale 1`.
   Duvall Drive ships wet and dry `MaterialVariant` pairs for concrete and flagstone so the porch stays dry
   and the yard is wet [S28]. Thread consensus: "just a PBR texture, u can make ur own" [S15].
2. **A puddle mask.** A glass/reflective overlay part at `Transparency 0.25`, `Reflectance 0.2` is the
   commonly quoted cheap version [S15]; a decal/texture overlay of puddles is the other [S16].
3. **Mirrored geometry** under the brightest lamps only — the flip trick above [S14].
4. **Emissive streaks** painted under each lamp instead of a real reflection [inferred; this is what most
   shipped night streets do].

### Lamps with a visible halo

Four layers, all cheap, all published:

| Layer | Value | Source |
|---|---|---|
| Bulb material | `Neon`, colour value kept **low** (a full-bright neon bleeds and loses its hue) | [S17] |
| Bloom | Threshold `0.9`–`1.0`, Size `24`, Intensity `0.4`; Size up to `560` for a big spill | [S26][S17] |
| Light | `PointLight Range 8`–`12` at a street lamp; `Brightness 2`–`10`; warm `255,179,73` | [S6][S5] |
| Sprite | a "vignette" quad/billboard over the bulb so the glow has a shape rather than a flat disc | [S17] |

`Neon` is all-or-nothing per part. When only part of a shade should glow, use
`SurfaceAppearance.EmissiveMaskContent` with `EmissiveStrength` and `EmissiveTint` instead — a grayscale
mask says which texels emit, which is how you get a lit lampshade with an unlit rim [S7].

The night grade that goes with it: `Saturation −0.4`, `Contrast +0.15`, `Ambient 5,5,10`,
`OutdoorAmbient 15,15,25`, `Brightness 0.3` [S25]. For a black-corridor look instead, BONES halves every
light and tints it to the walls, sets Atmosphere `Color`/`Decay` black, `Density 0.495`, `Offset 0.25`,
`Glare 0`, `Haze 5`, both env scales 0, `ExposureCompensation −0.4` — and the compiled notes add the
warning that this turns 96–100 % of far views black, so it is a corridor recipe, not a street one
[S26 @00:02:11].

---

## 5. Interior dressing: the counts

Prop density is the difference between "a room we modelled" and "a room someone lives in". The counts are
published by the packs that sell the dressing:

| Source | Count | What it contains | Ref |
|---|---|---|---|
| 216 Furniture Pack (Creator Store) | **216 models, 12 room folders, 18 per room** | Living, Bedroom, Kitchen, Bathroom, Kids, Laundry, Home Office, Study, Hotel Lobby, Gym, Toys, Backyard; "screens and lamps glow" | [S20] |
| Kitchen Props: Fridge, Stove, Microwave | **18 props** | 9 appliances (two-door fridge, 4-burner stove/oven, sink cabinet, stand mixer, microwave, toaster, kettle, coffee machine, blender) + 9 tools (saucepan, frying pan, mixing bowl, plate stack, mug, cutting board, rolling pin, knife block, utensil jar) | [S22] |
| Furniture Props: Sofa, Bed, Dining Table | **25 props** | furniture for a whole home | [S23] |
| Free House Furniture Props Starter Pack | free sample of a paid kit, 159 MeshParts | R6-scale painted furniture, drag-and-drop | [S21] |
| Devforum decorating advice | — | plates, fruit bowl, sponges, microwave, floor plants, paintings, clocks | [S18] |

The process value is from Duvall Drive: before greyboxing a single room they wrote a **props document per
room**, listing everything that would suit the room type, so they could "organise, prioritise, and see where
we could reuse content" — explicitly to avoid "making not enough content or too many unnecessary items"
[S29]. Every prop was blocked out, packaged, then replaced with the final mesh [S29].

**A working density rule** [inferred, from the packs above]: 18 props per room is the commercial norm, and
that includes appliances. For a story short where the camera only sees one wall, spend the 18 on:

- 4–6 large silhouettes (counter, table, shelf, bed, wardrobe)
- 4–6 mid props on the horizontal surfaces (bowl, kettle, stack of plates, books, plant)
- 3 wall items (clock, picture, shelf, hanging pan rail)
- 2 textiles (rug, curtain, tea towel)
- 2 light fixtures (pendant, counter lamp) — one of them emissive
- 1–2 "story" objects the plot will actually use, placed where the key light hits them

Roblox's modular-environment guide makes the same point from the other end: "even just including a few
decorative props can add a vast amount of storytelling" — fire escapes, balconies, AC units, foliage [S30].

---

## 6. What we can implement in a CPU rasteriser

Our engine already has more than the brief assumes: hemispheric ambient (`amb_sky`/`amb_ground`), a shadow
map with a PCF path (`shadow_floor`, `shadow_radius`), GGX specular (`spec_gain`, `spec_rough`), height-fog
(`fogd`, `fogh`, `fogc`), an emissive buffer with a depth re-test (`emis`, `emis_z`) and a bloom in
`film_post_frame` [our `src/wu_frame.h`, `src/wu_shade.c`, `src/wu_brdf.c`, `tools/film_post.h`]. The
changes below are therefore mostly **numbers and one small pass**, not architecture.

Ordered by look-per-line of code:

1. **Split the ambient warm-above / cool-below** — `Frame.amb_sky` to `(1.00, 0.86, 0.72) × k`, `amb_ground`
   to `(0.42, 0.47, 0.60) × k` with `k ≈ 0.35` of key. This is Roblox's `Ambient 83,70,57` against a cool
   `OutdoorAmbient` [S4][S5], and it is two constants for the largest single change in the frame.
2. **Drop the shadow floor and soften the edge** — `shadow_floor 0.35 → 0.16`, `shadow_radius 0.0 → 0.08 m`.
   Roblox's `ShadowSoftness 0.1` [S13] is a small radius, not a blur; a 0.35 floor is what makes our rooms
   read flat.
3. **Warm the key, keep the fill neutral** — key `(1.00, 0.79, 0.61)` at the energy of the current lamp,
   fill `(0.55, 0.62, 0.75)` at 0.25 of key, rim 0.15. The candle/lamp colours are published as
   `255,202,156` and `255,238,202` [S4]; the cool fill is the "cool shadow" half of the rule [S26].
4. **Add one emissive lamp quad and gate the bloom on it** — write the bulb into `f->emis` at **4.0 linear**
   (the value the buffer is already documented to need), then set the bloom threshold so only ≥4.0 blooms.
   Roblox's lamp-only regime is threshold 0.9–1.0, size 24, intensity 0.4 [S26]; that is one quad plus one
   threshold.
5. **Put a specular lobe on the floor** — `spec_gain 1.0`, `spec_rough 0.12` for a varnished interior floor
   and `0.06` for wet street stone, `spec_gain 0` on plaster walls. Roblox: glossy wood 0.2–0.3 roughness,
   wet stone effectively 0.05–0.15 [S8][inferred]. This is the "reflection" everyone reads as wealth.
6. **Give the air density, warm inside and cool outside** — interior `fogd 0.25`, `fogh 0.20`,
   `fogc (0.52, 0.45, 0.40)`; night street `fogd 0.08`, `fogc (0.10, 0.12, 0.18)`. Calibrated against
   Roblox `Density 0.5` indoors and `0.5`–`0.85` at night [S4][S24]; our `fogd` is per-metre and half-fades at
   `ln2/fogd`, so 0.25 is a 2.8 m half-fade (right for a 4 m room) and 0.08 is 8.7 m (right for lamps down a street).
7. **Grade last, in small steps** — exposure `+0.3 EV` (Roblox `ExposureCompensation 0.5` [S4]), contrast
   `+0.05`, saturation `+0.10`; at night saturation `−0.4`, contrast `+0.15` [S25]. Three numbers, applied
   after the bloom, never before.
8. **Build the ceiling as beams, not a slab** — 4–6 boxes at 0.18–0.25 m deep, albedo `(0.30, 0.19, 0.12)`
   with grain running along the length, one trim albedo shared with the counter and the door frame. One
   shared wood trim set is exactly what Duvall Drive does for furniture *and* architecture [S28][S19].
9. **Pattern the rug and the curtains procedurally at a fixed stud size** — a 2-colour gingham at 8 cm per
   cell, a rug motif at 30–50 cm, both multiplied by the surface albedo and both at fabric roughness
   (0.85–0.95) so they never take a highlight [S10][S8]. Gingham is a two-colour checker; it costs one
   modulo and it is the single most recognisable "dressed" cue after the lamps.
10. **Fill the room to 18 props** — 4 large silhouettes, 6 surface props, 3 wall items, 2 textiles, 2
    fixtures, 1 story object (§5). This is the most lines and the biggest payoff of the ten; everything
    above it makes the props read, this makes the room live in.

### Out of reach without a GPU (say it plainly)

- **Per-pixel normal-mapped PBR with image-based lighting.** Our shade pass is per-vertex; a 1080×1920
  frame is ~2.07 M shade evaluations if we go per-pixel. Roblox's `SurfaceAppearance` normal/roughness/
  metalness maps and `EnvironmentSpecularScale` are per-pixel by definition [S7][S31].
- **True reflective surfaces / SSR.** Roblox does not have it on parts either [S14], so this one costs us
  nothing relative to the reference — but a real mirror floor is out.
- **Many shadow-casting lights.** We have one shadow map. Roblox `Realistic` shadows every local light that
  has `Shadows` enabled [S4]; a room with four shadowed sources is four shadow passes.
- **Screen-space AO/GI, DOF with a real bokeh, high-res bloom, atmosphere participating in lighting.** All
  are per-pixel post or volumetric work. Our substitutes are the ambient split, the fog, and the emissive
  buffer.
- **Light bleed through glass and cloth.** Roblox gets this from `CastShadow` and transparency [S26]; we
  would fake it with an extra soft spot light per window.

---

## Sources

| # | URL |
|---|---|
| S1 | https://create.roblox.com/docs/environment/lighting |
| S2 | https://create.roblox.com/docs/environment/atmosphere |
| S3 | https://create.roblox.com/docs/environment/post-processing-effects |
| S4 | https://create.roblox.com/docs/tutorials/use-case-tutorials/lighting/enhance-indoor-environments |
| S5 | https://create.roblox.com/docs/tutorials/use-case-tutorials/lighting/enhance-outdoor-environments |
| S6 | https://create.roblox.com/docs/effects/light-sources |
| S7 | https://create.roblox.com/docs/art/modeling/surface-appearance |
| S8 | https://create.roblox.com/docs/art/modeling/material-reference |
| S9 | https://create.roblox.com/docs/parts/materials |
| S10 | https://create.roblox.com/docs/parts/textures-decals |
| S11 | https://create.roblox.com/docs/reference/engine/classes/BasePart (Reflectance) |
| S12 | https://create.roblox.com/docs/reference/engine/classes/Atmosphere |
| S13 | https://devforum.roblox.com/t/hyper-realistic-lighting-settings/915802 |
| S14 | https://devforum.roblox.com/t/screen-space-reflections-for-baseparts/2265174 |
| S15 | https://devforum.roblox.com/t/how-to-make-roads-wet/718771 |
| S16 | https://devforum.roblox.com/t/how-to-make-shiny-wet-asphalt/1898779 |
| S17 | https://devforum.roblox.com/t/fix-neon-parts-to-look-amazing-and-realistic/4526920 |
| S18 | https://devforum.roblox.com/t/tips-on-decorating/3162260 |
| S19 | https://devforum.roblox.com/t/a-guide-to-having-flawlessly-oriented-wood-grain-for-all-of-your-builds/3639666 |
| S20 | https://create.roblox.com/store/asset/82022851208780/216-Furniture-Pack-Low-Poly-House-Interior |
| S21 | https://create.roblox.com/store/asset/105426918396742/Free-House-Furniture-Props-Starter-Pack |
| S22 | https://create.roblox.com/store/asset/133924250655736/Kitchen-Props-Fridge-Stove-Microwave-18 |
| S23 | https://create.roblox.com/store/asset/139479065280637/Furniture-Props-Sofa-Bed-Dining-Table-25 |
| S24 | https://robloxbay.com/blog/roblox-lighting-and-atmosphere-guide |
| S25 | https://www.bloxdevguides.com/guides/roblox-lighting/ |
| S26 | https://github.com/scenario-labs/skills/blob/main/skills/game-engines/roblox/scenario-roblox-environment/references/expert-notes.md — compiled video + live notes; the videos it cites are BONES [Advanced Lighting](https://www.youtube.com/watch?v=zAoY8pxJM9c), DatBoiEle [The Ultimate Lighting Tutorial](https://www.youtube.com/watch?v=aq0Fi0R2FAY), Develuper [Lighting 10x Better](https://www.youtube.com/watch?v=vkEXLmRAQgs), Jalapeno [How to Graybox](https://www.youtube.com/watch?v=T--CNfkfBBQ) |
| S27 | https://github.com/scenario-labs/skills/blob/main/skills/game-engines/roblox/scenario-roblox-environment/SKILL.md (numbers table, clamps) |
| S28 | https://create.roblox.com/docs/resources/the-mystery-of-duvall-drive/materialize-the-world |
| S29 | https://create.roblox.com/docs/resources/the-mystery-of-duvall-drive/construct-the-house |
| S30 | https://create.roblox.com/docs/tutorials/use-case-tutorials/modeling/assemble-modular-environments |
| S31 | https://vgkami.com/make-roblox-look-real-a-practical-pbr-lighting-and-effects-workflow/ |
| S32 | https://devforum.roblox.com/t/3954367 (light Range clamped to 120) |
| S33 | https://devforum.roblox.com/t/what-gets-this-realism/958402 ("the reflections are just areas that look like the reflection of light") |
