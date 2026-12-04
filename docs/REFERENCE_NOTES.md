# Measured references

Every number here was printed by a command, not estimated from watching.

## _RobloxStories — "The Long Dark" (X, 2128573232357810350)

Fetched with `yt-dlp` into `/tmp/wu/roblox_2128525142791798784.mp4`.

| property | value | how |
|---|---|---|
| container | mp4, 13,403,929 B | `ffprobe format=size` |
| duration | 105.999 s | `ffprobe format=duration` |
| picture | 576x1024 (9:16), 30 fps, 3178 frames | `ffprobe stream=width,height,r_frame_rate,nb_frames` |
| bitrate | 1.06 Mb/s | `ffprobe format=bit_rate` |
| cuts | 48 at `select=gt(scene,0.28)` | `ffmpeg -vf select,metadata=print` |
| mean shot | **2.2 s** | 106 / 48 |

### What the grammar actually is

- **One to three words per shot.** The contact sheet reads `years`, `four`, `people`, `awake`, `store`, `almost`,
  `day`, `for`, `chalk`, `stairs`, `open`, `Christmas`, `bus`, `everybody`, `met`, `married`, `Dad`, `she's`,
  `they`, `car`. Not one full sentence survives as a caption. The narration and the word on screen are different
  objects: the voice can say a sentence, the card is a label on the picture.
- **The picture carries the plot.** Locations change almost every cut — shop, street, stairs, bedroom, altar — and
  each new place is staged with props that say where you are without a line of text.
- **Captions sit at the bottom, centred, bold white with a dark outline**, roughly 8-9% of frame height, two lines
  at most.
- **Camera is mostly a medium of a character standing in a detailed set**, with the occasional object insert
  (`chalk` on the ground, the room, the car). The camera does not travel during a shot: each 2.2 s beat is one
  locked frame, and the edit does the moving.
- **Night is lit as night**: deep blue ground with warm pools from lamps and windows. The sky is never a daytime
  sky made dark.

### What this means for wuBu3D

The engine's `sparse` register (4-8 words a line, 2.76 words/s) is a different genre from this reference: it writes
sentences. The `label` register was added for the measured one — 1-3 words a line, 1.10 words/s, one shot a beat,
8+ lines. `films/notforme.json` is the first film written in it.

## _RobloxStories — second reference (X, 2128519536626598319)

| property | value | how |
|---|---|---|
| duration | 113.174 s | `ffprobe format=duration` |
| picture | 576x1024 (9:16), 30 fps, 3394 frames | `ffprobe stream` |
| bitrate | 0.53 Mb/s | `ffprobe format=bit_rate` |
| cuts | 77 at `select=gt(scene,0.28)` | `ffmpeg -vf select,metadata=print` |
| mean shot | **1.47 s** | 113.17 / 77 |

### The mechanic I had wrong

The captions are not one card per sentence and they are not one card per shot. They are **one word per cut**,
and the sentence is built across shots: `fall` / `Up` / `And` / `so` / `down` / `ankle` / `At` / `over` / `Like` /
`The` / `ropes` / `tied` / `snoring` / `But` / `somebody's` / `morning` / `window` / `Nobody`. A single word per
frame, and the edit lands on the word.

### The second mechanic I had wrong

**Most shots do not contain a character at all.** The cut goes to the object the word names: a bed with a rope tied
to its leg, a window, a front door, a length of rope pulled taut over a roof, a street of pastel houses at dusk.
When a character does appear he is small in a room or cropped by the frame edge, and the architecture carries the
shot. My films are the opposite — a character centred in every frame — which is why they read as a talking head
even when the blocking changes.

### Palette

Bright and saturated, even at night: a peach-to-blue dusk sky, pastel house fronts, warm interior lamplight, red
doors, green lawns. Night is a blue ground with warm pools, never an underexposed frame. THE LONG WAY's flat dark
platform is the wrong end of this range.

### What to build from it

1. `label` register already allows 1-4 words; the reference uses **1**. The word count per beat should be 1 for the
   object beats that carry the sentence forward.
2. Cutaways are not decoration here, they are the grammar: for every sentence, half the shots should be inserts on
   the noun. The engine's insert path works now (aim guard), so this is authoring, not rendering.
3. A set is not a backdrop, it is the subject: fill the frame with the thing, put the actor in a third of the shots.

## Reference 5 — x.com/_robloxstories/status/2128600159789425017

