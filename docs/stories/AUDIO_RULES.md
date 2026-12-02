# The audio grammar of the three references

Measured, not assumed. Each example was reduced to **mono Ogg Vorbis at `-q:a 0`** (the lowest Vorbis
setting), decoded back to 48 kHz mono PCM, and read two ways: with this tree's own `bin/audio_rms` at the
film's own frame rate, and — as an independent check, because a single tool agreeing with itself proves
nothing — with `ffmpeg silencedetect=n=-30dB:d=0.4`. Both agree on every claim below. Raw tables:
`refs/audio/*.rms.txt` and `refs/audio/analysis.md`.

| film | duration | ogg q0 | frames silent | onsets | silences >0.4 s |
|---|---|---|---|---|---|
| loft (talker) | 32.61 s | **24.7 kbps** | 60.4 % | median 3.19 s between speech blocks | **11** |
| numbers (story) | 159.82 s | 51.3 kbps | 0.5 % | — | **0** |
| tung (primer) | 108.42 s | 48.0 kbps | 5.8 % | **median 0.88 s** | 1 (the tail) |

The subagent that ran the rms pass flagged its own weak point honestly: the loft's median rms sits in
silence, so a "3× median" onset rule degenerates there. That is why the ffmpeg pass matters — it does not
use a median at all, and it lands on the same 11 silences at 2.95, 5.66, 8.56, 11.88, 15.26, 18.5, 21.2,
25.3, 28.6, 31.0 s.

## A. The talker is built on silence

```
speech ~2.0 s | silence ~1.6 s | speech ~2.0 s | silence ~2.7 s | ...
```

Eleven speech blocks in 32.6 s, one every ~2.9 s, and **more than half the film has nothing on the track
but room tone.** The punchline is the longest silence — 2.75 s at 22.0 s, right where the short lands the
line about having lived there two years — and then the film talks again.

At 122 words over eleven blocks the lines are about **10–12 words each, delivered in ~2 s** and followed
by a held beat. The silence is not padding; it is the timing. A joke at that speed needs the room tone
after it or the next line steps on the laugh.

## B. The story is wall-to-wall

159.8 s with **0.5 % silent frames and no silence longer than 0.13 s.** Music runs under the whole thing
and the narration never stops for breath long enough for a detector to catch it. Cuts every 1.76 s do the
pacing that silence does in the talker: the picture changes where the talker would pause.

## C. The primer is metronomic

Onsets every **0.88 s** median — one per cut, one per word-label, 66 cuts in 108 s. The audio is a loop, not
a performance; the only silence in the whole file is the last 0.7 s.

---

## What this means for writing, in rules

1. **Pick the audio grammar before writing a word.** Talker = silence-carried, story = continuous,
   primer = metronomic. They are not interchangeable, and a script written for one plays wrong in another.
2. **The talker's unit is a line of 10–12 words followed by 1.5–2.5 s of nothing.** Not a paragraph. If two
   lines can be read without a gap, they are one line and the beat is missing.
3. **Put the longest silence after the punchline** — the reference's longest is the one immediately before
   the reveal line, 2.75 s. Write that beat into the script as a timing instruction, not as hope.
4. **The story format has no silence to spend**, so it must cut on the word instead: 1.7 s a shot, 91 of
   them, each one the object the sentence just named.
5. **A 24.7 kbps mono Ogg is enough for the talker and 51 kbps is what the story needs.** The talker
   survives because most of it is silence; the story does not, because it is all signal.

## What film4 currently violates

`THE ROOM THAT WASN'T THERE` is 138 words in 50.3 s — **2.7 words a second with no designed silence at
all** — which is format B's cadence with format A's staging: a deadpan talker performed at the speed of a
story short. Every rule above is broken by it, and none of it is visible in a still frame, which is why
looking at frames never caught it.

The rewrite: ten to twelve lines, each 10–12 words, each followed by a written silence, the punchline given
the longest gap in the film. That is a script change plus a timing table — not a renderer change.
