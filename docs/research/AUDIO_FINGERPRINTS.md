# AUDIO FINGERPRINTS — what the three references sound like and what they say

`loft` (32.61 s), `numbers` (159.82 s) and `tung` (108.42 s), all mono Ogg Vorbis
(24.7 / 51.3 / 48.0 kbps) at `refs/audio/`. Every figure below was printed by a
command that is written in this file. Nothing here was judged by ear or estimated.

## 0. How every number was produced

```sh
cd /opt/data/work/wubu3d/refs/audio

# durations / codec (figures in §1 and the headers)
for f in loft numbers tung; do
  ffprobe -v error -show_entries format=duration,bit_rate:stream=codec_name,sample_rate,channels \
          -of default=nw=1 $f.ogg; done

# 16 kHz mono working copies for both analysers
for f in loft numbers tung; do ffmpeg -y -v error -i $f.ogg -ac 1 -ar 16000 ${f}16.wav; done

# voice analyser self-check, run before any measurement
/opt/data/shitpost-box/bin/c11_voice --selftest

# colour / timbre  (per-frame features, 16 ms hop)
for f in loft numbers tung; do
  /opt/data/shitpost-box/bin/c11_mir features ${f}16.wav ${f}.mir.json; done

# pitch / voicing / HNR  (10 ms hop, 64 ms window, 50-800 Hz)
for f in loft numbers tung; do
  /opt/data/shitpost-box/bin/c11_voice ${f}16.wav ${f}.voice.json ${f}.vbounds.json; done

# speech, faster-whisper small.en, word timestamps
export PYTHONPATH=/opt/data/shitpost-box/pylibs
for f in loft tung numbers; do
  python3 /opt/data/work/wubu3d/tools/af_transcribe.py ${f}16.wav ${f}.words.json ${f}.txt; done

# every statistic quoted below, printed from the four JSON files above
python3 /opt/data/work/wubu3d/tools/af_stats.py > refs/audio/af_stats.txt
```

`c11_voice --selftest` output:

```
selftest: sine median f0 = 220.64 Hz (err 0.289%) PASS
selftest: noise burst voiced fraction = 0.000 PASS
selftest: silence voiced fraction = 0.000 PASS
selftest: ALL PASS
```

Analyser stdout actually returned (`c11_mir`):

```
loft     521760 samples, 32.61s @ 16000 Hz | 2040 frames, hop 0.0160s | tempo 192.5 BPM (ac 0.266) period 0.3117s | DP beats: 104
numbers 2557167 samples, 159.82s @ 16000 Hz | 9990 frames, hop 0.0160s | tempo  66.5 BPM (ac 0.050) period 0.9023s | DP beats: 178
tung    1734656 samples, 108.42s @ 16000 Hz | 6777 frames, hop 0.0160s | tempo 192.5 BPM (ac 0.063) period 0.3117s | DP beats: 349
```

`c11_voice` stdout:

```
loft:    3262 frames, 10 segments
numbers: 15983 frames, 21 segments
tung:    10842 frames, 10 segments
```

Transcripts land as `refs/audio/<name>.words.json` (per-word `{w,s,e,p}` plus
segments) and `refs/audio/<name>.txt` (readable `[start -> end] text`).

## 1. The three fingerprints at a glance

| film | role | dur s | words | f0 med Hz | f0 p10-p90 | voiced % | HNR med dB | centroid Hz | rolloff Hz | contrast dB | tempo | n_beats |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| loft | the talker | 32.61 | 55 | 153.2 | 131.0-180.5 | 12.2 | 10.3 | 1704.4 | 3390.6 | 19.84 | 192.5 | 104 |
| numbers | story / price tags | 159.82 | 712 | 189.1 | 107.8-266.7 | 5.1 | 9.4 | 1523.5 | 3171.9 | 19.13 | 66.5 | 178 |
| tung | story / brainrot | 108.42 | 371 | 240.5 | 132.0-425.0 | 22.5 | 11.4 | 1527.3 | 3000.0 | 22.33 | 192.5 | 349 |

