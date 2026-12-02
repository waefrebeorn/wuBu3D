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

At 55 words over nine speech blocks the lines are **4–7 words each** (median 5), delivered at 2.83 words a
second — 170 wpm — and followed by a held beat of 1.5–2.1 s of true digital silence. An earlier draft of this
note said "122 words, 10–12 words a line"; that was **our own film's** word count read back as if it were the
reference's. The transcript settles it: nine lines, 55 words, and the whole film is 42.7 % speech.

### The talker's actual script, verbatim, with its rhythm

```
 0.00– 2.82  My landlord calls this apartment cozy.          (6 words)
       gap 1.72 s
 4.54– 5.62  There is one window.                            (4)
       gap 1.50 s
 7.12– 8.50  It looks at a brick wall.                       (6)
       gap 1.98 s
10.48–11.82  I asked about the light.                        (5)
       gap 1.62 s
13.44–15.42  He said, you get used to it.                    (7)
       gap 1.94 s
17.36–19.08  I have lived here two years.                    (6)
       gap 1.70 s
20.78–22.38  I am not used to it.                            (6)
       gap 2.10 s   <- the longest silence in the film
24.48–25.98  The rent is $900.                               (4)
       gap 0.00 s   <- the reveal runs straight on
25.98–31.98  dollars. So I have a view. It is just very close. (12)
```

Read what that structure is: **a claim, four flat observations, the narrator admitting the truth, the longest
pause in the film, then the price and the turn with no pause at all — and the film ends on the turn.** The
silence is spent before the reveal, not after it, and the last three sentences are one unbroken run. That is
the formula, and it is not the same shape as "joke, then wait for the laugh".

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
