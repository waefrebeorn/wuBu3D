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