Source: `af_stats.txt` SUMMARY block. `centroid`/`rolloff`/`contrast` are medians
over frames with rms > 0; `f0`/`voiced`/`HNR` are from `c11_voice`.

Read across: all three sit in the **same spectral place** (centroid 1.52-1.70 kHz,
rolloff 3.0-3.4 kHz) and differ mainly in **pitch and pace** — 153 Hz at 170 wpm,
189 Hz at 275 wpm, 240 Hz at 248 wpm.

---

## 2. `loft` — the talker

### 2.1 Speech

55 words, 9 Whisper segments, 11 punctuation sentences.

- merged speech span **19.42 s** → **2.83 words/s (169.9 wpm)**; on summed word
  durations (16.08 s) it is 3.42 w/s (205.2 wpm). The gap between the two is the
  silence Whisper's segment boxes swallow.
- median **5 words per sentence** (mean 5.0; lengths 6,4,6,5,7,6,6,4,1,5,5).
- median silence between sentences **1.72 s** (p10 1.12, p90 2.10, n=9).
- audible speech covers **13.94 s of 32.61 s = 42.7 %** of the film.

First 12 lines verbatim with start times — the file contains **11**, not 12. It
has 11 punctuation sentences and 11 audible speech blocks; sentence 5 is the
only one split across two blocks (by the 0.30 s pause in §2.4), so both counts
land on eleven (`af_stats.txt`, "first 12 sentences" + "loft speech blocks").

| # | word start s | line (verbatim) |
|---|---|---|
| 1 | 0.00 | My landlord calls this apartment cozy. |
| 2 | 4.54 | There is one window. |
| 3 | 7.12 | It looks at a brick wall. |
| 4 | 10.48 | I asked about the light. |
| 5 | 13.44 | He said, you get used to it. |
| 6 | 17.36 | I have lived here two years. |
| 7 | 20.78 | I am not used to it. |
| 8 | 24.48 | The rent is $900. |
| 9 | 25.98 | dollars. |
| 10 | 28.32 | So I have a view. |
| 11 | 30.74 | It is just very close. |

Line 9 costs us nothing to keep: Whisper splits "$900." and "dollars." at the
full stop, but the audio does not pause there — both words sit inside one 1.74 s
audible block (24.74-26.48, §2.4) with zero word gap between them. So when we
script this line, put no pause at that full stop; "dollars." is a continuation,
not a beat. It is the only 1-word line in the film.

### 2.2 Voice / emotion

Command: `c11_voice loft16.wav loft.voice.json loft.vbounds.json` (figures from
`af_stats.txt`, `loft` block, `voice:` and `f0 histogram` lines).

| measure | value |
|---|---|
| f0 median (voiced frames, `f0_yin`) | **153.2 Hz** |
| f0 p10 / p90 | 131.0 / 180.5 Hz |
| expressive range | **5.5 semitones** across the whole film |
| f0 histogram (25 Hz bins) | 100:23, 125:144, 150:180, 175:20, 200:16, 225:12, 250:4 |
| frames voiced (`voicing>=0.7 & cpp>=0.5 & hnr>=8`) | **12.2 %** (399 / 3262) |
| median HNR (voiced) | **10.3 dB** (p10 8.4, p90 13.8) |
| HNR ≥ 8 dB alone | 12.4 % of frames — this is what binds the gate |

**What that voice is a person doing: a low male voice doing deadpan.** 153 Hz with
180 of 399 voiced frames inside one 25 Hz bin and only 5.5 semitones of total
movement — no lift, no smile, no rise at the line ends. The joke is carried
entirely by the 1.7 s pauses, not by the delivery.

### 2.3 Colour / timbre

Command: `c11_mir features loft16.wav loft.mir.json`.

