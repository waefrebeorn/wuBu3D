# Defect ledger

The list I work from. A defect is here only if a measurement or a frame shows it; a fix is here only with the
number that changed. Nothing gets "fixed" by editing until it looks better.

## Fixed, with the measurement that proved it

| # | defect | proof | fix |
|---|---|---|---|
| 1 | body yaw derived from the lens (`ayaw = toon_yaw_to_lens(lens_yaw + off)`), clamped so it could never face away -- the actor had no orientation of his own and the set appeared to swing around him | one frame: world mode shows his back where lens mode shows his face | `ayaw = sh->ayaw`; `WU_LENS_YAW=1` restores |
| 2 | camera never locked: `toon_motion_dial()` defaulted to 5.0 = a truck of `0.12*5*dist` on every shot plus a 2.7 s and a 3.9 s sway | still shot, corner crop: 22,411 of 25,600 bytes differ 10%->90% | default 0 |
| 3 | push `0.02*dist*u` on every shot, not scaled by the dial at all | same | scaled by the dial |
| 4 | no shot ever had a step: the gait existed but was reachable only by authoring `pose: 4`, and every document used 0/6 | 5-frame strip: legs identical across a 4 m walk | a travelling shot walks unless a line is spoken |
| 5 | the stride was passed as *yaw* (`cast_joint_rotate(c,i,yaw,pitch)`), which twists the legs about the vertical -- invisible front-on | forced 1.30 rad: splays in pitch, splayed nothing in yaw | moved to pitch |
| 6 | fixed 5.6 rad/s stride for every shot, so speed never matched the ground | 6-frame strip after: legs alternate | rate `2*pi*speed/1.30`, speed = path/duration |
| 7 | the aim solver re-aimed inserts onto the actor (every cutaway was a portrait) | header said `aim (-0.60 1.15 -3.50) from 2.47 m`, frame was his face at 2.47 m | `if (!ins && !(aim && aim[0]=='0'))` |
| 8 | `tr[7][4]` initialised with 11 rows: four trunks silently dropped, reverse shots against flat fog | vision check "still open sky" | `tr[11][4]` |
| 9 | chalk box centred 0.341 on a trunk face at 0.340 (half-depth 0.010) -- half buried | two bright runs only after 0.356 | z 0.356 |

## Measured, NOT broken

- **Rain draws.** THE GREEN, `WU_RAIN=1` vs off: 920,890 of 921,600 bytes change, mean delta 7.73, max 136,
  streaks legible. Films with no rain had `weather: ""`.
- **The render is deterministic.** Same frame twice: 0 bytes differ.
- **The rail set draws.** Frame 400 with and without `WU_HIDE_ALL`: 525,818 of 921,600 bytes, mean delta 9.79.

## Open

1a. **The ground shadow is a hard-edged wedge.** A zoom on his feet shows a straight-edged dark polygon with no contact
   falloff -- it reads as a hole in the floor, not a shadow. The shadow term has no penumbra and no occlusion test.
1. **The platform does not read as a platform.** Rails exist (20 m steel bars at z +-0.72, y 0.19, 26 sleepers) and
   the set covers 57% of the frame, but the paint reads as a dark room of beams on a lavender floor: no track
   vanishing point, no platform edge, ballast lit to a flat wash. Next step is a camera along the track to prove the
   rails converge, then material and geometry work -- not a blind retune.
   Progress: rails brightened 0.52 -> 0.82 with a 0.14 m section, ballast darkened 0.24 -> 0.15 so the bed is a shape.
   Two of three frames changed (md5 differs); the third is unchanged because no rail is in it. The rails still do not
   pass anywhere near where the actor stands, so the set remains unreadable at character distance.
2. **Gait phase uses absolute film time**, so a cut mid-stride jumps the cycle. Should be seeded per shot.
3. **Captions clip the bottom edge on downward-tilted shots** -- the `y0 > 0.70` clamp bounds the lane, not the tilt.
4. **`tools/wubu_selftest.sh` field indices are still wrong**; STATIC/WALK classification is not trustworthy yet.
5. **A travelling mark can leave the frame** -- `plancheck` flags the end point, the documents ignored it.

## Defect: the shoe does not follow the foot

Mine, introduced by the gait fix and visible in the first walking shot: the legs swing and a white sneaker hangs detached in
the air under him. `film_cast_body.c` builds the shoe as its own island in the rest mesh -- `mk_rbox(m, v3(lx, o.y + 0.084u,
lz + 0.20*hd), ...)` twice, a sole and an upper -- at the position the foot occupies when the leg is straight. The leg then
rotates 0.55 rad about the hip. If the shoe island is not weighted to the leg joint, the leg swings out of it.

Checked against the platform's own character spec rather than guessed (create.roblox.com/docs/art/characters/specifications,
last updated 2026-06-16): a Classic/Normal avatar is head .5-.  , arm .25 x 1.5 x .25, torso .85 x 1.7 x .7, **leg .25 x 1.4 x
.5 studs**, total 3.6 studs tall, and "characters must face positive Z and stand up in positive Y". So the foot belongs at the
bottom of a leg that is 1.4 studs (39% of the body), and the shoe is a foot, not a separate accessory -- which means it must
be part of the leg's own transform, not a rest-pose box beside it.

