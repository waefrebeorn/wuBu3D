# REGISTERS — the two paces this genre is written in, and what our voice can actually do

Measured from three reference films and from this box's own TTS. Every number below was printed by a command, not
estimated.

## The two registers

| | DENSE | SPARSE |
|---|---|---|
| references | @_robloxstories "In This World, A Mask…" 160.33 s, @0xFrosteeze "In this Town at 10…" 174.01 s | "THE COZY LOFT" (55 words), film4 |
| words | 702 / 754 | 55 / 57 |
| words per second | **4.39 / 4.33** | ~1.7 |
| segments | 106 / 85 (mean 6.6 / 8.8 words) | 9 |
| longest gap between words | **0.54 / 0.70 s** | 2.12 s |
| true silence at −45 dB/0.3 s | **0 / 1** | 11 |
| cuts | 126 / 122 → **1.27 / 1.41 s** a shot | 18 → 1.86 s |
| loudness | −14.7 / −14.2 LUFS | −16.9 |
| loudness range | 1.5 / 2.0 LU | 5.1 |
| true peak | −2.0 / −1.0 dBFS | −3.3 |

Dense is the register both measured accounts work in. Sparse is the loft, and film4. They are not variations of one
grammar; they have different silence, different cut rate and different loudness, and `tools/filmcheck.py` now
scores a script against the register it declares.

## What our voice can actually reach

edge_tts `en-US-GuyNeural`, one nine-word line, raw file duration:

| rate | duration | words/s (raw) |
|---|---|---|
| +0 % | 3.62 s | 2.48 |
| +25 % | 2.90 s | 3.10 |
| +45 % | 2.52 s | 3.57 |
| +60 % | 2.28 s | 3.95 |
| +80 % | 2.04 s | 4.41 |
| +100 % | 1.87 s | 4.81 |
| +120/140/160 % | 1.87 s | 4.81 — **the engine saturates** |

So the engine's ceiling is 4.81 raw, which is above the lane's 4.33–4.39 — the lane is reachable, but only near the
top of the dial.

## The padding, which is where the real miss was

The first full-film measurement of `films/nine.json` at +80 % came out at **47.93 s, 3.51 words/s** — far short of
the arithmetic model's 4.2. The cause was not the rate: **edge_tts pads every line with 0.3–0.5 s of dead air**, and
across 24 lines that is eight seconds of silence the script never asked for. The reference films have no such
padding; their only gaps are the 0.3–0.7 s ones written into the narration.

Trimming each line head and tail at −45 dB before layout, and then laying in only the written gaps:

| setting | film duration | words/s |
|---|---|---|
| +80 %, untrimmed | 47.93 s | 3.51 |
| +80 %, trimmed | 36.26 s | 4.63 |
| +70 %, trimmed | 37.91 s | 4.43 |
| **+65 %, trimmed** | **38.81 s** | **4.33** |
| +60 %, trimmed | 39.72 s | 4.23 |

**`+65 %` with trimming is the dense setting**: 4.33 words/s, exactly the frosteeze measurement. Sparse stays at
`−20 %` (2.76, which is what film4's container measured).

## What this changes

1. `tools/voice_check.py` speaks a `films/*.json` with the register's rate, trims, lays the gaps, and prints the
   real duration and real words per second. A script is now checkable before it reaches a renderer, and the check
   is the actual audio rather than arithmetic.
2. The arithmetic model in `compile_film.py` is calibrated for the sparse register (2.76 w/s). Dense films must be
   timed from `voice_check.py`'s output, and the model should learn the trimmed dense rate (4.33) once a dense film
   has been rendered and measured.
3. A dense film is not a longer sparse film. It is more words, shorter gaps, faster cuts and a hotter master, and
   the difference is measurable at four separate points.