| measure | value |
|---|---|
| median spectral centroid (sounding frames) | **1704.4 Hz** (p10 949.0, p90 4514.5) |
| median spectral rolloff | **3390.6 Hz** (p10 1546.9, p90 6828.1) |
| most common chroma class | **A** — 189 of 1220 frames (15.5 %), next D# 140, G# 130 |
| mean chroma share | A 9.1 %, others 7.5-8.8 % (chance is 8.3 %) |
| mean spectral contrast | **19.84 dB** (bands 23.10 / 14.52 / 16.61 / 17.52 / 18.99 / 27.05 / 21.10) |
| tempo / beats | 192.5 BPM (ac 0.266) / 104 beats |
| mean loudness (whole band) | **29.75 dB** mean, 44.14 dB median over 71 sounding beats |
| median speech rms | 0.0587 (**-24.6 dBFS**), p95 0.1650 |
| silence floor | p05 rms **0.0000** — true digital silence between lines |

**Verdict: mid, not dark, not bright; tonal-leaning but thin.** The centroid is
1.7 kHz with a 3.4 kHz rolloff, so there is nothing up top to make it "bright"
and nothing below 950 Hz at p10 to make it "dark". Contrast of 19.84 dB says the
harmonics stand out of the noise floor (tonal side of the line), but the second of the seven
contrast bands (14.52 dB) is the weakest of the seven — this is a close, dry
voice with no body, which is exactly why the room reads as small and cheap.

The 192.5 BPM figure is **not music**: the autocorrelation peak is 0.266 on a
track that is 42.7 % speech with digital silence between lines, so the beat
tracker is locking onto syllable onsets. Do not build a click to it.

### 2.4 A/B — the 11 speech blocks against the transcript

Blocks from the `c11_mir` rms table: frames with rms ≥ 0.02, merged across gaps
≤ 0.25 s, kept if ≥ 0.15 s. Printed by `af_stats.py` ("loft speech blocks").

| # | start | end | len s | words in block | silence before |
|---|---|---|---|---|---|
| 1 | 0.70 | 2.94 | 2.24 | My landlord calls this apartment cozy. | — |
| 2 | 4.58 | 5.66 | 1.08 | There is one window. | 1.64 |
| 3 | 7.28 | 8.56 | 1.28 | It looks at a brick wall. | 1.62 |
| 4 | 10.56 | 11.79 | 1.23 | I asked about the light. | 2.00 |
| 5 | 13.60 | 14.05 | 0.45 | He said, | 1.81 |
| 6 | 14.35 | 15.23 | 0.88 | you get used to it. | 0.30 |
| 7 | 17.78 | 19.22 | 1.44 | I have lived here two years. | 2.55 |
| 8 | 20.86 | 21.98 | 1.12 | I am not used to it. | 1.64 |
| 9 | 24.74 | 26.48 | 1.74 | The rent is $900. dollars. | 2.76 |
| 10 | 28.62 | 29.68 | 1.06 | So I have a view. | 2.14 |
| 11 | 30.74 | 32.16 | 1.42 | It is just very close. | 1.06 |

Total speech 13.94 s of 32.61 s. Median block 1.23 s, median gap 1.64 s: the
film is **roughly 40 % voice, 60 % air**, and every block is one clause.

Whisper's word starts and the audible onsets disagree, and the disagreement is
worth knowing before we lip-sync anything (`af_stats.py`, "words-vs-audible"):

```
words   0.00-  2.82  audible 0.70-2.94      My landlord calls this apartment cozy.
words   4.54-  5.62  audible 4.58-5.66      There is one window.
words   7.12-  8.50  audible 7.28-8.56      It looks at a brick wall.
words  10.48- 11.82  audible 10.56-11.79    I asked about the light.
words  13.44- 15.42  audible 13.60-14.05    He said, you get used to it.
words  17.36- 19.08  audible 17.78-19.22    I have lived here two years.
words  20.78- 22.38  audible 20.86-21.98    I am not used to it.
words  24.48- 25.98  audible 24.74-26.48    The rent is $900.
words  25.98- 26.40  audible 24.74-26.48    dollars.
words  28.32- 29.62  audible 28.62-29.68    So I have a view.
words  30.74- 31.98  audible 30.74-32.16    It is just very close.
```

