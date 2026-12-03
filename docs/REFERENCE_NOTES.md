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