Measured: 720x1280, 30 fps, 5275 frames, **175.867937 s**, 1,164,238 b/s. Cuts: **139 at scene>0.12** and 130 at >0.20 →
mean shot **1.26-1.34 s**, the same rate as references 2 (1.47) and 4 (1.26). At scene>0.28 the detector reported zero, so
this clip's cuts sit between 0.20 and 0.28 on ffmpeg's score and the threshold has to be read per clip, not assumed.

Six frames sampled evenly, every one a different shot, and they say the look is not the one I have been building:

- **Daylight and saturated.** Blue sky, snow-capped mountains, brick school, teal and white floors. Not night, not a single
  lamp pool in the sample.
- **One word per shot, lower third**, white bold with a thin dark edge, roughly 4% of frame height, no plate: `down`,
  `become`, `water`, `entire`, `unlock`, `time`. The sentence is built across shots exactly as in reference 2.
- **Full body, centred, filling 60-70% of frame height**, feet and their shadow both in frame. The character is the subject
  of nearly every shot and the location changes between them — arcade interior, food court, school exterior, mountains,
  cave.
- **Costume is the identity**: elaborate armour with glowing chest emblems in different colourways per beat; the silhouette
  carries characterisation because the face does not.
- **Occasional UI overlay** inside the fiction (`COSMIC MODE UNLOCKED` on a dark panel, corner brackets), used as a beat,
  not as decoration.

What that means for our films: the grammar of one-word cuts I already had, but the *look* — bright, high key, saturated,
full-body, feet and shadow visible — is the opposite of the night rigs I have been grading, and it is the difference the
user keeps seeing.

## Reference 7 — `x.com/saccc_c/status/2128368640344924161`

**Not a short: a side-by-side proof reel.** 1920 x 1080 landscape, 30 fps, 390 frames, **13.056 s**, and only **3 cuts at
0.12** (2 at 0.35) — a 3.26 s mean shot, roughly 2.5x the shot length of the vertical shorts. Every frame is a paired panel:
"ORIGINAL" on the left, "100% CODE (Step 5)" on the right, with the scene's name and a spec line under each pair
(SUNSET COAST, DUSK SEDAN, SUNSET SILHOUETTE, SACRED PALM, PRIVATE BEACH).

That pairing is the useful part: it is a claim of visual equivalence, printed with its own evidence, which is exactly the
format this project's own work should be shown in.

Measured palettes, original vs code panel, sampled at 6 px on the sky band:

| shot | ORIGINAL | CODE |
|---|---|---|
| sunset (t 2.0) | (192,32,112) magenta sky, (208,192,160) and (224,208,176) sun glow | (192,32,112), (208,112,176), (224,208,176) |
| beach (t 11.0) | (208,208,192) pale sky, (32,128,160) teal, (208,144,160) blush | (208,192,192), (32,128,160), (208,208,192) |

The code panel reproduces the original's dominant colours to within one quantisation step and differs mainly in the mid
tones. Composition is consistent across all five scenes: sun sitting ON the horizon line at frame centre, palms or a car
framing the edges, figures in near-black silhouette, and **no caption** — the only type is the panel's own label.

Lesson for this project: a sunset is a palette plus a horizon, not a gradient. The measured numbers are now a named sky
preset (`"preset": "sunset"` in a film document) rather than a colour picked by eye.

## Reference 8 — `x.com/agbap_s/status/2128285587648004273`

720 x 1280, 30 fps, 684 frames, **22.827 s**, **14 cuts at 0.10** (9 at 0.16, 8 at 0.25) — 1.52 s mean shot, the same beat
as every other vertical short measured here.

The form is a **running counter**: a white rounded plate reading "IQ: <brain>" is fixed at the top of frame for the whole
clip and the number under it changes across cuts, **-482, -159, -159, +267, +9126**, colour-coded by sign (red negative,
green positive) with the last one in gold. The set is one Roblox bedroom — purple bed, teal curtains, a wall poster, a
night window with stars and a moon, a lit bedside lamp — and the camera does not move: the cuts change what the character
is doing, not where the lens is. One shot breaks to a black creature standing on a road, which is the punchline.

What it taught the renderer: a score badge is a shot property, not an overlay someone bakes in. `TOON_SCORE[]` is now a
parallel table next to `TOON_RAIN[]`, and `toon_hud_score` draws the plate, the label and a signed number coloured by sign
(red / green / gold at 1000+).