Block 1 is the bad one: Whisper puts "My" at 0.00, the first audible frame is
0.70. Everywhere else the offset is 0.00-0.42 s. Treat Whisper word starts as
±0.4 s, and never put a mouth shape on 0.00-0.70 of `loft`.

---

## 3. `numbers` — the story with prices on children's necks

The brief called this "the primer". It is not a counting video: it is a
first-person dystopian story in which every child wears a number that is a price.
What functions as a label is the number. That is what §3.4 lists.

### 3.1 Speech

712 words, 43 Whisper segments, 33 sentences.

- merged speech span **155.58 s** → **4.58 words/s (274.6 wpm)**; word-duration
  basis 4.78 w/s (287.0 wpm).
- median **13 words per sentence** (mean 21.6).
- median silence between sentences **0.24 s** (p10 0.18, p90 0.34, n=24).
- **100.0 % of frames sound** — there is no silence anywhere in 159.82 s.

First 12 lines verbatim with start times:

| # | word start s | line (verbatim, truncated at 110 chars) |
|---|---|---|
| 1 | 0.00 | In my house, every kid has a number stamped on their neck, and when I was 11, I found out it's a price. |
| 2 | 5.04 | There were 40 of us, living behind a huge wall with the nicest lady alive. |
| 3 | 8.72 | We called her Mother. |
| 4 | 9.66 | Every morning she gave us a test, and every Sunday she stamped our necks again. |
| 5 | 13.02 | If you did well, your number went up, so we'd line up after and compare, like it was a game. |
| 6 | 16.86 | My best friend Wes had the highest number in the house. |
| 7 | 19.04 | I had the second, Rory had the third, and he read all day and acted like he didn't care. |
| 8 | 22.84 | Every so often, a kid got adopted. |
| 9 | 24.66 | They packed a little bag, waved from the gate, and that was it. |
| 10 | 27.10 | Then, little B got adopted. |
| 11 | 28.90 | She was seven. |
| 12 | 29.68 | After she left, I found her inhaler on the sink, and she couldn't even climb stairs without it. |

Caveat that matters for the median: Whisper stops emitting full stops at 56.70 s
— 18 of the 43 segments have no terminal punctuation, and the run-ons start
there. So 33 sentences is a **floor**, and the 13-word median is inflated by those
run-ons; the true spoken sentence length in the first minute, where punctuation is
intact, is 3-23 words (first twelve above).

### 3.2 Voice / emotion

| measure | value |
|---|---|
| f0 median | **189.1 Hz** |
| f0 p10 / p90 | 107.8 / 266.7 Hz |
| expressive range | **15.7 semitones** |
| f0 histogram | 100:92, 125:87, 150:107, **175:159**, 200:114, 225:98, 250:61, 275:21, plus 19 frames in the 50-75 Hz bin |
| frames voiced | **5.1 %** (821 / 15983) |
| median HNR (voiced) | **9.4 dB** (p10 8.2, p90 12.2) |
| HNR ≥ 8 dB alone | 5.2 % of frames; cpp passes 100.0 %, voicing 21.5 % |