Next: weight the shoe island to the leg joint (or draw it through the joint's transformed frame), then re-render the walk and
look for the shoe at the ankle in every frame.

## Measured: no lens height makes the track read

One shot at lens heights 0.15 / 0.60 / 1.20 / 1.90 m, same angle, four frames side by side. The track does not read at
any of them, so the staging was never the problem:

- the ground reads as a flat black band at every height. MEASURED, and this is the correction: it is not black and not
  unlit -- rows 1050-1200 average **luma 43, max 56, and uniform**, i.e. a mid-dark surface with no detail anywhere.
  Two red-tint probes (quad and 1 cm slab) were read as "no red" off a downscaled PNG, which was a misread: a tint that
  lands at mid-dark red is indistinguishable from black at 300 px. The floor is drawn and lit; it is featureless;
- the figure floats: his legs end with white sneakers hanging about 15 cm over that black plane, in all four frames;
- the "sleepers" present as a thin handrail -- bars, not ties;
- the signal head reads as a louvre-faced box at chest height.

Ground-level reference says a ground shot is the lens within ~15 cm of the floor and LEVEL, which turns the floor into a
textured foreground; even that does not help while the floor is unlit. Next: find why the ballast quad is black while
the boxes a few centimetres above it are lit -- a surface the light ignores is not a material problem.

## Found: the floor's UV repeat arguments are inert

Changed the ballast bed's texture repeat from 12 x 4 to 80 x 22 over its 32 x 9 m -- a factor of 6.7 -- and the rendered
frame differed by **0 of 921,600 bytes**. Not "looked the same": byte-identical. The repeat arguments on that draw path
go nowhere, which is why every attempt to give the ground detail by scaling its tiling has produced the same flat value.
The sampler is clamping, or the UVs are being taken from something other than those two numbers.

That also retires the earlier reading of the same area: the bed is not underexposed, it is a 16 x 16 texture (film_sets.c
line 141: `floor_tex.w = floor_tex.h = 16`) with approximately nothing in it, drawn at a repeat that is ignored. Two numbers
to fix, and the first one is that the arguments are inert at all.

## WITHDRAWN: "the bed draws one triangle of two"

The counter is branch-dependent, so it cannot support that claim. `excl` in `wu_tex.c:131` is a real edge index -- 0, 1
and 2 exclude an edge, anything else excludes nothing -- and `tex_tri` increments `*written` at two separate sites
(158, 184) that serve different paths. Passing -1 for both triangles drove the count to 0, not 2, which is impossible if
the count meant "triangles drawn". So `written 1` was the counter talking, not the rasteriser. Claim withdrawn; nothing
in the render changed either way (0 of 921,600 bytes on the revert).

What survives: the ballast repeat 12x4 -> 80x22 changed 0 bytes, which is still unexplained and still the thing standing
between the ground and any detail.

## FOUND, numerically: the ground is not in the frame. At all.

Tinted the ballast bed pure green (0,1,0) and counted green-dominant pixels across the whole 720x1280 frame, sampling
every second column: **0 pixels**. Not few, not dim -- none. The build was not stale (binary hash changed when the repeat
did, c6b26bb5 -> 03b2cd00), so this is the renderer, not the toolchain.

So the bed is drawn and lands outside the picture, which retroactively explains the whole sequence: the black band at the
bottom of every platform frame is not the ground, because the ground has never been in the picture. Every property I tried
to change about it -- tint, slab-vs-quad, UV repeat 12x4 vs 80x22 -- was invisible for the same reason, and the "inert
arguments" reading was a symptom, not the disease.

Cause to prove next: the lens is aimed at the actor's face from ~6 m at 1.2-1.9 m, so a ground plane that starts 4.9 m
ahead projects below the bottom edge. The framing solver solves for the head and never checks that the ground contact point
is in frame. The fix belongs there: a shot must be rejected (or the look target tilted down) when the actor's feet at y=0
do not project inside the frame with margin. Every shot in every film needs re-checking against that rule once it exists.

## Four probes, all zero: the ballast draw contributes nothing to any frame

| probe | expected | measured |
|---|---|---|
| tint pure green (0,1,0) | green floor | **0 green pixels** in 720x1280 |
| bed raised to y = 1.20 (at eye height) | green across frame | **0** |
| UV repeat 12x4 -> 80x22 | different tiling | **0 of 921,600 bytes** |
| bed split into 32 tiles, near-plane dropout per tile | front tiles draw | **1 tile reports a write, 0 green** |
| shadow bias 0.060 -> 0.350 (acne hypothesis) | floor lights up | **0** |

Tiling kept (1 quad -> 32 tiles is right on principle: `tex_tri` returns if ANY vertex is behind the near plane, and a
32x9 m bed straddles the camera on every shot standing on it, so one quad can never survive). It changed 197 bytes of
2.76 MB, i.e. nothing. Bias reverted to 0.060 -- it was not acne.

So five hypotheses are dead: framing, occlusion, tint, UV inertness, shadow acne. What is left is that the pixels never
get written at all. Next step is instrumentation at the right place: count actual writes inside `tex_tri` rather than the
`written` counter, and print the near-plane test for the exact tile vertices in shot 5.

## SOLVED, the mechanism: the ground is OCCLUDED, not missing

Emissive green bed at y = 2.00, above everything else in the set: **2196 green pixels, rows 317-439**. The same bed, same
emissive path, same green, at y = 0.01: **0**. The draw path and the geometry are fine -- something drawn over the ground
hides it, and every property I have been changing (tint, repeat, bias, tiling, framing) was being applied to a surface that
was behind another surface the whole time.

So the platform's black floor is somebody else's geometry sitting on top of the ballast, and the ballast itself has never
been visible in a single frame of any film. Next: bisect the bed's height (2.00 visible, 0.01 invisible) to bracket the
occluder's y, then find the draw at that height and decide which of the two surfaces belongs there.

Screen coords from WU_BED_DEBUG also rule out the near plane for the tiles at bz=0: view z runs 1.97..10.79, all positive,
and tile x-4 projects to (-833,1094)-(459,842), i.e. inside the frame.

## Contradiction to resolve: the ground answers to the bed's HEIGHT but not its COLOUR

Bed at 0.226 with tint (0.15,0.14,0.13): ground rows 1050-1200 mean **69.2**, std 4.86.
Same bed, tint (0.30,0.31,0.34) and repeat 1.5x1.0 -> 14x8: mean **69.2**, std **4.86** -- byte-identical.
Binary hash proves the build is live (d59bef80 -> 40b294d7 on the tint change alone).

Both cannot be true of one surface. Either raising the bed to 0.226 exposed a DIFFERENT surface at that exact height
(z-fight or draw order: the bed and a platform top may both sit at 0.226, and the later draw owns the pixels), or the
43 -> 69.2 change came from the bed doing something other than being seen. Next: draw the bed at 0.226 with an emissive
green tint -- if green appears, the bed owns those pixels and the colour path is broken; if it does not, a second surface
at 0.226 owns them and the bed must move above it.

## The yellow square is not the train's headlamp

Counted warm-yellow pixels (R>200, G>170, B<150, R-B>70): **470 before, 470 after** gating the headlamp to the train's
own visibility. So the square at his shoulder is another emitter. Also learned: the train body itself writes 18 pixels at
rows 497-500 on this shot -- the whole train is effectively out of frame, which is why a lamp with no body looked like a
floating square. The guard stays (a child drawn only when its parent is in frame is right on its own terms) but it is not
the fix for what is on screen.

Next: enumerate the emissive draws -- `film_street.c` lines 168, 207, 214, 255, 460, and film_sets' practicals -- and
gate each behind its own object's visibility, then recount. The square is 44x44 px at full res (~1880 px), which is a
0.3-0.5 m quad at that distance, not a lamp lens.

## The yellow square IS the train headlamp, and it floats because the train is nearly black

Bisected the emissive draws with `WU_NO_EMIT=<line>` (kept: the gate prints which __LINE__ it skipped). Yellow-pixel counts
per skipped site: 177 -> 470, 216 -> 470, 223 -> 470, **271 -> 140**, 477 -> 470. So the square is the headlamp at
film_street.c:271, and skipping every emissive in the file gives 470 -> 140, the residue being his orange hair.

It is not misplaced. It is a 1.0/0.92/0.62 emissive lamp sitting on a body whose panels are tinted 0.11 -- so the body
prints 18 visible pixels on this shot and the lamp prints brightly on nothing. A distance gate at 25 m changed nothing
(the train is near); the fault is contrast, not culling.

Next: raise the train body's panel tints and give it a rim/edge light so the lamp belongs to something visible. That is a
lighting pass on rail_train, not another gate.

## Fixed: the missing legs were MY regression, and the yellow square is gone

**Legs.** Rotating hip, knee and foot by the same 0.55 rad accumulated to 1.65 rad down the leg and folded it up inside
the body -- rendered, he had no legs at all. Joint rotations are cumulative, so the "rigid chain" idea was exactly wrong.
Hip only; legs read again, and the shoe still lags, which is the separate weighting problem.

**Headlamp.** The body is 4.60 x 0.95 x 1.30 centred at z = g_train_z, and the lamp sat at z = 0.10 -- inside the body --
yet printed as a bright square, because emission is added without a depth test (body tinted green gives 7,941 pixels at
rows 484-648, so the train is squarely in frame). Moved to the nose at g_train_z + 0.68: the floating square is gone from
the frame.

## Superseded reading: the bed draws one triangle of two

Instrumented the draw (`WU_BED_DEBUG=1`, kept in the tree): `bed quads written 1` on every frame -- one triangle of the two
in the quad -- with the texture present (16x16, pointer valid). A 6.7x change to its repeat produced 0 differing bytes, and
now the two facts agree: what the repeat does to the bed cannot be seen because most of the bed is not on screen. The band
filling the bottom of those frames is therefore NOT the ballast bed, which has been true all along and explains why no
amount of work on the bed changed the picture.

Next: two things, in order. (1) Why one triangle and not two -- a half-rasterised quad is a raster bug that would also put
a diagonal seam in any large floor. (2) Where the visible ground band actually comes from, since it is not this draw.

## Reference grammar, four films measured

| film | duration | cuts | mean shot |
|---|---|---|---|
| _RobloxStories 2128519536626598319 | 113.17 s | 77 | 1.47 s |
| _RobloxStories 2128525142791798784 | 105.9 s | 48 | 2.21 s |
| _RobloxStories 2128536490276008075 | 119.88 s | 95 | 1.26 s |
| roxisstory 2128554674433540470 | 63.41 s | 14 | 4.53 s |

Cut rate is not what makes my films read wrong: the genre spans 1.26-4.53 s per shot and mine sit inside it. What
it has that mine did not: a locked or deliberately placed camera, a body that performs, and cuts to the object the
line names.

## Fixed this pass: tiling, the ground, and the contact shadow

**Textures could not tile at all.** `tex_sample` clamped at both edges, so any uv past 1.0 read the edge texel: the ballast
bed was tiled 14 times across a 4 m slab and sampled one colour everywhere. Proof: +-64/255 of grain in the tile moved the
rendered standard deviation inside the bed by 0.2. After wrapping the out-of-range part only (so every existing 0..1 texture
stays bit-identical) the same measurement moves 40.37 -> 47.72.

**The ground's checkerboard was the sampler aliasing, not the shadow map, the tiles or z-fighting.** Eliminated in order:
flat-grey texture in the same slot removed the pattern entirely (so it was the texture), bias 0.060 -> 0.200 changed nothing,
bed raised 0.226 -> 0.248 changed nothing, one tile removed it (but also removed the bed from the crop, so that test was
confounded and was not used). With no mip pyramid a fine grain at a grazing angle is below the pixel footprint and turns into
moiré. Until the sampler gets mips the ground carries low-frequency blotches: nothing above the pixel scale, nothing to alias.

**The contact shadow existed and was never switched on.** `g_planar_shadow` was initialised to 0 and set from nowhere, so no
character in any film ever stood on its own shadow. Two further faults once enabled: it painted an opaque polygon in a colour
derived from `darkness` (68,70,75 on a floor near 40 -- the "shadow" was *lighter* than the platform and read as a pale plank
across his legs), and it was handed `stand_on + 0.002` where `stand_on` is a **flag, not a height**, putting the plane at
y = 1.002 and the silhouette across his hips at hand height. Now: alpha-blended darkening at the cast's own `pa.y`, stretch
clamped to 2 m so a grazing key cannot blow the silhouette out to four times his height, and WU_NO_PLANAR / WU_PLANAR_DEBUG
left in for bisecting.

**And the "black band" I spent the longest on was the caption's own outline** in rows 908-984: it survived hiding the set AND
hiding the actor, and zooming showed the black in the type. Recorded so it is not chased again.

## Fixed: film documents could not carry a sky (and the sky pass had no caller in the TOON pipeline)

`FilmSky` (13 fields), `sky_from_film` and `sky_apply` all existed, `film_light_sky` read `shot->sky`, and `film_draw` called
the pass — but no film document could express a backdrop (`filmc` had no `sky` key at all), so `shot->sky` was a zeroed record
in every film ever built and the pass never ran. The TOON films additionally never go through `film_draw`, so even a filled
record would have been ignored: `sky_apply` had no caller in that pipeline.

Now: `filmc` parses an optional film-level `sky` object (zenith/horizon/ground/gamma/sun/sun_radius/sun_soft/sun_col/glow/
glow_pow/strength), emits a `TOON_SKY` constant plus `TOON_SKY_ON`, and `toon.c` sets `fs.sky` on every shot and calls
`sky_apply` after the set is drawn (it only fills pixels the depth buffer leaves empty).

Measured on shot 8 of notforme, rows 5/60/140/220 mean luma: **50.8 / 50.9 / 50.9 / 50.7 (flat, std 4.2)** before, and
**42.7 / 43.6 / 43.6 / 46.4** after — a real vertical gradient with the horizon brighter than the zenith.

**REGENERATOR DRIFT, unresolved and important:** rebuilding `tools/notforme_script.h` from `films/notforme.json` with a fresh
`filmc` changes `TOON_TOTAL` from **29.011f to 60.673f** and rewrites 629 lines. The checked-in headers are stale against
their documents by roughly half the film. I did not take that regeneration as a side effect of adding a sky: the two lines
were inserted into the existing header, and the drift is recorded here as its own defect.

## Fixed: the compiler overrode the author, and the framing solver had the wrong body height

**Every checked-in script header was shorter than its document.** Measured by regenerating each film with a fresh `filmc`:
nine 39.568 -> 43.816 s, notforme 29.011 -> 60.673, streetlight 30.950 -> 36.128, theclosed 24.275 -> 29.439, thegreen 28.115
-> 32.639, thelamphill 38.804 -> **86.673**, themark 22.948 -> 28.514. Two separate causes:

1. `q->dur` (the shot's own `"dur"` in the document) was parsed and then **never used** — `s->dur` was always set from the beat
   bounds, so the compiler silently overrode the author. Authored duration now wins; the bounds remain the fallback.
2. A shot with no duration compiled to **0.0 s** — themark opened on a shot that occupied no frames at all while still
   holding a row in every table. Floored at 0.30 s, with a warning naming the shot.

All seven headers are regenerated from their documents and all seven still build and render.

**The framing solver assumed a 1.92 m actor; this cast renders at 2.57 m.** Measured on notforme shot 0: lens 6.64 m away,
frame covers 4.83 m, hair at row 288 and shoe sole at row 970 — 53.3% of frame height, so 2.57 m. Every size class was
therefore 34% tighter than the class asked for; a nominal "full body" was a 133% body on screen. After the correction
notforme's hair top moves 22.5% -> 29.7% of frame height.

**The lane's distance came from nowhere.** `cam_for` — the default framing for a shot with no plan — was hard-coded at
3.10 m for a 2.57 m actor behind a 40 degree lens, and that frame is 2.26 m tall at the subject: **smaller than he is**, so
the lane clipped the top of his head. It now computes its radius from the class it reports (0.85, which is what the old
3.10 m actually delivered, not the 0.72 it claimed) with the same 4.5% push-in across the film; it also read `*want` — an
OUT parameter — before assigning it, so one revision framed every lane shot from an uninitialised double for the length of
this session.

**Correction to my own measurement:** "themark hair top row 0" was a **false positive**. The colour test for the cap matched
the brown tree trunk at the top of the frame; the frame itself always had the head at ~24% with clean headroom. nine was the
only film actually clipping, and it now sits at 6.1%. Successive zoomed frames confirmed both.

## Fixed: the fence stood between the lens and the cast, and the contact shadow was a hole

**The platform fence was in front of the actor.** It sat at z 1.34 while every mark stands at z 1.55 and the lens works from
the platform side, so the rail crossed the cast at hip height and cut his legs off in every shot of the set — the "he is
standing behind a fence" read is literally that. Moved to z 1.85, behind the waiting position.

**Two planar shadows were drawn on one spot.** On a single-cast shot `pb` sits on `pa` and both projected silhouettes were
composited, so a 38% darkening landed twice. The second is skipped unless it is genuinely elsewhere.

**`shade_tri_x` ignores alpha on this path.** Verified twice: (26,27,32) with alpha 97 rendered the platform **pure black**
(minimum luma 0 in the patch), and (74,80,98) with the *same* alpha rendered the floor exactly — the triangle is written
opaque either way. So a planar shadow **is** its colour, and the colour has to sit just below the surface it falls on: the
platform reads 77, so the shadow is (52,56,68). The near-black blob baked into the cast mesh at his feet was also authored
for a renderer that drew no character shadow, and is lightened to an AO shade now that the projected one exists.

Wrong turns on the way, recorded so they are not repeated: I chased the black patch as an acne artefact (bias 0.060 -> 0.200,
no change), as z-fighting (bed 0.226 -> 0.248, no change), as the train's undercarriage (tint 0.11 -> 0.24, no change) and as
the baked blob (colour change, no change), before disabling `shadow_planar` outright proved it in one render.

## Fixed: no depth of field, no visible arms, and a ballast checkerboard

**The TOON pipeline had no aperture.** `wu_dof` has been in `src/` the whole time and `film_cut` wires it, but no TOON film
could reach a focus record, so every frame rendered sharp from the sole to the far street — the largest single difference
between these frames and the references, where the background is a bokeh wall (reference 6, 60 s, 44 cuts @0.12, every cut
a tight figure against a blurred street). The focal plane is now the distance to the cast's mark, the band is 55% of it, and
three levels reach a 6 px radius. Measured on notforme shot 6: background edge energy **2.77 -> 0.96**, subject **9.64 ->
10.09**, subject/background ratio **3.48 -> 10.51**.

**The arms were drawn and could not be seen.** Tinting the sleeve pure magenta put **5,091 px** of arm on screen — the limbs
existed, at 78% of the shirt's value, which is an 8/255 step on a teal costume: one slab with a head. The sleeve break is
58% now, and the arm hangs at 2.90 head half-widths instead of 2.10 so it clears the torso's own silhouette.

**A ballast tile can only show four tones.** The stone hash took 16-texel blocks, so a 64x64 source held 4x4 distinct
stones and the platform rendered as ~0.5 m squares in a chess pattern — on a railway. 4-texel stones give 256 tones over the
same tile and the surface reads continuous.

## Added: keyword runs in captions, and a measured sunset preset

**One fill colour per line cannot say what the references say.** Both reference shorts colour a single word and leave the
rest white. `text_face_blit` had one colour for the whole string, so the line is now drawn as runs: text between asterisks
goes in `hi`, the asterisks never draw, and the line stays centred as one string. All outlines are drawn before any fill, so
a run's outline cannot bite into its neighbour's fill, and runs break only at the asterisks, so the seam lands in the gap
between words. Every caption setter was switched — there are two, which is why the first attempt drew "nobody *else*" with
the markup still visible: one setter had the runs path and the other painted over it.

**A sunset is measured numbers, not a gradient.** Reference 7 (a side-by-side ORIGINAL / "100% CODE" proof reel, 1920x1080,
13.056 s, 3 cuts) samples to magenta (192,32,112) with a cream glow near (224,208,176) in both panels. Those numbers are now
`{"sky":{"preset":"sunset"}}`, emitting zenith 176/32/112, horizon 224/208/176, ground 32/128/160, sun (208,192,160).
Rendered on the rail set: a warm horizon instead of a flat navy band. **Correction to my own first read:** I called the
result an exposure mismatch and it is not one. Measured on that frame, sky rows 60-300 sit at **183-195** and the platform
at **78-95** — a ground-to-sky ratio of about 0.45, which is what dusk actually looks like. The frame only looked black in a
400 px thumbnail; the numbers did not support the claim and it is withdrawn.

## Fixed: the film said it was raining and the compiler said it was clear

`notforme`'s first caption is "rain" and its document carried `"weather": ""`. `filmc` tests the value for the substring
"rain", so an **empty string compiled silently to clear** — `TOON_RAIN[16]` was all zeros, and nothing in any log said the
film had no weather. The document now says `"weather": "rain"`, `TOON_RAIN` is all ones, and the rendered frame is streaked
with rain. The compiler also warns now when `weather` is present but empty, because "unanswered" is not "clear".

## Fixed: the mittens hung off the sleeves, and the cast sat 24 levels above the ballast

**A glove cleared its own sleeve by 2.5 cm.** The mitten's centre sat 1.10 sleeve-radii below the sleeve's end with a
half-height of 0.95, so the wrist was outside the arm and the hands read as blocks floating at his hips. Telescoped to 0.55:
the wrist is inside the sleeve and there is no gap to see.

**The near practical is the only thing separating the cast from the ground.** Measured on notforme shot 6: cast head mean
**(87,74,82)** against a platform at **(63,64,82)** — 24 levels, a silhouette at phone size. The standard lamp beside the
timetable is the only practical within 3 m of the standing mark, so it is the one that matters: 6.0 -> 9.5 takes the head to
**(108,94,101)** with the platform unmoved, a 45-level separation.

**Wrong turn, recorded:** I cut the head's albedo to 74% believing it clipped to white. It does not — sampled at full frame
the head is (87,74,82), dark, and the "white metal" was a 300 px crop upscaling a small bright patch of cap. Reverted; the
darkness was the rig's, not the material's.

## Added: a signed score badge, and what it took to make one drawable

Reference 8 holds a white "IQ" plate at the top of frame for a whole clip with a number under it that changes sign across
cuts. Nothing in this renderer could draw one: the HUD had a tag and a system panel, both fixed strings. `toon_hud_score`
now draws the plate, the label and a signed number coloured by sign (red below zero, green at zero and up, gold from 1000),
and `TOON_SCORE[]` carries it as a parallel table next to `TOON_RAIN[]` so nothing positional moves in the shot row.

Two things went wrong on the way and both are the same old disease: the plate was 52 px with the label at 0.30 of its
height, so the glyphs ran off the top edge of their own plate (fixed: 64 px, label at 0.42); and the compiler refused
`snprintf` because `toon_hud.c` had never included `<stdio.h>` — it had never formatted a number before.

## Measured: the ballast footprint is 25 texels per pixel, and tap-averaging cannot fix that

Added `tex_sample_avg` and a per-row footprint measurement in `tex_tri`: the rasteriser walks the row once to find its first
and last covered pixel, evaluates u,v at both ends (and one scanline down, because on a receding floor the COLUMN step is the
one that covers texels and the row step is tiny), and asks the sampler for a box over that footprint.

What the instrument says, and it is the useful result: the ballast's footprint is **up to 25 texels per pixel**. A 4-tap box
over a 25-texel span covers **16% of the area**, so it costs **15% of frame time** (4.5 s vs 3.9 s on one frame) and leaves
the image unchanged — measured sd 25.1 vs 25.2 before and after, twice, with two different foot-print rules.

**Conclusion: tap-averaging is the wrong answer to this.** So the pyramid got built: `tex_sample_mip` boxes the source down
level by level on first use, cached by source pointer, and `tex_tri` picks the level from the row's footprint.

**The pyramid is also not a win on this content, and that is the second honest answer.** Measured on notforme shot 6 against
plain bilinear: mean absolute difference **0.17 levels**, peak **10** over **39 pixels** of 921,600, and the frame takes
**9% longer** (0.86 s vs 0.78 s, best of two; an earlier reading of 3x faster was page-cache noise, not the filter). The
ballast was the aliasing case and it had already been fixed by making the texture low-frequency, so nothing in frame now
covers many texels per pixel and the pyramid has nothing to do.

Both paths stay behind `WU_TEXFILT=1` as the comparison baseline and are **off by default**; with them off the frame is
**byte-identical** to the pre-change render (md5 4899d6509191fbb4b68b3f306ed61d77), which is how a switch should behave.
What would make the pyramid pay: a real material at a real repeat (gravel, brick, fabric), which is an authoring decision,
not an engine one.

Two implementation faults found and recorded: the first version took a tap COUNT and stepped one texel per tap, so the blur
never spanned the footprint at all and the render came back identical; and the first footprint rule measured only the row
direction, which on a grazing floor is the direction that is nearly constant.

## The good walk had no caller in the renderer that makes the films

`gait_pose` (film_gait.c) samples a keyed clip and folds the knee with `ik2` so the stance foot stays planted; it has a
gate that measures foot skate in millimetres and a control build (`WU_GAIT_NO_IK`) that prints what the FK-only walk
costs. It was wired into **film_draw.c**, which the TOON films do not link — `make filmgen` links toon.c and never
film_draw.c or film_cut.c. So every produced film walked on `toon_actor.c`'s P_WALK: one hip joint, a sine, no knee, no
planted foot. The measured ledger line "gait phase uses absolute film time" was also wrong twice over: `cut_local_at()`
already subtracts the shot start, and the gait never ran at all.

**What was done.** `gait_pose_phased(c, t, phase, out)` samples the clip at `t + phase` while `advance` stays a function of
`t`, so the joints can be seeded without teleporting the body. `toon_actor`'s P_WALK branch calls it on the same
`FilmCast` the actor already owns and reports the drop it applied, which `toon.c` subtracts from the mark so he does not
sink. `film_cut.c` no longer restricts walking to `WU_SET_WOODS` — a walk is two marks more than a centimetre apart, on
any set.

**Verified:** with a walk target added to thegreen shot 0, `WU_GAITDBG=1` reports `pose 4` and a drop that varies per
frame (0.055, 0.051, 0.047, 0.043 over 0.1 s) — the solver is driving the production pipeline. Rendered frame 14 shows the
legs in a stride.

**It ships OFF (`WU_TOON_GAIT=1` to enable) because the render showed the next defect in the chain, and the cause is now
measured rather than guessed.** Same frame, same shot, only the flag flipped:

- `WU_TOON_GAIT=0` (sine walk): **both shoes sit on their ankles.** The binding is fine.
- `WU_TOON_GAIT=1` (planted-foot gait): the ankles are bare and one shoe lies flat on the ground ~20 cm away.

The IK residual is **0.000 on both feet** and the foot targets are exactly on the ground (`y 0.060`), so the solver is
right and the shoe is wrong. Cause: `solve_pose` builds each bone matrix from the **rest segment (knee -> ankle) mapped to
the posed segment**, so a vertex weighted to the ankle rotates about the **knee**, not the ankle — a 0.4 m lever, and a
25 degree shin tilt swings the shoe ~17 cm. Under the sine walk the shin stays near vertical, so the lever never shows.
The rig has three joints per leg and no bone whose head is the ankle, which is exactly what a foot needs.

**The fix, designed but not built:** a fourth joint per leg (`sole`) at the ankle, parented to it, rest offset a couple of
centimetres down, with its pitch written as **zero** — under this rig an unrotated child segment maps to itself, so the
shoe would transform about the ankle and stay level. Then re-weight the shoe island (the bottom 10 % of vertices, which
`film_cast_body` already binds rigidly to the foot joint) to `sole`. Turning the walk on before that replaces a skating
walk with a shoe that flies off the leg.

## The crowd has one caller, and no shipped film reaches it

Reference 11 (`@averyrunsai`, 11 shots, 1.97 s mean, in band on luma/p95/saturation) gets its scale from **ranks of twenty
figures behind a hero**. Reaching for the engine equivalent found this: `film_street_crowd()` has exactly **one** caller,
`film_street_city.c:489`, and no shipped film reaches that branch. Measured, not assumed — `WU_CROWD_N=24` was set with a
debug line inside the massing loop:

| film | crowd_massing printed |
|---|---|
| thelamphill | nothing |
| thegreen | nothing |

so the function never ran; an earlier "the crowd costs 2x frame time" reading was noise on a frame that had no crowd in it.

**What was added:** `film_crowd_massing()` — N figures in ranks, positions and tints from a hash so the crowd is identical
on every frame and every rebuild, drawn only when `WU_CROWD_N` is set. It is wired at the end of `film_street_crowd()`, i.e.
wherever the existing crowd already runs, and it is byte-identical when the variable is unset.

**CORRECTION, same session.** The paragraph above said no shipped film reaches the crowd. That was **wrong**, and the test
that contradicted it is this one: `streetlight` is six shots on `WU_SET_CITY` (5), which *is* the set that calls
`film_street_crowd()`. Re-running with `streetlight` rebuilt (the earlier runs used stale binaries -- `make filmgen` had only
been run for thelamphill and thegreen) prints `crowd_massing: 24 figures at z 0.20`, so the crowd is reachable today. The
lesson is the one this file keeps relearning: *hash the binary when a change seems inert.* Testing a stale build is
indistinguishable from testing code that does nothing.

**What was measured after that, in `streetlight`'s widest shot (size 0.375, t 21.5 s):**

| placement | figures projecting inside the frame |
|---|---|
| 5.4 m from the eye, 0.60 m apart | **3 of 24** |
| 26 m from the eye, 0.90 m apart | **0 of 24** |

and in the rendered frame at 5.4 m **none of those three is visible** -- they sit behind the actor or in unlit shadow. So the
massing is placed, counted and reachable, and it still does not produce a crowd. The measured reason: a 9:16 frame is
narrow (0.235 x depth half-width), so a rank of eight bodies only fits from about 5 m out at 0.3 m spacing, which is body
overlap. Reference 11 gets twenty figures into the same aspect by **authoring a shot for the crowd** -- camera back, figures
far, hero in the foreground -- not by bolting figures into a shot composed for one man.

**The next job is therefore not a constant to tune: it is a crowd shot.** The instrument is in place (`WU_CROWD_N`,
`WU_CROWD_DEBUG` prints how many of N project inside the frame), so the work is to author a wide with the lens pulled back
and prove the count in the debug line before it goes in a film.

## imgdiff: the instrument that ends "it drew nothing"

Three separate times in this session a visual change was declared absent on the strength of a side-by-side glance: the shoe
under the IK walk, the crowd at three different placements, the crowd again after a brighter tint. Twice the change was
real and small (1.5 % of the frame) and once it was genuinely occluded. A glance cannot tell those apart, and an md5 only
says *that* two frames differ.

`tools/imgdiff.c` reports **how many pixels differ, what per cent of the frame that is, and the bounding box of the
change**, with a self-diff control that must print "identical". First real use, the crowd wide in `streetlight` (frame 610,
crowd 0 vs 20):

| placement | px differ | % of frame | max delta | bbox |
|---|---|---|---|---|
| ranks straight back from the hero | 13,881 | 1.506 % | 40 | x 250-448, y 492-714 (28 % x 17 %) |
| same, crowd tint raised 1.7x | 15,485 | 1.680 % | **62** | same box |
| ranks along the street axis instead | **22,393** | **2.430 %** | **109** | x 83-225, y 488-734 (20 % x 19 %) |

and the crop's own statistics settle the question the eye could not: with the back placement the crowd region's p95 stayed
at **97** either way -- the figures sat at exactly the luma of the shopfront they were standing in front of. The ranks were
drawn, dark, and behind the facade. Side placement puts 1-2 bodies in frame at the left edge; the rest fall outside a 9:16
frame whose half-width at the hero's depth is 0.5 m.

**Conclusion, measured:** the massing works and is now per-shot (`crowd` in the document -> `film_set_crowd` ->
`film_crowd_massing`, camera-basis placement, `Cam.fwd` sign corrected by measurement), and it cannot produce a crowd in a
shot composed for one figure. Reference 11 gets twenty figures in the same aspect because its crowd wides put the lens ten
metres back. The crowd shot has to be authored, then proved with `imgdiff` -- not tuned inside a close-up.

## The counter was lying: cam_project takes view space

`crowd_massing` printed "0 of 24 figures project inside the frame" on a frame where **twenty-plus figures were plainly
standing behind the hero**. The cause is one line: `cam_project()` — as its own callers show (`cam_view(cam, p)` in
`wu_shadow.c:150`, `wu_tex.c:185-187`, `wu_tests_dof_26.c`) — takes a **view-space** point, and I handed it a world point.
Measured nonsense was the tell: u -2365 px, v -344 px, z 2.00 for a figure that stood 14.7 m away in view depth. With
`cam_view()` wrapped around the point the same frame reads **24 of 24 inside the frame, u 319-364, v 608-611, view z 14.7**.

Two lessons, both cheap and both already true elsewhere in this tree:

* **A debug counter is an instrument and can be wrong.** It is not evidence until it has been checked against something
  visible; the crowd was there and the counter said no.
* **An engine API that silently accepts the wrong space** costs an hour. `cam_project(world)` compiled, ran, and returned
  plausible-looking pixels; only the magnitudes gave it away.

**The crowd wide is now real.** `streetlight` shot 10 carries `"size": 0.10, "crowd": 24`: the lens pulls back ten metres,
the hero drops to a tenth of frame height, and the ranks read as a mass of bodies behind him — `imgdiff` on frame 609
measures **20,687 px differing (2.245 % of frame), max delta 84, bbox 33 % x 18 %**, against a self-diff control that prints
identical. Reference 11 fits twenty figures in 9:16 by doing exactly this; the earlier three placements failed because they
tried to squeeze them into a close-up.

## A derived file without a dependency is a file that lies

Adding `int crowd;` to `ToonShot` broke **five of six films** at compile time with `'ToonShot' has no member named 'crowd'`,
while `streetlight` -- the one whose header I had regenerated by hand -- built fine. The header is documented as a cache of
`films/$(FILM).json`, and nothing in the build regenerated it, so every film compiled the renderer against a struct that
disagreed with its own document.

The fix is a rule, not a habit:

```make
bin/filmc: tools/filmc.c
	$(CC) $(CFLAGS) -o bin/filmc tools/filmc.c -lm

FILM_HDR = $(if $(FILM),tools/$(FILM)_script.h,)

tools/%_script.h: films/%.json bin/filmc
	bin/filmc $< $@

filmgen: bin/filmc $(FILM_HDR) $(OBJS)
```

Verified both directions: touching `films/thegreen.json` regenerates `tools/thegreen_script.h` (mtime newer), running twice
in a row invokes `bin/filmc` **zero** times (still incremental), and setting `"crowd": 7` on a shot and rebuilding puts a
literal `7` in that film's `TOON_SHOT` row -- then reverting it puts `0` back. Six films re-rendered clean afterwards:
thegreen 18 shots/27.80 s, themark 15/26.60, theclosed 13/23.70, notforme 16/38.00, thelamphill 24/57.50, streetlight 19/22.30.

## A crowd reads at the edges, not in the middle distance

Five placements were measured with `imgdiff` before one read as people. The numbers, all on `streetlight` frame 609, crowd
0 vs N, self-diff control identical:

| placement / palette | px differ | % frame | max delta | verdict (vision) |
|---|---|---|---|---|
| ranks back from the hero, saturated tints | 13,881 | 1.506 % | 40 | invisible |
| back ranks, tint x1.7 | 15,485 | 1.680 % | 62 | coloured slabs |
| along the street axis | 22,393 | 2.430 % | 109 | 1-2 bodies at the edge |
| back ranks, mid-tone coats | 21,332 | 2.315 % | **38** | invisible again |
| **ring: half in front, half behind** | **451,535** | **48.995 %** | **204** | **reads as a group** |

The ring wins for a reason that has nothing to do with tint: **a body between the lens and the subject needs no detail to
read**. The foreground ranks are big, mostly soft, and half out of frame, which is exactly how a crowd is normally framed,
and their numbers in the frame come from their **shadows on the wet street** -- the 49 % figure is not 49 % bodies, and
telling that apart from "the crowd has filled the frame" is why `imgdiff` reports a bounding box as well as a count
(here 100 % x 66 %, all the way down the road).

Four frames across the shot (2, 12, 24, 34) hold: the same group, no popping, nobody walking through the hero. Two
centimetres of per-figure sway at 0.3 Hz, phased from the same hash as the tint, keeps them from reading as statues and is
stable across rebuilds.

The palette is mid-tone and low chroma on purpose, and both ends are measured: `.22-.77` saturated primaries measure as
coloured slabs, `.09-.17` coats measure as nothing at all. `.20-.34` with chroma under a tenth is the bracket that survives
a night street.

## Two gates off the interpreter

`make check` ran its census through `python3 tools/test_census.py` and its duplicate scan through
`python3 tools/dupcheck.py`. Both are now C, because the build path should not need an interpreter to verify itself:

* **`tools/test_census.c`** -- walks `src/wu_tests*.c`, collects every `void wu_test_*(void)` definition and every call
  site, and does reachability from the calls made in `wu_tests.c` (the sequencer case: `wu_test_y4m_7_a/_b/_c` are reached
  through `wu_test_y4m_7`, which `test_all()` calls). Verified against the Python on the real tree -- **both: 51 defined,
  51 reachable, PASS** -- and against a planted failure: a synthetic tree with `wu_test_orphan_99` and a sequencer-reached
  pair gives **C 54 defined / 53 reachable / FAIL** and the Python the same verdict, naming the same orphan.
* **`tools/dupscan.c`** -- the exact half of `dupcheck.py`: the same name defined twice, or identical bodies (comments and
  whitespace folded out) under different names. On the real tree **407 functions, 0 duplications**, matching the Python's
  "0 finding(s)"; a planted duplicate (`helper_twice` in two files) is caught by name, `FAIL`, exit 1. Scope difference
  stated rather than hidden: dupscan scans `.c` only, the Python scanned `.c` and `.h` (576 functions in 169 files), and the
  Jaccard half stays in Python because a near-duplicate is a question to read, not a verdict to gate.

Both are wired as `make dupscan` and `make test_census`, with `bin/` rules, so `make check` can call the binaries.

## What the crowd costs, and what this box cannot measure

Five 20-frame runs of the same shot, alternating crowd 24 and crowd 0, returned **1224, 1272, 1340, 1890, 1819** ms/frame.
The spread between two identical runs is larger than the difference between the two configurations, so on this machine a
20-frame timing **cannot resolve** what 24 figures and their shadows cost. The one longer measurement -- a 69-frame run of
the shot at **1387 ms/frame** against a **1260 ms/frame** baseline for the film -- is 1.10x, which is inside the same
spread.

That is the honest number to carry: **below the noise floor, somewhere at or under 10 %**, and the earlier "the crowd costs
2x the frame time" reading stays retracted (it was taken from a frame that had no crowd in it). Measuring it properly needs
a repeatable harness: fixed frame count, interleaved runs, and enough repetitions to get a confidence interval -- not one
shot at a time between other work.

## THE MARK has no mark: a mesh that is drawn is not a mesh that renders

`themark` (26.6 s, 15 shots) is a film about a chalk mark on a tree. Shot 9 is the insert that is supposed to show
it. Measured on the shipped frame 500 and 462:

- `chanmean` on the frame: **R 69.3 / G 206.1 / B 2.28**. Not a "neon green bug" and not a dead blue channel in the
  renderer -- the blue mean is 2.28 because the frame is the inside of a leaf canopy 1.2 m from the lens, and nothing
  blue is in it. The earlier reading of the frame as "broken colour" was wrong; `chanmean` is what settled it.
- `pixcount 240 236 218 tol 22` over the top two thirds: **258 px, bbox y 916..970** -- the caption band. Zero pixels of
  chalk anywhere in the picture.
- The chalk mesh is intact at draw time: **6 quads**, corners ±0.026 / ±0.19 / ±0.010, normal (0,0,-1), colour
  255,0,255 (magenta probe), alpha 255.
- The chalk is **drawn**: a hero tree placed 2.6 m dead ahead of the camera changes **58.122 %** of the frame
  (535,651 px, max delta 195) when it is added, while the 6-quad chalk box drawn 0.36 m in front of that same tree
  changes **0 px** -- `imgdiff` reports the two frames byte-identical above threshold 4, max channel delta 0.

So: same frame, same camera, same call, same moment. A file-loaded tree renders; a `mk_box` mesh does not. That is the
defect to chase next, and it is not specific to this film -- every `mk_*` primitive in a deferred frame goes through the
same path, and the mark has been invisible in **all three chalk shots (frames 411, 462, 603) with all eleven trunks
chalked at once**.

**Lesson.** "The draw call runs" and "pixels changed" are different claims, and only `imgdiff` or `pixcount` can tell
them apart. This film's mark was declared fixed in an earlier note on the strength of the first claim.

**Two instruments added for it.** `bin/chanmean` (per-channel means + dead-channel verdict, because a channel that
stops being written reads as a colour cast that luma and saturation both pass) and `bin/pixcount` (pixels within a
tolerance of a colour, with a bounding box, because "I can see it" and "it is not there" look the same in foliage).

## The street grade ran on every film: THE MARK was a neon-green woodland

`film_post_frame` gained a "daylight grade" written for street footage -- "every street frame was rendered neutral" --
and nothing gated it. It multiplied every frame by **1.62** and then pushed chroma by **1.42**, on top of the **1.5**
already spent in `post_process`. On a mid-green albedo that stack drives red and blue negative and the clamps send them
to zero.

Measured, themark frame 100, before the fix:

- ground pixel after shading **76,133,78**; after finish **98,178,101**; after post **0,237,0**.
- `pixcount 0 255 0 tol 40`: **192,476 px** -- 21 % of a 720x1280 frame in saturated green; at frame 411 it was
  **575,846 px (62 %)**.
- only `themark` was affected, because it is the only **day** film: `thegreen`, `thelamphill` (night woods),
  `theclosed` (interior) and `streetlight` (night city) measured **0** green pixels.

**The fix is a split, not a deletion**, and that distinction is the whole entry: gating the *gain* off took `thelamphill`
from 85.9 mean luma to **63.1**, below the 75 floor -- the 1.62 was the exposure the night sets were metered with. So:

- **gain** stays for every set, except day exteriors (a sunlit wood metered **148.3** at 1.62 against a 136 ceiling, and
  **1.22** puts frames 100 and 500 at 127.3 and 134.0).
- **chroma** (the 1.42 push and the warm/cool split) is daylight-street only.
- `pp.saturation` is **1.5** for daylight street, **1.12** elsewhere: a flat 1.5 on a base that is already chromatic
  clipped the grass to **(10,182,19)** even with the grade gated.
- the grass albedo itself was 52/96/44 -- a pigment, not a material; **70/88/56** survives a chroma gain.

After: frame 500's saturation went **0.988 -> 0.499** (band 0.34-0.54), frame 100 **0.441**, and `pixcount` green is
**0 px**. The other five films re-metered unchanged where they should be (`thegreen` 79.6/0.544, `streetlight` 124.1/0.543,
`thelamphill` 80.0/0.373, `theclosed` 102.4/0.511, `notforme` 77.9/0.430).

**Residual, recorded rather than hidden.** themark frames 30 / 300 / 650 still meter **153.3 / 187.5 / 167.9** mean luma
(ceiling 136) and **p95 213-221** (ceiling 200). Those are shots that see a lot of open sky over a bright clear, so the
next lever is coverage in the set (treeline height, canopy) or per-shot exposure in the document -- not the post chain.

**Lesson.** A look that is authored for one set and applied to all of them does not fail loudly; it fails as a colour
that the meter reads as "in band" while the frame is unshowable. `chanmean` named the dead channel, `pixcount` named the
area, and only bisecting the pipeline stage by stage (`after finish` vs `after post`) found the pass.

### Correction to the entry above: the draw path is fine

A 0.40 x 1.20 x 0.40 m magenta probe box built with `mk_box` and drawn with the same `draw_mesh_deferred` call at the
hero tree's position rendered **71,920 px**. So `mk_box` + deferred is not broken, and "the mesh is drawn and 0 px
changed" was a statement about a **5 cm wide, 38 cm tall** chalk box at the edge of a telephoto insert lens, not about
the rasteriser. The mark's remaining defect is **framing**: the shot that is supposed to show it has a lens whose field
at that depth is smaller than the spacing between the chalk and the camera axis, and the hero tree added for it sits at
2.6 m on the axis while the mark is offset from it. Next step is authored, not engine-side: place the mark in the lens's
own basis (the same lesson the crowd took three attempts to learn) and verify with `pixcount 255 0 255` under
`WU_CHALK_MAGENTA`.

## cutscan was reading rgb24 as gray, and every shot count it produced is suspect

`tools/cutscan.c` opened with "cutscan `<w> <h> <fps>` (gray8 frames on stdin)" and nothing enforced it. Piped rgb24 --
which is what every invocation in this project actually pipes -- it read **a third of a frame as a frame**. It did not
crash, it did not warn, and it printed times that cannot exist: on an 83.533-second film, `cut 201.500`.

Two more defects fell out of the same file once the format was an argument:

- **A cluster is not several cuts.** The spike test returned 66 cuts on reference 12, which has about 38, because a flash
  or a handheld jolt fires on 3-8 consecutive frames (13.367/13.433/13.500/13.533/13.600/13.633/13.667 is one edit).
  A minimum gap of 15 frames (0.5 s) is now applied.
- **Motion is not an edit.** The relative test (d > 2.5 x the 15-frame median) called 14 cuts on reference 11 -- a runner
  with a handheld camera -- where ffmpeg's scene score at 0.20 calls 7. An edit is a one-frame event; the frame after it
  holds still. A candidate now must also satisfy `d(prev,cur) > 2.5 x d(cur,next)`, which costs one frame of latency and
  one buffer.

**Validated three ways, because one agreement is not validation:**

| | cutscan (now) | ffmpeg `gt(scene,0.20)` |
| --- | --- | --- |
| ref 10 (1920x804, 24 fps, 21.17 s) | 4 cuts | 4 |
| ref 11 (720x1280, 30 fps, 21.63 s) | 7 cuts | 7 |
| ref 12 (720x720, 30 fps, 83.50 s) | 37 cuts | 35 |
| themark frames 0-277 (authored) | **2.100 3.600 5.500 6.900 8.700** | **2.100 3.600 5.500 6.900 8.700** |

The film control is the strongest: five authored cuts, five detected, identical to the millisecond, with diffs of 52-75
levels (an unambiguous edit is not a judgement call).

**What this corrects.** Reference 11's shot census was published as 11 shots / 1.97 s; the corrected instrument reads
**8 shots / 2.70 s**, and ref 10 reads **5 shots / 4.23 s** (21.17 s / 4 cuts). The conclusion that real shorts run longer
than THE_SAUCE's 1.25-1.69 s band does not change -- it gets stronger, since every corrected figure is further above the
band than the one it replaces. The numbers in RESEARCH_NOTES sections 8-9 that came from the gray/rgb mismatch are marked
with the corrected figures rather than silently overwritten.

## The mark was never unrenderable: it was 609 pixels above the top edge

Five sessions of probing concluded "the chalk writes no pixel" -- 12 of 12 triangles counted as culled, `imgdiff` on
versus off identical at max delta 0, zero magenta at every placement including 1.2 m in front of the lens at 3x scale.
Every one of those measurements was correct and the conclusion drawn from them was wrong: the mesh was fine, the draw
path was fine, and the box was simply **not in the frame**.

The decisive measurement is one line of `cam_project` on the mark's own centroid:

```
q0 n 0,0,-1 world -2.43 1.57 -2.20  u 360 v -609 z 1.22
```

u 360 is dead centre -- horizontally perfect -- and **v -609 is six hundred and nine pixels above the top edge**. The
mark was placed at a fixed world y of **1.57 m**, "eye height for a standing actor", but this insert **looks down at the
bark**. A world-space height is not a frame position; the camera's pitch decides where eye height lands, and here it
landed outside the picture. The 0.4 x 1.2 x 0.4 m probe box that DID render (71,920 px) was tall enough to reach into
the frame from the same off-screen centre, which is why it looked like proof the draw path worked and the small box
looked like proof it did not.

Two fixes, both in the lens's basis:

1. **Height from the camera's forward vector** -- `cp2 = eye + fwd * cd2` including `fwd.y`, instead of a hard-coded
   1.57. The mark now measures **15,094 px of magenta, bbox x 334..385, y 481..782** -- 52 x 302 px, mid-frame.
2. **Depth from the mesh, not a constant.** The old offset was `hd - 0.36 m`, assuming a 0.36 m half-depth; the hero
   tree's real front surface is 0.72 m out, so the chalk sat in the plane of the bark and lost every depth test. Measured
   from `s->tree` and offset by 3 cm: `tree_front 0.72, cd2 1.85`.

And it was a bar where the caption says "a slash": `mk_box` is axis-aligned and `m4_trs` has yaw but no roll, so the
diagonal is a **picture-plane shear** (`x += y * 0.55`) applied to the built mesh. 21,045 pale px in the frame, and the
frame finally shows a diagonal chalk mark on bark under the words "a slash".

**Lesson, and it is the same one three times now.** The crowd was laid out in world z and landed behind the lens; the
trunk selection used `cam_project` on a world point; the mark used a world height and landed above the frame. In this
engine, anything that has to appear at a particular place on screen must be authored in the **lens's basis** -- forward,
right, and the projection's own vertical -- never in world coordinates that the camera is free to look away from.

## Eleven rows, thirty iterations, and a caption path that never ran

Two defects found by finally reading the compiler instead of the frames.

**The woods table was walked out of bounds.** `static const float tr[11][4]` was iterated as `for (int i = 0; i < 30;
++i)` in **two** places -- the trunk draw loop and the shadow-scene builder. Nineteen "trunks" were drawn and shadow-cast
from the 131 floats that follow the table in `.data`, which is undefined behaviour and, on this build, garbage geometry
with garbage positions in the shadow map. gcc only said so once the louder warnings in the same translation unit were
cleared: `iteration 11 invokes undefined behavior [-Waggressive-loop-optimizations]`. Fixed with one count taken from the
table (`const int NT = sizeof tr / sizeof tr[0]`) used by every loop. A warning that has been in the build for months was
hidden behind six others.

**`disc_emit` was dead.** The woods' lamp housing was rebuilt on `film_street_disc_v` and the emissive `disc_emit` was
left behind with no callers; every other emissive disc in the set draws at its own call site. Removed, with the reason in
a comment where it stood.

**A caption buffer could truncate mid-word.** `char phrase[128]` took `"%s %s"` of two word tokens with no length bound
(`-Wformat-truncation`: "up to 335 bytes into a region of size 128"). Tokens come from the document and nothing in the
tokeniser promises a length; the precision is now explicit (`%.60s %.60s`), which is 121 bytes worst case.

**And the one that matters most: the cue list was dead in every film.** See the correction in RESEARCH_NOTES: the word
track won unconditionally, so every `film_caption()` ever added -- including the 0.20 s onset lag measured off reference
12 -- was written to a list the renderer never read. `WU_LABELS=1` now reaches it, which is what the one-word-per-shot
track needed, and the frame 40 test (`imgdiff` 7,033 px, bbox the caption lane only) proves the path is live.

**The build is now warning-free** across all six films: `make filmgen` for thegreen, themark, theclosed, notforme,
thelamphill, streetlight returns 0 with no warnings at all. That is the first time, and it is the only way the next UB
warning will be visible when it appears.

## The whole-film average was hiding a 63-level swing between shots

`filmstat` reports one luma number for a film and it has been the only exposure gate in the project. It cannot see the
thing that actually reads as bad grading: **shot-to-shot inconsistency**. `tools/shotqa.c` reads the stream once, finds
the cuts with cutscan's test (relative spike plus lookahead) and reports luma / p95 / saturation / clip fraction per
shot.

Control: on themark frames 0-277 the cut detector returns 2.10 / 3.60 / 5.50 / 6.90 / 8.70 s, which are exactly the five
authored cuts. The per-shot table then shows what nine seconds of one film actually look like:

```
shot  0   0.00- 2.10 s  2.10 s   luma 150.85  p95 217  sat 0.426  clipped 0.47%
shot  1   2.10- 3.60 s  1.50 s   luma 124.02  p95 208  sat 0.437  clipped 0.25%
shot  2   3.60- 5.50 s  1.90 s   luma 147.54  p95 208  sat 0.317  clipped 0.75%
shot  3   5.50- 6.90 s  1.40 s   luma 155.62  p95 208  sat 0.320  clipped 0.50%
shot  4   6.90- 8.70 s  1.80 s   luma 119.44  p95 208  sat 0.461  clipped 0.66%
shot  5   8.70- 9.27 s  0.57 s   luma 182.91  p95 210  sat 0.359  clipped 0.29%
```

**63 levels between the darkest and the brightest shot.** The film's whole-frame average sits at 118-128, comfortably
inside the band, which is why every whole-film gate passed while the film itself cuts from 119 to 183. A gate over the
mean of a film cannot fail for a defect that is a *difference inside the film*.

This is the same class of error as the green-pixel census: the measurement was of the wrong aggregation. Whole-film luma
answers "is this reel correctly exposed"; per-shot luma answers "does the cut jar". Only one of those is visible to a
viewer.

## The films were never exposed at 0.85, and the ground only existed in one direction

Two defects of the same shape: a value or a surface that was correct in the one case it was written for and silently
wrong in every other.

**The exposure branch could not fire.** `film_post_exposure` carried `if (set == WU_SET_WOODS && expo_override == 0.85f)`
with a calibrated 0.283 behind it and a comment claiming 0.85 was "the engine default". The emitted shot row put **0.660f**
in that field, so no shot of any film ever matched, every woods frame was rendered at a flat 0.660, and the calibration
that `docs/METER.md` records was never used by a single frame. Worse, the branch's failure mode pointed the other way:
attaching a per-shot exposure made the frame BRIGHTER when it asked for less light, because 0.55 was compared against
0.283 instead of against 0.660.

The fix is a per-shot key that means what it says: `expo` in the document is the scale itself, defaulting to **0.660** -
the value the six films were actually graded with - and `film_post_exposure` is left alone. Verified as a no-op where it
must be: themark frame 100 measured **118.5 before and 118.5 after** with the key absent, and the regenerated header is
byte-identical to the committed one for a film that sets no exposures.

**The ground was built in front of the film, not around the camera.** The floor strips ran from `eye.z - 0.08` to
`eye.z - 40`, spanning world x in ±16. Every shot whose camera yawed past 90 degrees looked at ground that had never been
built, and the clear colour showed through: `WU_PICK` at (200,900) of themark frame 686 reported `alb 0 0 0, z 1e21` - no
surface at all - and the frame showed the character standing in blue. The strips are now generated in four compass
directions around the camera's own ground point; the same pixel reports `alb 56 70 42, z 5.95, world 0.46 0.00 1.67`,
i.e. grass. The street sets keep the single forward set, because they paint their own road.

**What that exposed about the grade.** With the ground correct, the per-shot sweep could do its job. Fifteen mid-shot
frames of themark, all at the 0.660 default, measured:

```
143.2 118.5 133.2 139.2 110.2 152.4 152.6 115.1 136.5 114.2 140.3 116.6 136.9 161.3 155.7
```

51 levels between the darkest and the brightest shot of one woodland. After one measured iteration (response measured at
luma proportional to expo^0.49, not the gamma 0.45 a naive model predicts, because ACES compresses the shoulder):

```
124.5 125.3 124.9 125.1 125.7 122.8 120.6 125.6 125.4 125.9 125.2 125.5 125.3 126.7 126.9
```

**6.3 levels**, mean 125.0, every shot inside the band. The keys span 0.437 to 0.847 - a 1.9x range - because the shots
genuinely differ (open sky over a bright clear against deep canopy), which is exactly why a single film-wide exposure
could not serve them and why the whole-film gate kept passing.

## Every master in renders/ was silent, and the bed generator was never wired to anything

`docs/RESEARCH_NOTES.md` and `docs/research/BED_MUSIC.md` describe a researched six-layer tension bed, and
`tools/bed_synth.c` implements it in C11 with no dependencies. Nothing in the render path called it. The cue track that
`toon` writes alongside the y4m is built from the caption/voice windows, and **no film document has a voice**, so the
track was digital silence:

```
$ ffmpeg -i themark_master.wav -af volumedetect -f null -
mean_volume: -91.0 dB   max_volume: -91.0 dB      # -91 dB is all-zero PCM
```

Every master shipped so far has a silent AAC stream. The video was never the whole film.

`tools/render_film.sh` is the wiring: build, render, synthesise the bed at the film's **own measured length**, mix,
loudnorm to the same target the masters used (I=-14.8, TP=-2.1, LRA=11), mp4. It also takes `--video existing.mp4`,
which remuxes sound onto a master that is already rendered without touching a single frame - that is how the silent
masters get fixed without a two-hour re-render each.

Verified on themark: integrated **-14.1 LUFS**, mean **-15.9 dB**, peak **-1.2 dB**, both streams **26.600 s**. The bed
renders in under a second; the whole remux is 14 s against 25 minutes for the video.

**The lesson is the same one this ledger keeps recording.** The feature existed, was documented, was tested in isolation,
and had no caller. "It is implemented" and "it is in the film" are different claims, and only a measurement of the
delivered file - `volumedetect` on the master, not on the generator - can tell them apart.

## The chalk mark was invisible in two of the three shots that carry it, and every geometric answer was wrong

THE MARK's story turns on a mark chalked into bark. Three shots set `chalk`; a magenta probe found the board in **one**
of them and counted 0 px in the other two.

```
shot 8  WORE     t 14.55   0 px  (the 9,562 "chalk-coloured" pixels were the caption band, bbox y 912..978)
shot 9  SLASH    t 16.20   21,076 px   <- the hero-tree block, a different code path
shot 12 POINTED  t 20.90   0 px
```

The debug line said the draw was happening (`chalk: drawn on trunk 5`), the mesh had six quads, `f->deferred` was 1, and
`draw_mesh_deferred` was not being rejected - the trunk loop was live. What followed was six placements, each measured by
rendering the frame twice (once with the albeido forced magenta) and diffing:

| placement | result |
| --- | --- |
| mesh authored at local (0.17, 1.57, 0.356), drawn at a position that also added the trunk face | 0 px - double offset, 36 cm in front of the bark |
| mesh at the origin, 3 cm proud | 0 px |
| 3.5, 12, 30 and 60 cm proud, on the diagonal-corrected face | 0 px |
| 30 cm wide instead of 5 cm, same place | 0 px - so it was not size |
| 0.6 m straight down `cam->fwd` | **124,397 px** |
| 0.45 m and 0.52 m down `cam->fwd` | 0 px |
| toward the shot's look point at 0.49 / 0.59 / 0.69 / 1.2 / 1.45 / 1.62 m | 0 px, all of them |
| **`cam->fwd` raycast against the drawn trunk mesh, 12 cm in front of the hit** | **6,501 px, both frames** |

Two lessons, both of the kind this ledger exists for. **The look point is not the aim point**: the framing pass pitches
the lens below the documented look target on these inserts, so a ray toward `look` leaves the top of the frame at close
range, which is why six look-directed placements drew nothing while the forward axis worked. And **a picture is not a
table**: the trunk table put the bark 20 cm from where the rendered mesh has it, so every analytic placement either
buried the board or floated it. The fix casts the shot's own forward ray at the mesh that is actually drawn
(`ray_mesh_hit`, Möller-Trumbore over the trunk's quads) and puts the mark 12 cm in front of the first hit. It is the
only one of the nine that is right for a reason instead of by measurement.

**Still open:** the framing pass aims below the shot's `look` point. That is why the mark lands at y 0.14 (the base of the
trunk) instead of the "waist high" the script asks for, and it is a composition bug that affects every insert, not just
this one.

## An insert is aimed with the ACTOR's feet rule, and it shows

The camera solver in `toon.c` walks the look height down 8 cm at a time (up to 1.6 m) until the actor's ground contact
point lands inside the bottom of the frame. That rule is right for a portrait and meaningless for an insert, which is a
shot of an object and has no feet -- but the loop ran on inserts too, and on themark's mark insert it put the lens on the
roots: the chalk board, raycast onto the bark, landed at **y 0.14** instead of the chest height the shot asks for. It
also explains six failed placements: a ray toward the shot's look point left the top of the frame, because the lens was
aimed a metre and a half below it.

Fixed by making the descent conditional on the shot not being an insert (`TOON_INSERT(sh) < 0`). Verified on the same
frame: the board is now at **y 1.60**, fills the frame as a proper chalk slash on bark, and the magenta probe counts
128,877 px where it counted 0.

**This changed every insert in every film, and it exposed the next defect rather than closing the topic.** Measured on
THE CLOSED's sign insert (frame 27): the board is centred about two thirds across the frame and "THE ROOM" is cut off at
the right edge. The vertical aim is now honest and the horizontal aim was never solved -- an insert is pointed at an
authored `look` point, not at the object's own projected bounds, so a board whose centre is 0.6 m off that point is
off-centre by however much the geometry moved. The fix is the same "aim by measurement" the actor path already uses,
applied to the insert's own bounding box.

## An insert was aimed at a guessed point, and the sign lost a word

`film_insert_aim` (new, `film_sets.h`) returns where a set's fixed object actually is, and the camera asks it for insert
shots instead of trusting the document's `look` point. On THE CLOSED the sign board spans x -1.2..1.6 while the authored
look point sits at x -0.6, so the board sat two thirds across the frame and "THE ROOM" was clipped to "THE ROO"
(frame 27, measured). After the change the same frame reads "THE ROOM", centred. Only `WU_SET_SIGN` knows its own bounds
so far; every other insert still aims at its authored point, and adding a case is one line per set.

**WITHDRAWN the same hour it was written.** The autofix print reads `subject 1.00 visible (actor A at u 0.00)`, and the
first reading of that line was "the mark is on the frame's left edge, so coverage is scoring an unframed body 1.00".
It is not. `u` in `rf_worst` is `U[si]` from `static const float U[RF_SAMPLES] = { 0.0f, 0.5f, 1.0f }` -- the PHASE within
the shot that the worst sample came from, not a screen coordinate. A safe-area gate was written on the misreading,
measured on themark frame 100 (it changed nothing on shot 1, which is why the table got read at all), and reverted. The
lesson is the one this project keeps relearning: a variable named `u` in a renderer is usually a coordinate, and here it
is not, and the only reason this did not become a shipped change is that it was tested before it was believed.

**Still open:** nothing in the solver scores composition at all -- only coverage. That is a real gap, but it needs a
screen-space term computed from the mask (extremes and centroid), not a phase from a time table.

## Rain was 195 streaks wide, and every source says density is per area

`film_post_rain` drew `amount * w*h / 2600` streaks -- **195** on a 720x1280 frame, 1 px wide, one per 47 px of width.
The flag fired and the wet grade measurably ran (THE GREEN's rain half sits 6-14 luma levels under its dry half), which
is why the defect survived: something *was* happening. Research (docs/research/RAIN.md) says density is a per-area
property, sub-pixel streaks vanish so a width floor is mandatory, streak length is speed x shutter, and the thing that
actually sells wet ground is ripple rings on the receiving surface, not the drops.

Now: 1131 streaks (one per 700 px of area), 2 px wide (second column at 55 %), 40 % alpha, and 56 splash rings in the
visible floor band. Verified by eye on THE GREEN frames 615 and 680. First ring pass used one ring per eight streaks
and read as polka dots; one per twenty reads as landings.

**Still open:** streak length is a constant 7.5 % of frame height where the sources want `speed x shutter`; queued so it
does not invalidate the master rendering now.

## A filename where the width belongs is an infinite loop

`filmstat` reads rgb24 from stdin, so `filmstat /tmp/wu/q.rgb 720 1280` sets `w = atoi("/tmp/wu/q.rgb") = 0`, `h = 720`
and `n = 0`; `fread(px, 1, 0, stdin)` then returns 0, which **equals** `n`, so the read loop never terminates. It printed
**678,000 seconds of "-nan luma"** and 22 MB of log before it was killed, and the same shape was in `capscan`. Both now
validate the geometry and exit 2 with a message. A measurement tool that fails silently and forever is worse than one
that refuses: every number in this project comes from these binaries.

## Two renders, one output file

A `pkill` that matched the wrapper but not the child left a `thegreen` from the previous run alive; a new render was
started on the same `_r.y4m`, and the frame counter read **2 / 834** while two processes wrote the same file. Nothing
detects this: both processes are healthy, both report progress, and the output is interleaved garbage. The check that
would have caught it is `pgrep -c thegreen` == 1 before starting. Both were killed and the render restarted from zero.

## One accent hue, and what a bad choice does

New door: `film_post_accent` + document keys `accent` / `accent_keep` / `accent_world`, compiled to `TOON_ACCENT_DEG`
(off = -1, pixel-identical). Research in `docs/research/ACCENT.md`: the genre keeps a muted world and one saturated
prop, and the reference short measures exactly that (0.20-0.33 saturation for the world, 0.53-0.60 on the yellow
shots).

Measured on THE MARK frame 234, rendering the same frame twice and diffing:

- linear falloff, accent 120 (green), keep 40, world 0.55: mean sat **0.406 -> 0.380** -- nearly invisible, because a
  brown trunk 90 degrees off the accent only travels 36 % of the way toward the mute.
- squared falloff, accent 200 (the character's blue), keep 25, world 0.40: the forest visibly mutes and the shirt stays
  saturated -- **but the character's orange hair goes dull brown**, and on a film called THE GREEN the greens themselves
  are what got muted.

So the mechanism works and the choice is a story decision: the accent must be the colour the story is *about*, and when
that is not the protagonist's own colour, the protagonist mutes with the world. THE MARK's document is back to
accent-off; the first film to use it needs a frame checked before it counts.

## The cut detector was miscounting, and so was I

Three separate things were wrong at once, and each one was hiding behind the previous.

**1. The 40-frame default I passed suppressed real cuts.** On THE GREEN's finished master, `shotqa ... 8.0 40` reported
15 shots for an 18-shot document: the cut at 6.00 s sits 39 frames after the one at 4.70 s, one frame inside the gap.
With the tool's own default (15) it reported 16, and the remaining two were real detector failures.

**2. Rain makes the mean-difference test unreachable.** In the rain half the running median delta is ~8.9, because every
frame differs from the last by falling streaks, so `d_now > 2.5 * med` demands 22. The 18.40 s cut measures **19.7** --
a cut between two setups with the same background where only the actor moved. It was never detectable by that rule.

**3. And the fix for that over-detected on real footage.** A relaxed "spike that ends" rule (19.7 against a 9.0
baseline, ending at 9.0) found all 18 cuts in THE GREEN, and invented **14 extra cuts in 60 s of live-action reference**
-- a camera move behind real rain satisfies it constantly. It is now opt-in (`WU_CUT_RAIN=1`) for the films this engine
renders, where rain is uniform by construction. The area test that goes with it (a sixth of the frame changing) was also
removed from the strict path, where it had turned that same 60 s reference from 26 shots into 36.

**And a claim of mine withdrawn.** I reported the reference as "26 shots, 2.29 s mean, slower than our band". Measured
with the tool's default gap it is **35 cuts, 36 shots, 1.66 s mean** -- the 26 was the 40-frame gap eating real cuts. The
reference cuts at our rate (THE GREEN 1.54 s, THE MARK 1.77 s), which is a better and more useful fact.

Verified after the change: THE GREEN **17 cuts / 18 shots** (matches the document), THE MARK **14 / 15** (matches), the
live-action reference **35 / 36** (unchanged from strict).

## Every film's captions were timed to a different film than the one rendered

The caption track is built from the line/voice estimate; the shot durations are the edit. Nothing compared the two, so
every one of the six documents carried a track longer than its own picture: streetlight **36.13 s over 22.30** (62 %
over), notforme **59.27 over 38.00**, THE LAMP HILL **85.47 over 57.50** -- twenty-eight seconds of captions timed into a
film that had already ended -- THE CLOSED 28.14 over 23.70, THE GREEN 31.64 over 27.80, THE MARK 27.31 over 26.60.

The HUD draws from `TOON_WORD`/`TOON_CAPTION` by timestamp, so this was not cosmetic: every line in every film arrived
early relative to its shot and the tail of each film had no captions at all. Found by porting `toon_script_check.py` to C
(`tools/script_check.c`) and fixing the three checks that were wrong about the format -- at which point the gate went
from "10 of 21 headers fail with hundreds of lines" to "17/17 live headers clean" and the remaining failures were real.

The fix is a two-step conform in `filmc`, both steps printed to stderr: scale the track onto the edit length, then snap a
line that starts within 0.30 s of a cut onto that cut and never let it run past the next one. Research and sources:
`docs/research/CAPTIONS.md`.

**A render was killed for this.** notforme had been rendering twenty minutes from a header with a 59.27 s caption track
over a 38.00 s edit; the correct header changes every caption's time. Killing it cost twenty minutes and saved a
fifty-minute render of a film whose subtitles were all early.

## size_gate was red, and behind the red was a real monolith

`tools/thelamphill_script.h` tripped the 600-line limit at 610 -- a *generated* file, exempt in principle ("generated
data is exempt and named explicitly") but not in the exemption list, because the film headers are a newer kind of
generated file than the one baked bitmap the list was written for. Capping a cache caps how long a film is allowed to be.

Exempting `tools/*_script.h` (counted and printed on every run) immediately exposed the two files the gate had been trying
to name: **tools/film_sets.c at 836 lines** (236 over) and **tools/film_street.c at 690** (90 over). Both are hand-written
and both are over the doctrine's own number, which means `make check` has been red on this gate for long enough that
nobody read its output.

`film_sets.c` is 625 lines of a single `film_build_set()` switch -- the same shape `film_street` was already split out of
(city/sky/crowd/props/dress). The split is scheduled; it is a refactor of the code path every film renders through, so it
does not belong in the middle of a six-film render chain.

## Rain was drawn through the actor

On NOT FOR ME's contact sheet (ten frames across 38 s) the streaks cross the character's face at the same brightness as the
streaks in open sky behind him. One alpha, one pass, no depth test: a drop five metres behind a man two metres from the lens
was painted on top of him, and the result reads as a filter over the picture rather than weather in a street.

The frame already carries the raster's depth buffer (`f->zb`, smaller = nearer, cleared to 1e30). `film_post_rain` now
gives each streak a depth in 1.5-41.5 m (squared distribution, so most drops are far) and rejects a streak pixel where the
scene is nearer than the drop, with the alpha scaled by depth (0.46 near, 0.20 far). Sources and reasoning:
`docs/research/RAIN_DEPTH.md` (Lagarde on depth-map-driven rain and splashes, fxguide's rain section, the screen-space
rain write-ups that all depth-test).

Status: written and built, **not yet seen in a rendered frame.** Rebuilding notforme for a single-frame probe costs about
twelve minutes on this box because the shot planner reframes all sixteen shots before it renders one, and it was stealing
CPU from the render chain, so it was killed and queued. The first film the chain builds after this change is the test.

## The captions were conformed to the picture and then clipped to fragments

Conforming the timing only made the wrong text arrive on time. The HUD plate fits **24 characters** -- `toon_script_check`
has carried that number for as long as the gate has existed -- and every film's lines are 30 to 37. Measured on the
finished masters, one frame sampled just after each cut: THE GREEN's "THE SIGNAL'S BEEN RED MY WHOLE LIFE." rendered as
**"the signal's"**, "AND A RED LIGHT MEANS SOMETHING IS COMING" as **"a red"**, "TONIGHT IT WENT GREEN" as **"night I"**;
NOT FOR ME's lines the same way. Sixteen to eighteen frames checked per film, every one of them a fragment.

A caption split is standard practice: break the cue at a word boundary to fit the safe area, and give each piece a share
of the line's time proportional to its share of the characters. `filmc` does that now, into the word track the HUD
actually draws:

    { "THE SIGNAL'S BEEN RED MY", 0.000f, 1.486f },
    { "WHOLE LIFE.",              1.548f, 2.228f },

Consequence, and it is the expensive kind: three masters rendered with fragments -- NOT FOR ME, THE GREEN twice -- are
being re-rendered. The gate that would have caught it (`script_check`, 24-character rule) was red on ten of twenty-one
headers when this session started, so it was never enforcing anything.

## dupcheck is C now, and the port needed two fixes of its own

The last Python in `make check` (besides the code generator). Porting it produced two bugs worth keeping in the record:

* **a newline the loop never passed.** The scanner set `p = nl` after a failed match instead of `p = nl + 1`, so it looked
  at the same newline forever: the gate that the Python runs in 8 seconds did not finish in seven minutes.
* **`else if (...) {` parsed as a function called `if`.** The pattern that finds `static int f(...) {` also finds the
  keyword after `else `, and the first port reported two `if` bodies in wu_blur.c as an identical duplicate. Keywords are
  refused by name now. The Python regex gets away with it only because its prefix cannot be empty, so it never sees a bare
  `if (` -- this is a difference the port has to state rather than inherit.

Verified three ways: the real tree agrees with the Python exactly (576 functions in 169 files, PASS, 7 documented API
variants, no near-duplicates); a scratch tree with the same function under two names, an identical body under two names,
and a Jaccard-1.00 pair fails with all three reported and exit 1; and the negative controls from the Python's own history
(same-name, identical-body, near-duplicate) all fire.

The FNV-1a hash replaces MD5 because it is used only for body equality, and the token sets are interned integers sorted
for a merge, which is what makes the pair loop linear rather than a billion comparisons.

### WITHDRAWN: "the captions were clipped to fragments"

That claim was wrong, and one full-resolution frame was enough to refute it. Sampling a contact sheet at one frame per
shot shows single words and two-word pairs -- "the", "the board", "i waited", "not for" -- and I read that as a 24-character
plate clipping 30-character lines. Rendering the caption band at 3x (`crop=720:200:0:820` at 4.0 s of the finished NOT FOR
ME master) shows **"the board"** set complete, centred, in white with a black outline, 258 px wide inside a 720 px frame,
touching neither edge.

The fragments are the caption *style*: `cap_word_draw` in `tools/toon_titles.c` sets one word at a time, and
`film_word_window` joins the next word when it starts within 0.20 s and the pair fits 20 characters. It is a measured
choice from a real lane (the mask film: 720x1280, 160 s, 702 words, 126 cuts, one lower-case word over the picture), and it
is documented at the top of that function. Nothing is clipped; the words advance as they are "said".

What survives from that pass, because it is independent of the style:

* the caption track really was built from the narration estimate and drifted off the picture in every film (THE LAMP HILL
  ran 85.47 s of cues over a 57.50 s edit) -- that is fixed, and the numbers are in the section above;
* `filmc`'s fallback card is now split to the plate width, which matters for the card styles (`WU_CAP_STYLE=top`,
  `WU_CAP_WORD=0`) and for the 24-character rule `script_check` enforces, and is inert for the word lane.

The lesson is the one this ledger keeps relearning: a contact sheet of one frame per shot cannot tell a caption style
from a caption defect, because it samples the middle of a word-by-word reveal. The band has to be read at full resolution,
and in sequence.

## The caption lane now matches the reference the box was handed

Six caption crops out of the user's own reference (720x1280, 60 s, 36 shots, the yellow raincoat) read:

    keep your body dry    Except    you hit a puddle
    get stuck             completely dry.    with a moving walkway,

Three to five words a card, mixed case, white with a black outline, no plate, lower third. Our HUD was setting one word at
a time (a measured lane, but a different sub-genre) and in yellow with a black band on the card path. Card mode is the
default now -- `WU_CAP_WORD=1` asks for the one-word lane back -- and the card is white, no band.

`filmc` had already been splitting every line to the 24-character plate for the card styles; that is what makes a phrase
card fit.

## capprobe: measure the ink, do not photograph it

Two wrong readings in a row came out of contact sheets and crops: one made a one-word style look like clipping, the next
made a fitting card look like it ran off both edges (my own y4m extraction was off by the length of the stream header, so
every frame was shifted). Both were arguments about pixels, made by eye.

`tools/capprobe.c` draws a card onto a blank frame at the film's size and counts the ink: box, width fraction, height
fraction, left and right margins. Milliseconds per card, no scene, no camera, no ten-minute shot planner.
`make capfit_gate` runs it over the longest card of every header: **10 live headers, 11 legacy artifacts skipped, every
card clears 12 px on both sides and 3.2% of the frame height** (measured 0.039-0.050 against the reference's 0.052).

The first draft of the gate measured the wrong table: `TOON_CAPTION` holds the script's whole sentences and is not set on
screen, so it reported 38-character cards fitted down to 0.025 of the frame -- a size no viewer ever sees. The gate reads
`TOON_WORD`, the table the HUD draws.

The height floor is part of the gate because the fitter's failure mode is silence: a long card is not cut off, it is
shrunk until it fits, and at 0.025 of a 1280 frame that is 32 px of type -- a caption nobody can read.

## film_street.c split at the rail, and two build defects behind it

`film_street.c` was 690 lines, ninety past the 600-line limit, and the part that grew was the props: the signal head went
from a flat quad to a socket, a twelve-wedge lens and a hood after the flat one was measured reading as a red square, and
the locomotive grew a cantrail line, cab windows and a frame-gated headlamp. None of it shares state with the ground, the
walkway or the actor's marks, so `tools/film_street_rail.c` takes it whole: **film_street.c 690 -> 569**, the rail file 133
lines, three names shared through `film_sets_priv.h` (`film_street_rail_lamp`, `film_street_rail_train`,
`film_street_train_z`, plus `film_street_emit_off` so the WU_NO_EMIT bisect keeps working across the file boundary).

The split found two things that would have broken a film build without it:

* **`filmgen` and the per-film targets list their sources by hand**, twenty-four sites in the Makefile, so a new file
  linked into one target and not the others. The first link after the split failed with
  `relocation against 'film_street_train_z' in read-only section` -- the definition existed, the object was not on the
  command line.
* **`make why` has not compiled since the motive field was added.** `why_script.h` defines no `TOON_MOTIVE` and its
  `ToonShot` has no `crowd`, so the binary the split gate uses as its fixture (`split_gate: why why_onepiece ...`) fails
  on two errors that predate this work. The gate has therefore been reporting on a binary that cannot build; recorded here
  rather than papered over with a cast.

size_gate is down from four files over the limit to three: `filmc.c` 1620, `toon.c` 1051, `film_sets.c` 836.

## The caption lane is a film parameter (and the default flipped back)

The yellow-raincoat reference sets phrases; the story reference supplied an hour later sets one word at a time, lower case,
white with a black outline, centred at 0.70 of the height. Same feed, same week, same aspect ratio, opposite systems.

For an hour the default was the phrase card, on the strength of the first reference. It is the word lane again, because the
second reference is longer, newer, and belongs to the story lane these six films are in. A phrase film asks for it:
`WU_CAP_PHRASE=1`, or `#define TOON_CAP_PHRASE` in its header.

`filmc` now emits `TOON_CARD` -- the script's own line, split to the plate, **case preserved** -- beside `TOON_WORD`, the
transcript's words in caps. The card setter reads the first, so a phrase film shows "keep your body dry" rather than
"KEEP YOUR BODY DRY". Adding that table broke `script_check` in a way worth recording: the gate sliced the header in two at
`TOON_WORD` and checked "everything before" as the line table, so every card was reported as starting before the previous
line ended -- a dozen impossible overlaps in nine_script.h that described the slice, not the header. Three regions now, one
per table, **17/17 clean**.

## The other person, and the flag that ate 757 MB

`pose_b` and `talker` have been in the shot record with **no reader anywhere**: `bx,bz` meant only "where the lead walks
to", so a document could not put two people in a room. A B mark that carries a pose is now the other person — built from
its own `CastLook` (red shirt, flat cap, eyes only, worried brow, check pattern), drawn by `cast_draw_at`, held by the new
`cast_pose_still` (arms crossed, hands in pockets, turned away, phone). No document has a `pose_b`, so every existing film
is byte-identical; the run says nothing about a second body unless one is asked for.

Verified on a frame, not in theory: NOT FOR ME shot 2 with `"b": {"x":1.4,"z":1.3,"yaw":-25,"pose":1}` renders the second
figure standing on the ground at the lead's right, right scale, cap and red shirt distinct, arms in at the waist, no mesh
defect. The document was reverted afterwards — "nobody else out here" is the line.

**The flag bug.** `film_opts_parse` and `toon_vis_args` both started reading at `argv[3]`, because `argv[1]`/`argv[2]` were
assumed to be the two output paths. `./themark --from=228 --to=230 out.y4m out.wav` therefore handed `--from=228` to the
y4m writer — it created a file *named* `--from=228` (757 MB before anyone noticed) — and never parsed `--to`, so the "one
frame" test rendered all 15 shots and looked like a hang. Two runs died to it. Flags are matched by name from `argv[1]`;
the two output paths are the first two arguments that do not start with `--`. The same range render now writes 3 frames in
16 s instead of 798 frames in 27 min.

**Also found:** THE MARK's 6.9 s shot, rendered with `WU_NO_AUTOFIX=1`, is a frame of tree bark — the authored camera for
that shot is inside a trunk and only the reframing pass rescues it. Not fixed; written down, because a shot list that only
works when a planner is on is a shot list with an unwritten dependency.

## The marked tree orbited the camera

The chalked trunk in THE MARK was placed at `cam.eye + cam.fwd * 2.6 m`, recomputed **every frame**. So the tree the film is
about moved with the lens: every shot got "a trunk two and a half metres ahead", which is why the woods read as wallpaper,
and why the insert shot that is supposed to show the mark came out as a frame of the inside of a trunk -- it was aiming at
whatever happened to be in front of the camera that frame.

It is now a fixed world coordinate (1.15, 0, 3.05), with the chalk on the face that looks back at the actor's marks, and
`film_insert_aim()` finally has a WOODS case, returning that face. Same defect class as the props that used to orbit the
lens, and the same fix: a place, not a direction.

## Night street: two emissive props and a moon

STREETLIGHT's fifteen night shots measured 10-26 mean luma. The street lamps were emissive geometry with no lighting
contribution; the moon was 0.34 of the key. Now: lamps as lights at 8, moon 0.78, ambient raised. Same frame: 23 -> 30.7 ->
37.8. Still under the daylight band and deliberately so -- see docs/research/NIGHT_LIGHT.md for why that band does not
apply to a night lane.

## `make check` reached size_gate for the first time in weeks

It was stopping at `why`: the fixture's script header predated `TOON_MOTIVE` and `ToonShot.crowd`, and behind that, the
`why` target's source list was missing `film_shadow.c` (`undefined reference to shadow_contact_at`). The fixture is now a
real document -- `films/why.json`, 11 lines, 17 shots, generated by `filmc` like every other film -- and `tools/why_build.py`
is no longer in the path. `make pedantic` failed on `strtok_r` declared inside a for-init in `filmsay.c` because
`<string.h>` only declares it with a POSIX feature level; `_POSIX_C_SOURCE 200809L` fixes it and pedantic is **clean, 210
translation units, 0 warnings**. `size_gate` is what `make check` now stops on: `toon.c` 1074 and `film_sets.c` 836 over the
600-line limit. `film_cut.c` was 620 after the second-body work and is back under, with the look and the placement moved to
`film_cast2.c`.

## The insert of the mark drew nothing, four times over

Four separate faults, each found by a tool: (1) the chalk was raycast from `cam->fwd` and on the insert the ray missed,
so the mark was not drawn at all -- 0 magenta px in fifty frames; (2) a second "hero tree" drawn at `eye + fwd * 2.6 m`
ran on exactly those shots and showed a bare trunk two and a half metres away; (3) `film_insert_aim()` gained a WOODS
case that aimed at the far side of the wood and made it worse, now removed; (4) the insert stood 0.84 m from a 0.68 m
trunk (`insert_h 0.55`, `size 0.9`), i.e. bark floor to ceiling with the mark below the bottom edge. The chalk is placed
from the trunk table now, the hero tree is gone, and the four insert shots stand 3.3 m back looking at the mark itself.
Details and measurements: docs/research/INSERT_FRAMING.md.

## film_sets.c: 788 -> 482 lines, and the woods still renders

`size_gate` has been red on `film_sets.c` since the lamp post went in. The woods block was 271 lines of one function and
the only set carrying per-shot props, so it was the seam: `tools/film_sets_woods.c` now owns the builder, the trunk
table, the two prop states (`mark`, `post`) and the lens-clearance query, because "is the camera inside a tree" is a
fact about that set and nobody else can answer it.

The dispatcher keeps one line:

    if (shot->set == WU_SET_WOODS) film_woods_build(f, cam, shot, s, local, extra, extra_pos, night);
    else                           film_woods_leave();

**Verified by picture, not by compiler.** A clean build says nothing about whether a set still draws: film frame 209 of
THE LAMP HILL re-rendered from the split binary shows the same night woodland (trunks, canopy, ground, the man, his
caption) and the lamp head at the right edge with its pool at its foot. `theclosed` and `thegreen` also build clean
against the new link list.

Remaining over the gate: `filmc.c` 1703 and `toon.c` 1079. Both need the struct definitions hoisted into a header before
any function can leave, and filmc.c is the tool that generates every film header -- the only safe way to split it is a
seam at a time, with the regenerated header diffed byte for byte against the previous one.

## filmc.c: the header emitter is its own module, proven inert by byte diff

`filmc.c` was 1703 lines in one blob: a JSON reader, a checker, a shot builder and the header emitter, with no seam
visible to a reader. Two of them have moved:

- `tools/filmc_types.h` -- `FilmSky`, `Word`, `ShotPlan`, `Beat`, `Shot`, `Film`, `CAP_CHARS`, plus the two functions both
  sides use (`uppercase_into`, `envelope_from_wav`, now external).
- `tools/filmc_emit.c` -- `film_emit_header()` and `split_line()`, the caption chunker that only the emitter calls.

**The proof that nothing changed is a byte diff, not a compiler.** Regenerating every film header from the split binary
and comparing with the copies taken before it:

    thelamphill  121/121 shot rows IDENTICAL
    theclosed    IDENTICAL
    thegreen     IDENTICAL
    twobit       76/76 rows = old row + one trailing token (the `post` column those headers predated)
    themark      72/72 same, streetlight 85/85, notforme 81/81

So the emitter emits exactly what it emitted, field for field; the only differences are the `post` column that the four
stale snapshots never had, which is why the most complex film (THE LAMP HILL, already carrying `post`) is the one that
matches to the byte.

`make pedantic`: clean, 213 translation units, 0 warnings.

filmc.c is still 1319 lines. The remaining seams are `film_load` (195), `make_shots` (257) and the JSON scanner (170);
each needs the same treatment -- hoist, extract, and regenerate-diff -- and the tool is the thing that builds every film
header, so they go one at a time.

## THE LAMP HILL re-staged: the wood gets room, the lamp stands in it

The first staging put the actor's mark inside the back-trunk cluster (z +2.5..+3.2, trunks at z +1.6..+4.2, x +-1.1), so
at `size` 0.55-0.80 the lens was 1.2-1.8 m from the subject with bark either side of it: every shot read as a man behind
bars. Moving the ACTOR out of the cluster was tried and measured -- it emptied the background instead (a flat blue field,
frame 209), because the trunks then stood behind the camera.

What worked was giving the cluster its own room: the four back trunks moved out to x +-3.4..4.2 (and one to z 6.4), and
the tight end of the lens pulled from 0.80 to 0.68. Measured on the same frame: trunks at three depths, the actor in a
gap, the canopy over him, and the post's warm pool on the ground beside his shadow.

Master: 57.50 s, 1725 frames, 9.44 MB, -13.9 LUFS. Contact sheet of 12 frames across the film: the lamp post is in frame
where the wide lenses are (the head and its cap, with the pool at its foot), the shot sizes alternate wide/tight, and no
frame is more than a third bark.
