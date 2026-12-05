# The script is the scene description

Nine lines. Each line names an event, an object, or a change. The picture's job is to *perform* that event, not to hold a
camera on two men while the words go past. A pan is not a scene.

What the film currently does, from `films/twobit.json`: **15 shots, all `set: 5`, pose 1–3, one `to` pair in the whole
film (beat 7).** Fourteen shots are a state, not an event. That is the whole fault: the document has no event in it.

## Line → what the frame must show

| # | Line | The event in the words | What the frame must show |
|---|------|------------------------|--------------------------|
| 1 | *Nobody here but the two of us.* | Emptiness, and exactly two people in it | Wide, empty stop: shelter, sign, road with no vehicle. The lead walking in. Nobody else. |
| 2 | *He was already waiting when I got there.* | He was there **before** — an arrival | The lead enters from the far end and closes the gap to a man already standing. Two marks: `mark [3.2,2.2] → to [0,2.2]`. |
| 3 | *I said the bus was late.* | Speech, about a missing object | Close on the lead's face, mouth driving on the envelope; the road behind him **empty**. |
| 4 | *He watched the road and said nothing.* | His gaze, and his silence | Cut to the stranger from behind/side, head aligned with the road, mouth shut, no caption while he says nothing. |
| 5 | *So I said it again, louder.* | Repetition, more force | Tighter than shot 3, the lead leaning in, gesture amplitude up. The same words, harder. |
| 6 | *He turned his head about an inch.* | A small physical event | Extreme close on the stranger's head; a few degrees of yaw across the shot, nothing else moving. |
| 7 | *The bus came.* | An object arrives | The bus **in frame**, stopped at the kerb, filling the background. Not crossing behind: arriving. |
| 8 | *He stayed on the kerb.* | He does not move as others would | The stranger full height at the kerb, bus door open beside him, his marks identical. |
| 9 | *I got on.* | One man goes | The lead walking to the door and out of frame, fighting the shot's own framing as he leaves. |
| 10 | *He stayed at the stop.* | The contrast, restated | The stranger **alone** in the frame, the bus gone or leaving. |
| 11 | *He was there again.* | Time passed, same place, same man | A morning: same stop, different light, the stranger already there, the lead arriving — the mirror of line 2. |

## What each gap needs

- **Arrival / departure**: `mark` + `to` per shot. Works today (beat 7 proves it). Unused in 14 shots.
- **Speech**: `talker` + the measured envelope drives the mouth. Present, but the shot must be *about* the speaking face.
- **Silence**: a shot with no caption and a closed mouth. Legible only if the previous shot was talking.
- **A small physical event**: head yaw animated across the shot — `to` marks do not carry yaw yet; `byaw` is per shot.
- **Arrival of an object**: the `bus` channel (`mode 1–3`), parsed by nothing today.
- **Time passing**: a second set or a light change between beat 7 and 8 (morning). `set:` is `5` on every shot.

## The rule

Every line gets a shot in which something *changes*: a person enters or leaves, a vehicle arrives, a head turns, a mouth
moves, or the light changes. A shot in which nothing changes had better be the one where the line says nothing changes —
and even then it has to be framed as a held beat against motion on either side of it.