**What that voice is a person doing: a single narrator telling an urgent
first-person story at speed.** 274.6 wpm, 15.7 semitones of swing (2.9x
`loft`'s range), and a 0.24 s median gap between sentences — the reader never
stops to let a line land. The 5.1 % voiced figure is low only because HNR ≥ 8 dB
is the binding gate on a fast, breathy close-mic read; `voicing` alone passes
21.5 % of frames.

### 3.3 Colour / timbre

| measure | value |
|---|---|
| median spectral centroid | **1523.5 Hz** (p10 564.8, p90 3058.6) |
| median spectral rolloff | **3171.9 Hz** (p10 765.6, p90 6375.0) |
| most common chroma class | **A** — 1520 of 9987 frames (15.2 %), next F 964, C 950 |
| mean chroma share | A 9.0 %, others 7.7-8.7 % (chance 8.3 %) |
| mean spectral contrast | **19.13 dB** (16.98 / 14.30 / 17.60 / 19.58 / 20.42 / 25.17 / 19.88) |
| tempo / beats | 66.5 BPM (**ac 0.050**) / 178 beats |
| mean loudness (whole band) | **55.61 dB** mean, 55.86 dB median, 178/178 beats |
| median speech rms | 0.1649 (**-15.7 dBFS**), p95 0.3172 |
| gap floor | p05 rms 0.0508 = **-10.2 dB below the speech median** |

**Verdict: mid, and the least tonal of the three.** Centroid 1523.5 Hz and
rolloff 3171.9 Hz put it in the same mid band as the other two, but contrast
19.13 dB is the lowest of the set — a continuous, slightly washy bed of sound
behind the voice rather than clean dry speech. The 66.5 BPM is not a beat: the
autocorrelation peak is 0.050, five times weaker than `loft`'s. There is a
sustained something under the voice (nothing ever goes quiet: p05 sits only
10.2 dB under the median), but it does not pulse.

### 3.4 The first 10 labels with times

Number tokens in spoken order, word-level times from the transcript (`af_stats.py`,
"number labels spoken"):

| # | t s | label | as spoken |
|---|---|---|---|
| 1 | 3.30 | 11 | "when I was 11" |
| 2 | 5.26 | 40 | "There were 40 of us" |
| 3 | 19.40 | second | "I had the second" |
| 4 | 20.38 | third | "Rory had the third" |
| 5 | 29.04 | seven | "She was seven." |
| 6 | 41.76 | Two | "Two things stood over her" — narration numeral, not a neck label |
| 7 | 45.04 | One | "One of them bent down" — narration numeral |
| 8 | 46.74 | Four hundred | "Four hundred? For this?" |
| 9 | 50.40 | eleven | "my eleven-year-olds" |
| 10 | 55.38 | twelve | "Everybody gets adopted by twelve" |

The price ladder proper is 11 → 40 in the house → second/third ranks → seven →
four hundred → twelve as the deadline. Every label is spoken inside a running sentence and
nothing in the track is ever silent (100.0 % of frames sound), so **no label ever
gets its own beat or its own shot of silence**. That is the mechanism: the horror
numbers are delivered as offhand as the weather.

---

## 4. `tung` — the brainrot story

### 4.1 Speech

371 words, 38 Whisper segments, 40 sentences.

- merged speech span **89.88 s** → **4.13 words/s (247.7 wpm)**; word-duration
  basis 4.48 w/s (268.6 wpm).
- median **8 words per sentence** (mean 9.3).
- median silence between sentences **0.48 s** (p10 0.24, p90 0.78, n=37).
- **99.8 % of frames sound**.

First 12 lines verbatim with start times:

| # | word start s | line (verbatim) |
|---|---|---|
| 1 | 0.00 | In this town, Tung Tung Tung Sahor is the ruler. |
| 2 | 2.56 | There's no police, and there's no prison. |
| 3 | 4.50 | Just a giant wooden log with a baseball bat. |
| 4 | 6.76 | You see, if you break a rule here, you don't go to jail. |
| 5 | 9.64 | Triple T walks up to you. |
| 6 | 11.02 | Tung! |
| 7 | 11.76 | Tung! |
| 8 | 12.70 | TUNGAAAA! |
| 9 | 13.30 | Then he bonks you on the head with his bat, and you turn into a tree. |
| 10 | 16.42 | Don't worry, it's not forever. |
| 11 | 17.92 | Once you learn your lesson, he bonks you back. |
| 12 | 20.54 | Mr. Peterson crossed the road on a red light. |

### 4.2 Voice / emotion

| measure | value |
|---|---|
| f0 median | **240.5 Hz** |
| f0 p10 / p90 | 132.0 / 425.0 Hz |
| expressive range | **20.2 semitones** |
| f0 histogram | 100:110, **125:325**, 150:178, 175:206, 200:152, 225:225, 275:381, **350:459**, 425:91, 475:62 |
| frames voiced | **22.5 %** (2442 / 10842) |
| median HNR (voiced) | **11.4 dB** (p10 8.6, p90 15.7) |
| HNR ≥ 8 dB alone | 22.6 %; voicing alone 41.4 %; cpp 99.8 % |

**What that voice is a person doing: a bright, sing-song storybook narrator
shouting on the punchlines.** 240.5 Hz median, 20.2 semitones of range — 3.7x
`loft`'s — and 22.5 % voiced frames, twice `loft`'s, because the read is
forward and energetic instead of flat. The repeated "Tung! Tung! TUNGAAAA!"
(11.02 / 11.76 / 12.70) is the tell: the voice is a performance, not a read.

Read the f0 histogram with care: peaks at 125, 275 and 350 Hz are octave
multiples of one another, so a slice of these estimates are octave errors and
the median is good to about ±1 octave. The p10 of 132 Hz is probably the same
voice an octave down, not a second speaker.

### 4.3 Colour / timbre

| measure | value |
|---|---|
| median spectral centroid | **1527.3 Hz** (p10 967.1, p90 2892.6) |
| median spectral rolloff | **3000.0 Hz** (p10 1718.8, p90 5828.1) |
| most common chroma class | **F#** — 1010 of 6765 frames (14.9 %), next C# 861, F 765 |
| mean chroma share | F# 9.7 %, F 9.5 %, C# 9.2 %, D# 7.1 % (chance 8.3 %) |
| mean spectral contrast | **22.33 dB** (19.87 / 16.55 / 19.70 / 21.88 / 23.91 / 32.10 / 22.31) |
| tempo / beats | 192.5 BPM (**ac 0.063**) / 349 beats |
| mean loudness (whole band) | **47.45 dB** mean, 48.54 dB median, 349/349 beats |
| median speech rms | 0.1129 (**-18.9 dBFS**), p95 0.2838 |
| gap floor | p05 0.0220 = **-14.2 dB below the speech median** |

**Verdict: mid, and the most tonal of the three.** Contrast 22.33 dB is the
highest, and its top band (32.10 dB) is 5 dB above the other two — a crisp,
present read with clear harmonic peaks over the bed. The centroid is still
1527 Hz and the rolloff 3000 Hz, so "tonal" here does not mean "bright": it
means clean and forward, not airy.

The 192.5 BPM / ac 0.063 is the same story as `loft`: speech onsets, not music.
349 beats across 108.4 s works out to roughly one beat per word of the 371-word script.

---

## 5. What the tools did not measure (read before quoting anything above)

1. **`f0_hz` is unusable on these files.** `c11_voice` writes `f0_hz` from the
   Viterbi pyin path and `f0_yin` from the raw YIN estimate. On `loft` the pyin
   path selects unvoiced for **all 3262 frames** (`f0_hz` nonzero on 0 frames,
   `pyin_voiced` on 0), and on `tung` for 1573 of its 2442 voiced frames. Every pitch
   figure above uses **`f0_yin` on frames the gate marked voiced**. If anyone
   reads `f0_hz` from these JSONs they will get zeros, not silence.
2. **The voiced percentage is an HNR percentage.** The gate is
   `voicing>=0.7 & cpp>=0.5 & hnr>=8`, and HNR alone passes 12.4 / 5.2 / 22.6 %
   of frames while cpp passes 59.3 / 100.0 / 99.8 %. So `voiced` ≈ "frames with
   HNR ≥ 8 dB", and the median HNR sits just above that floor (10.3 / 9.4 /
   11.4 dB) by construction. It is a censored statistic, not a description of
   voice quality.
3. **Chroma carries no key information here.** Every class averages 7.1-9.7 % of
   the chroma energy (chance is 8.3 %), and the per-frame argmax reaches only
   14.9-15.5 %. The "most common class" rows are the modal argmax, not a key.
   Do not score these films as being in A or F#.
4. **Tempo is only credible on `loft`.** Autocorrelation peaks are 0.266 / 0.050 /
   0.063. `loft`'s 192.5 BPM is syllable onsets on 42.7 %-duty speech; the other
   two are below any usable beat threshold.
5. **Whisper punctuation is incomplete.** `numbers` has 18 of 43 segments with no
   terminal punctuation, starting at 56.70 s; `tung` has 5 of 38, running
   57.04-79.36 s. So their sentence counts (33 and 40) are floors and their
   words-per-sentence medians (13 and 8) are inflated by run-ons. `loft` is fully
   punctuated: 0 of 9 segments bare.
6. **`c11_voice` found 10 segments on `loft`, not 11.** Its bounder bridges the
   0.30 s pause inside "He said, you get used to it." (segment 13.33-15.17). The
   rms block rule in §2.4 splits it, which is why the transcript has 11 lines and
   the voice analyser has 10 segments.
7. **Word times are ±0.4 s at block heads.** Whisper pads the first word of a
   segment: `loft` line 1 is timed 0.00 but is not audible until 0.70.

---

## 6. What we must copy

Eight settings, each tied to a measured value and to the knob in our own
renderer/TTS that reproduces it. Values in brackets are the source line in
`refs/audio/af_stats.txt`.

1. **Talker pitch: 153.2 Hz, 5.5 semitones of range.** [loft `f0` median 153.2,
   p10-p90 131.0-180.5, `derived f0 span 5.5`] → TTS male voice, base f0 **150 Hz**,
   contour clamped to **130-180 Hz**, flat terminal on every statement; no upward
   inflection on line ends.
2. **Talker rate: 2.83 words/s.** [loft `wps 2.83`, `wpm 169.9`] → speak at
   **170 wpm**, i.e. 0.85x a 200 wpm default. The 3.42 w/s word-duration figure
   is articulation rate with the pauses pulled out — do not set the voice that
   fast, the pauses are doing the work.
3. **Talker line length: 5 words per sentence.** [loft `median words/sentence 5`,
   lengths 6,4,6,5,7,6,6,4,1,5,5] → script **4-7 word lines**, one clause each, 11
   lines for a 32 s film; one deliberate 1-word line for the turn.
4. **Talker silence: 1.72 s of true digital silence between lines.** [loft gaps
   median 1.72, p10 1.12, p90 2.10; `p05 0.0000`; speech 42.7 % of runtime] →
   insert **1.7 s (range 1.1-2.1)** between lines, **absolutely no room tone or
   bed** under this film's dialogue; the silences are the joke.
5. **Story rate and breath: 4.13-4.58 words/s, 0.24-0.48 s gaps.** [numbers
   `wps 4.58`, gaps 0.24; tung `wps 4.13`, gaps 0.48] → **250 wpm** narration
   (midpoint of the two), sentence gap **0.35 s** (midpoint of 0.24 and 0.48), no
   line longer than a breath; never leave a silent frame (both refs are
   99.8-100 % sounding).
6. **Bed level: -10.2 to -14.2 dB under dialogue, with no pulse.** [numbers `p05
   0.0508 -10.2 dB`; tung `p05 0.0220 -14.2 dB`; tempo_ac 0.050 / 0.063] → a
   **sustained pad or room tone at -12 dB** relative to dialogue rms, **no
   rhythmic music**; if we add music it must be a drone, because neither
   reference has a measurable beat.
7. **Brightness: centroid 1.5-1.7 kHz, rolloff 3.0-3.4 kHz.** [centroid 1704.4 /
   1523.5 / 1527.3; rolloff 3390.6 / 3171.9 / 3000.0; rolloff p90 6.8 / 6.4 /
   5.8 kHz] → **low-pass the voice at 7 kHz**, no high shelf and no 3-5 kHz
   presence boost; keep contrast in the **19-22 dB** range by mixing dry rather
   than by noise-reducing (over-reduction fakes contrast and sounds plastic).
8. **Punch-word emphasis: 9.9 semitones above base on the shout, everything
   else flat.** [tung `f0 p90/median 1.77x = +9.9 st`, 425.0 vs 240.5 Hz;
   "TUNGAAAA!" at 12.70; contrast 22.33 dB] → allow **one** emphasised word per
   8 s to reach **+10 semitones** (240 → ~425 Hz), then return to base on the
   next word; never carry the lift into the surrounding sentence.
