# VISION_QA — automated QA that can see what the gates cannot

Written because three defects shipped through gates that were all green: **a caption printed across a chest**,
**a shot of an empty room under the caption "THE BASEMENT"**, and **a subject at the frame edge**. Every gate we own
answers a question about pixels in aggregate — mean luma, subject height fraction, caption character count — and none
of them answers *"is this the picture the line promised?"* (`docs/GATES.md`: the question to ask of a passing gate is
not "is it right" but "what does it read").

This document is in two halves. §1–§5 are the survey: what exists, how big it is, whether it runs on 4 cores with no
AVX-512, and what number to gate on. §6 is the ranked plan, with install commands and measured runtimes on this box.

Everything marked **[measured here]** was run on this machine (4 cores, 1 effective, 3 GB RAM, Debian, no AVX-512,
`/usr/bin/python3` 3.13, CPU-only torch 2.15.0) on 2026-12-02, with the command given. Everything marked **[published]**
carries a URL. Estimates are labelled as estimates — there are three, and they are the three I could not run.

---

## 0. What the frame under discussion actually contains

`./film2 /tmp/f.y4m /tmp/f.wav --from=0 --to=0` (716 ms for the first frame, 176 ms/frame warm), converted with
`ffmpeg -i /tmp/f.y4m -frames:v 1 /tmp/frame0.png`, 540×960 @ 30 fps:

- The lead's head is cut by the left edge: the red cap's bounding box starts at **x = 1 px of 540 (0.2 %)** and runs to
  58.7 % of width. This is the shipped defect "subject at the frame edge", reproduced on demand.
- The caption `AT 9:14 I STOPPED` spans **x 8.3 %→90.7 % (82.6 % of frame width)**, rows **79.7 %→88.8 %** of height,
  and the band it sits in contains **1,635 distinct colours** — it is printed over the torso, not over clean
  background. This is the shipped defect "caption across a chest", reproduced on demand.
- Headroom (top of cap to top of frame) is **22.3 %** of frame height; the eyes sit near 36 % from the top, i.e. close
  to the one-third that the craft guides ask for (`https://en.wikipedia.org/wiki/Headroom_(photographic_framing)`).
  So the framing's *vertical* composition is fine and its *horizontal* placement is broken — which is exactly why
  "subject height fraction" (an existing gate) could not see it: height is the one number that was right.

Two of the three shipped defects are therefore reproducible from the current binary in one command each. That is the
negative-control material this document is built on: **every check below must fail on frame 0 of film2 and pass on a
frame that is correctly composed**, or it is not a check.

---

## 1. SEMANTIC ALIGNMENT — does the frame show what the caption says?

### 1.1 The models, their size, and whether they run here

| model | params | on-disk | CPU here? | reference |
|---|---|---|---|---|
| CLIP ViT-B/32 | 151.3 M **[measured here: `sum(p.numel())`]** (88 M image + 63 M text **[published]**) | 600 MB | yes, comfortably | https://imaged.dev/vision/model/clip-vit-b-32 · https://arxiv.org/abs/2103.00020 |
| CLIP ViT-L/14 | 428 M | ~1.7 GB | yes, ~3× slower | https://arxiv.org/abs/2103.00020 |
| SigLIP 2 ViT-B / L / So400m / g | 86 M / 303 M / 400 M / 1 B | 0.3–4 GB | ViT-B yes; So400m marginal | https://huggingface.co/papers/2502.14786 |
| BLIP-2 (Q-Former + frozen encoders) | 188 M trainable; 3.1–12.1 B total | 6–24 GB | 12 B total: no. Q-Former path only: yes | https://arxiv.org/abs/2301.12597 |
| ImageBind | ViT-H 630 M + 302 M text | ~2.5 GB | yes, slowly (ViT-H is the big one) | https://openaccess.thecvf.com/content/CVPR2023/papers/Girdhar_ImageBind_One_Embedding_Space_To_Bind_Them_All_CVPR_2023_paper.pdf |

CLIP ViT-B/32 is the only one of these that is *free* on this box, and it is the smallest model in the family that is
still worth running.

### 1.2 Measured cost of CLIP ViT-B/32 on this box **[measured here]**

`openai/clip-vit-base-patch32` through `transformers` 5.25.1, `torch.set_num_threads(1)`, fp32, 540×960 frame:

| operation | time |
|---|---|
| cold load (weights from disk + init) | 30.6 s |
| image encode, warm, 1 thread | **152–158 ms** (first call 29.1 s — lazy kernel init, not steady state) |
| text encode, 4 captions, warm | 61–64 ms |
| full forward: 1 image × 24 captions | 442–526 ms |
| peak RSS for the process | **928 MB** |

Published numbers bracket this: 20 ms/40 ms (text/image, PyTorch) on a dual Xeon Gold 6248R
(`https://github.com/akorobeinikov/CLIP-VIT-B-32`), 25.1 ms on an M1 Max CPU at f16
(`https://imaged.dev/vision/model/clip-vit-b-32`), and 260–400 ms on "a mid-range CPU" for 5 fps edge work
(`https://pub.towardsai.net/fire-detection-without-training-a-model-edge-rag-does-it-better-2c24a26fcd83`). Our
152 ms on one core is ordinary for this class of model; the 30 s cold load matters more than the inference.

### 1.3 CLIPScore is the published metric for exactly this question

Hessel et al., *CLIPScore: A Reference-free Evaluation Metric for Image Captioning*: CLIP cosine scaled by 2.5,
reference-free, and it beat CIDEr and SPICE on correlation with human caption judgements at the time
(`https://arxiv.org/html/2104.08718v1`). If a caption describes what is in the frame, CLIPScore is the number that was
built to say so.

### 1.4 And on our frames it does not work — measured, not assumed **[measured here]**

Forced choice: 24 candidate lines — the 22 sentences of `TOON_SCRIPT_TEXT` plus the two decoys `an empty room` and
`a caption card on a black screen` — scored against the real frame 0, whose true line is
*"At 9:14 I stopped walking."*

```
frame0.png  forward 526 ms (1 thread)
  1. 27.381  I sell hot dogs on Main Street.
  2. 26.898  In this town, everybody is an NPC.
  3. 25.617  Stop walking, and the town deletes you.
  ...
  TRUE: sim 21.237  rank 16/24
  empty_room 21.768   caption_card 19.923
```

The true line ranks **16th of 24**, *below* "an empty room" (21.77 vs 21.24), and the whole spread from best to worst
is 7.5 logits. On frame 600 the ordering changes but the margin does not. So on flat-shaded, high-key, cartoon frames
CLIP's embedding says "this is a street scene with people talking about a town" and nothing finer — as one would expect
from the evidence that CLIP is at chance on compositional distinctions: on Winoground, CLIP ViT-B/32 scores a group
score of **8.00** against **85.50** for humans, with 6.25 % random chance
(`https://arxiv.org/html/2204.03162`).

**Conclusion, and it is the single most useful finding in this document: a CLIP similarity gate on our own frames will
either never fire or fire on everything.** Absolute thresholds are unusable (no margin), and relative ranking within
the film does not recover the true line. CLIP is not the semantic gate. It is useful for one narrower thing — telling
**two shots of the same film apart** ("is this the street or the basement?"), where the candidates are far apart and
the frame is not competing against 22 near-identical lines about the same story.

---

## 2. VLM-AS-JUDGE — grading a frame against a rubric

### 2.1 The open models, with published numbers

| model | params / disk | published benchmark | CPU verdict |
|---|---|---|---|
| **Qwen2.5-VL-3B** | 3 B | MMMU 53.1, DocVQA 93.9, OCRBench 797 | **the only one with a real CPU measurement** — see 2.2 |
| Qwen2.5-VL-7B | 7 B | MMMU 58.6, MMMU-Pro 38.3, MVBench 69.6 | possible, ~2.5× the 3B cost |
| Qwen2.5-VL-72B | 72 B | MMMU 70.2 | no |
| **InternVL2.5-1B / 2B / 4B** | 0.9 B (1.8 GB) / 2.2 B (4.2 GB) / 4.2 B (7.8 GB) | MMMU 40.9 / 43.6 / 52.3 | 1B yes, 4B maybe |
| InternVL2.5-8B+ | 8.1 B (16 GB) … 76.3 B | MMMU 56.0 … 70+ | no |
| **LLaVA-OneVision-0.5B** | 0.5 B | MMMU **31.4**, MMBench 52.1, MMStar 37.5 | yes, and it is visibly weak |
| LLaVA-OneVision-7B | 7 B | MMMU 48.8, MMBench 80.8 | marginal |
| **Moondream 2** | 1.86 B / ~2 GB | VQAv2 76.8, GQA 60.6, TextVQA 46.4, CountBenchQA 86.4 | **yes — has published CPU tok/s** |
| **Florence-2-base / large** | 0.23 B / 0.77 B | COCO caption CIDEr 133.0 / 135.6; COCO det mAP 34.7 / 37.5 | base yes; "may be very slow" per its own docs |
| **Prometheus-Vision-7B / 13B** | 7 B / 13 B | Pearson vs human: **0.411** (7B), **0.786** (13B) on LLaVA-Bench | 7B marginal, 13B no |

Sources: Qwen2.5-VL `https://arxiv.org/html/2502.13923` and `https://github.com/QwenLM/Qwen2.5-VL`; InternVL 2.5
`https://arxiv.org/pdf/2412.05271` and the size table at
`https://internvl.readthedocs.io/en/latest/internvl2.5/evaluation.html`; LLaVA-OneVision
`https://arxiv.org/html/2408.03326v3` (Table 2); Moondream `https://huggingface.co/vikhyatk/moondream2` and
`https://replicate.com/martintmv-git/moondream2/readme`; Florence-2
`https://huggingface.co/microsoft/Florence-2-large` and the CPU warning at
`https://github.com/roboflow/inference/blob/main/inference_models/docs/models/florence2.md`; Prometheus-Vision
`https://arxiv.org/html/2401.06591`.

### 2.2 What a VLM actually costs per frame on a CPU **[published, one real run]**

The only CPU timing I could find for a model of this class, from a llama.cpp issue thread running
`Qwen2.5-VL-3B-Instruct-q6_k_l` on CPU (`https://github.com/ggerganov/llama.cpp/issues/11483`):

```
prompt eval time = 36538.40 ms / 744 tokens (20.36 tokens per second)
eval time        = 35867.17 ms / 353 runs   ( 9.84 tokens per second)
```

744 prompt tokens (image + rubric) at 20.4 tok/s = **36.5 s prefill**; 64 output tokens at 9.8 tok/s = **6.5 s**.
**≈ 43 s per judged frame, one frame at a time.** For 41 keyframes that is 29 minutes; for one frame per shot of a
60 s film it is affordable overnight and unusable in a per-commit gate.

Moondream 2 is the cheap end: a from-scratch CPU implementation reports **12.0 tok/s on AVX2 x86 and 5.5 tok/s for the
Python/HuggingFace path** (`https://github.com/snowclipsed/moondream-zig`) — so ~12 s for a 64-token verdict, and the
"no AVX-512" constraint costs nothing here because nothing in this class uses it.

### 2.3 The judge is not neutral — published bias numbers

*MLLM-as-a-Judge* (ICML 2024 oral) finds that MLLMs are credible in **pair comparison**, but diverge significantly
from human preference in **scoring evaluation** and **batch ranking**, with egocentric, position and length biases,
plus hallucinated justifications (`https://arxiv.org/html/2402.04788v3`). Prometheus-Vision quantifies the size effect:
the 7B judge correlates 0.411 with humans where the 13B correlates 0.786 (`https://arxiv.org/html/2401.06591`) — a 7B
judge is not a slightly worse 13B judge, it is a different instrument.

Two rules follow, and they are the whole of §2:

1. **Never ask for a score.** Ask a forced-choice question with a fixed answer set ("Which of these is on screen: the
   street, the basement, a room with nothing in it?") and require the answer to be one token. Pair comparison and
   multiple choice are where these models are reliable; 1–10 scoring is where they are not.
2. **Never ask "does this look right".** Ask the rubric line as a yes/no with a named failure: "Is any text overlapping
   the character's torso? yes/no." This is our `docs/VISION_RUBRIC.md` procedure, minus the adjectives.

---

## 3. COMPOSITION METRICS BY CODE — no model, no inference

These are the checks that cost nothing and should have existed before any model was downloaded. All of them need one
thing the engine already has or can have in an afternoon: a **subject box in screen space**.

### 3.1 Where the subject box comes from

Three sources, cheapest first:

1. **The engine's own projection.** The renderer already builds each actor's world box (`cast_place_probe` prints
   `bbox x -0.45..0.45 y -0.00..2.00 z -0.26..0.34`) and `toon_vis.c` already knows the actor's screen height fraction
   (`height %.2f` in the `vis frame` line). Projecting the 8 corners and taking min/max is ~20 lines of C and **costs
   nothing** — it is arithmetic on data already in registers at draw time.
2. **An object-ID pass.** Render an 8-bit or 16-bit `id` buffer instead of (or beside) colour: `id = 1` lead, `2`
   co-star, `0` world. Everything in §3 then becomes a histogram of one buffer. The engine has no id pass today (no
   `obj_id`/`mat_id` symbol anywhere in `src/`), and adding one is a write to a second target in `shade_pixel`. This is
   the right long-term answer because it is exact, needs no model, and survives any art style.
3. **A segmentation model**, only for frames that arrive without engine data (a reference clip, a delivered MP4).
   YOLO11n-seg: **2.9 M params, 65.9 ms / frame CPU ONNX at 640×640, COCO mask mAP 32.0**
   (`https://docs.ultralytics.com/models/yolo11`). Detection-only YOLO11n is **2.6 M params at 39.5 box mAP and 56.1 ms
   CPU** (`https://docs.ultralytics.com/compare/yolo11-vs-yolov26`). **Untested here on our blocky characters** — COCO's
   person class was trained on photographs, and a flat-shaded cube-headed figure is out of distribution. Treat
   option 3 as a fallback with a calibration step, not as the default.

### 3.2 The metrics, with published thresholds where they exist

| metric | definition | threshold to gate on | source |
|---|---|---|---|
| **Safe action area** | subject box inside central 93 % × 93 % | any subject pixel outside 93 % → **FAIL** | SMPTE ST 2046-1, as applied by CBC: `https://site-cbc.radio-canada.ca/documents/impact-and-accountability/technology-norms/Technical%20specifications%20for%20Program%20Delivery%20version%206_0%20%20%20Dec%202nd_2020.pdf` (7.1.5); background: `https://www.nab.org/xert/scitech/pdfs/tv031510.pdf` |
| **Safe title area** | caption box inside central 90 % × 90 % | any glyph outside 90 % → **FAIL** | same, plus "assets outside 93 % will be rejected" at `https://helpcenter.xr.global/hc/en-us/articles/5758928813332-North-America-Broadcast-Specifications-and-Requirements` |
| **Caption bottom** | text must not reach the last 5 % of height | bottom > 95 % of height → FAIL | BBC Teletext grid: "bottom edge of line 23 must be at 95 %" `https://www.bbc.co.uk/accessibility/forproducts/guides/subtitles` |
| **Caption width** | 68 % of width (16:9 online), 37 chars (broadcast), max 2 lines | > 68 % width or > 2 lines → FAIL | BBC, same URL, §3.1/§3.3 |
| **Edge clipping** | subject box touching a frame border by ≥ 1 px, or mask covering > 2 % of any border | any border contact → warn; > 2 % → FAIL | our own three defects; no external standard exists for this, and that is why it shipped |
| **Headroom** | (subject top − frame top) / frame height, and eye line vs the upper third | eyes outside 25–40 % from top → warn; subject top in top 3 % and not an intentional close-up → FAIL | eye line at one third: `https://en.wikipedia.org/wiki/Headroom_(photographic_framing)`; "chopping the top is acceptable in a close-up as long as eyes stay on the upper line": `https://www.cined.com/the-art-of-imbalance-exploring-the-impact-of-headroom-in-storytelling/` |
| **Lead room** | for a profile shot: gap in front of the nose ÷ gap behind the head | front gap < back gap → warn (subject appears to face the wall) | same headroom/lead-room sources; the term is defined at `https://en.wikipedia.org/wiki/Headroom_(photographic_framing)` as "nose room / looking room" |
| **Rule-of-thirds distance** | normalised distance from subject centroid to nearest thirds intersection | score = cos(2·d·π/2) with d normalised by w/3, h/3; a centroid within **0.025** of frame centre counts as central composition, not RoT | the distance formulas: `https://pmc.ncbi.nlm.nih.gov/articles/PMC12473481/` (eq. 10–12); the 0.025 threshold is the published operational cut in `https://pmc.ncbi.nlm.nih.gov/articles/PMC9249203/` |

### 3.3 Measured on frame 0, by code, today **[measured here]**

Caption box from yellow-pixel segmentation (`R>200, G>140, B<90`, lower 40 % of the frame only), subject box from
colour palette, both on `/tmp/frame0.png`:

```
text px 14365   bbox x 45..490 (8.3%..90.7%)   y 765..852 (79.7%..88.8%)
text width frac 0.826   height frac 0.092
distinct colours in text band: 1635
cap bbox y 214..771  x 1..317 (0.2%..58.7%)      headroom 22.3%
```

Three verdicts fall out, all of them correct:

- **caption across chest**: 1,635 distinct colours in the text band. A caption over clean sky or a clean flat ground
  has tens; over a face and torso it has thousands. Cheap, threshold-able at ~300, no model.
- **caption too wide**: 82.6 % of width against the BBC's 68 % for 16:9 online. FAIL.
- **subject at edge**: cap box starts at x = 1 px (0.2 %). FAIL against "any border contact".

**And one warning about doing this with colour.** A palette-matching border test said the *right* border was 75.7 %
"subject" on this frame, because the background building's windows matched the palette. Colour heuristics on flat art
are seductive and wrong; use the projected box (3.1.1) or the id pass (3.1.2). The numbers above that are trustworthy
are the ones that come from an object we drew and know the position of, not from pixels we guessed at.

---

## 4. SHOT / CUT DETECTION, and verifying a cut lands on a spoken word

### 4.1 Detection

| tool | method | published accuracy | cost | URL |
|---|---|---|---|---|
| **PySceneDetect** `ContentDetector` | HSV frame-to-frame difference vs `threshold` (default **27.0** on a 0–255 scale, lower = more sensitive); `min_scene_len` **15 frames** in Python, **0.6 s** on the CLI | no F1 published; it is a threshold detector, so it is exact on hard cuts between dissimilar shots and blind to cuts between similar ones | **8 ms/frame at 540×960, measured** | `https://www.scenedetect.com/docs/head/api/detectors.html` |
| **TransNetV2** | 3D-CNN on 48-frame windows, trained on ClipShots | F1 **77.9** ClipShots / **96.2** BBC Planet Earth / **93.9** RAI | heavier: ~10× PySceneDetect on CPU (no CPU number published) | `https://github.com/soCzech/TransNetV2` |

**[measured here]** `scenedetect -i /tmp/c.mp4 detect-content -t 27 list-scenes` on 120 rendered frames (4 s,
three 40-frame shots): **3 scenes found, cuts at frames 41 and 81 (1.333 s and 2.667 s) — exactly the shot table's
40-frame cuts**, 1.20 s wall including startup. That is ~8 ms/frame, so a 60 s film (1,792 frames) costs **≈ 15 s**.

TransNetV2 exists for the case PySceneDetect fails: a cut between two shots of the same room with the same lighting.
Our films cut every 1.3–1.8 s between different setups, so the threshold detector is sufficient and the neural one is
a later upgrade, not a first install.

### 4.2 Cut-on-word: the check that needs only arithmetic

We already have word timings (the film emits them; if a film does not, WhisperX derives them). The published accuracy
of those timings sets the tolerance — you cannot gate tighter than your instrument:

- WhisperX word segmentation, forced-aligned with wav2vec2, is evaluated with a **200 ms collar** and reaches 93.2 %
  precision on Switchboard / 84.1 % on AMI (`https://arxiv.org/html/2303.00747v2`).
- On TIMIT, MFA puts **89.4 %** of word boundaries within **50 ms** and 97.4 % within 100 ms; WhisperX puts 82.4 %
  within 50 ms (`https://arxiv.org/html/2406.19363v1`).

So: **a cut within ±2 frames of a word onset at 30 fps (±66.7 ms) is "on the word"**; ±1 frame (±33 ms) is inside the
measurement error of the timings themselves and will produce false failures. The rule:

```
for each detected cut at time t_c:
    w = the word whose onset is nearest t_c
    pass if |t_c - w.start| <= 0.067 s   (2 frames @ 30 fps)
    also report: was the cut on a stressed syllable?  (optional, needs phoneme timings)
```

Published tolerances for cut-on-word as a *craft* rule do not exist in any standard I could find; the number above is
derived from the timing instrument, which is the only defensible basis. What does exist is the subtitle-delivery
version of the same requirement — "zero tolerance for overlapping graphics or sync drift", 12–15 characters per second
(`https://captionshero.com/guides/sdh-guidelines`) — so the direction of the tolerance (tight) is industry-standard
even where the millisecond figure is not.

---

## 5. AUDIO QA — EBU R128, true peak, silence

### 5.1 The numbers that matter

| measure | value | tolerance | source |
|---|---|---|---|
| Programme loudness (broadcast) | **−23.0 LUFS** | **±1.0 LU** where the target is not practically attainable; **±0.2 LU** permitted in QC workflows for measurement error | EBU R 128-2023, `https://tech.ebu.ch/docs/r/r128.pdf` |
| Maximum true peak | **−1 dBTP** | ±0.3 dB for signals limited to 20 kHz | same, clause (m) |
| Loudness range | no target, reported | LRA uses a −20 LU relative gate | EBU Tech 3342, referenced in R 128 |
| Gating (integrated) | 400 ms blocks, **75 % overlap**, absolute gate **−70 LUFS**, relative gate **−10 LU** below the absolute-gated level | exact algorithm | EBU Tech 3341 §3 `https://tech.ebu.ch/files/live/sites/tech/files/shared/tech/tech3341v4_0.pdf`; ITU-R BS.1770-4 `https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.1770-4-201510-S!!MSW-E.docx` |

**Our house target is not −23.** `docs/AUDIO_LOUDNESS.md` measured the reference set at −10.6 to −16.7 LUFS (median
≈ −14) and set the target to `loudnorm=I=-13:TP=-1.0:LRA=2` for streaming. The broadcast numbers above are the
*measurement* standard; the *gate* should be **−13.0 LUFS ± 0.5 LU, TPK ≤ −1.0 dBTP, LRA ≤ 3 LU**.

### 5.2 The exact command lines

Measure (this is the gate; nothing is written, and it is fast):

```sh
ffmpeg -nostats -hide_banner -i film.wav -filter_complex ebur128=peak=true -f null - 2>&1 | tail -20
```

`ebur128` prints `I:` (integrated LUFS), `LRA:`, and `TPK:`/`FTPK:` true peak per frame when `peak=true`; target
default is −23 LUFS and true peak is measured on an over-sampled signal
(`https://ayosec.github.io/ffmpeg-filters-docs/8.0/Filters/Multimedia/ebur128.html`).

Normalise in two passes (measure, then apply with the measured values):

```sh
ffmpeg -i in.wav -af loudnorm=I=-13:TP=-1:LRA=2:print_format=summary -f null -
ffmpeg -i in.wav -af loudnorm=I=-13:TP=-1:LRA=2:measured_I=-16.3:measured_TP=-1.4:measured_LRA=3.8:measured_thresh=-26.9 \
       -ar 48000 out.wav
```

`loudnorm` defaults are −24 LUFS / −2 dBTP / LRA 7 — i.e. **if you omit the parameters you silently master to the wrong
target** (`https://ayosec.github.io/ffmpeg-filters-docs/9.0/Filters/Audio/loudnorm.html`).

Silence (for the "digital silence between lines" grammar in `docs/AUDIO_RULES.md`):

```sh
ffmpeg -hide_banner -i film.wav -af silencedetect=noise=-50dB:d=0.30 -f null - 2>&1 | grep silence_
```

`noise` defaults to −60 dB and `duration` to 2 s, so **both must be given or the default will hide a 0.3 s gap**
(`https://ffmpeg.org/ffmpeg-filters.html` §8.107).

### 5.3 Measured on our own audio, and the failure mode the gate must have **[measured here]**

```
$ ffmpeg -i toon_cues.wav -filter_complex ebur128=peak=true -f null -
  I: -70.0 LUFS   LRA: 0.0 LU   TPK: -inf dBFS
$ ffmpeg -i toon_cues.wav -af volumedetect -f null -
  n_samples: 4523618  mean_volume: -91.0 dB  max_volume: -91.0 dB
```

47.12 s of PCM at −91 dB: **the track is digital silence.** An "is loudness within ±0.5 LU of −13" gate would report
`−70.0` and fail with a number that reads like a mastering problem rather than a missing track, so the gate needs two
distinct verdicts: **EMPTY** (integrated ≤ −60 LUFS or max_volume ≤ −80 dB) versus **OFF-TARGET** (outside ±0.5 LU).

Cost: the `ebur128` pass over 47 s of 48 kHz stereo took **0.15 s wall (299× realtime)**. Audio QA on a whole film is
free; there is no excuse for it being a manual step.

---

## 6. THE RANKED PLAN — five checks, cheapest first

Each line: **what it catches · tool · install · cost · pass/fail**. Costs are for a 60 s film (1,792 frames, 41 shots)
on 4 cores / ~1 effective, with rendering itself at 176 ms/frame **[measured here]**.

**1. Caption box vs subject box overlap — <0.1 ms/shot, arithmetic — catches "caption across a chest".**
Engine-side C: the caption's layout rect is already known to `toon_titles`, the subject rect comes from the projected
actor box (§3.1.1). FAIL if `intersect(caption, torso)` covers > 5 % of the caption's area, or if the caption band
contains > 300 distinct colours (a proxy that needs no boxes at all — measured 1,635 on the defective frame).
Install: nothing. Runtime: a few dozen float compares per shot, unmeasurable against a 176 ms render.

**2. Edge-clip and headroom from the projected subject box — <0.1 ms/shot, arithmetic — catches "subject at the frame edge".**
FAIL if the subject box touches any border by ≥ 1 px while the shot is not flagged as a deliberate close-up; WARN if
the eye line leaves 25–40 % from the top. Measured on frame 0: cap box at x = 1 px, headroom 22.3 % → correct FAIL/WARN
pair. Install: nothing. Needs the 20-line corner projection.

**3. Cut-on-word verification — 15 s/film — catches cuts that land off the word (pacing).**
`pip install scenedetect[opencv]` (or `pip install scenedetect opencv-python-headless` on a box without libGL — that
is what this box needed). `scenedetect -i film.mp4 detect-content -t 27 list-scenes` gave **8 ms/frame and found our
three shots exactly**; then compare each cut to the nearest word onset, tolerance **±2 frames @ 30 fps (±66.7 ms)**.
FAIL if > 10 % of cuts are outside tolerance.

**4. Empty/wall frame gate on every captioned shot — 4 ms/frame — catches "an empty room under THE BASEMENT".**
`tools/qa_gate.py` already computes `flat` (largest single-colour fraction) and `edges` (strong-edge fraction) and
returns `ok / WALL / EMPTY`. Run it on 3 frames per captioned shot (first/middle/last): **~12 ms/shot**. FAIL if the
verdict is EMPTY or WALL while the shot carries a caption, and fail *loudly*: a caption over an empty frame is not a
composition problem, it is a missing set.
Install: nothing (`numpy` only).

**5. Referent-present, forced choice, one VLM call per shot — ~40 s/frame — catches the semantic mismatch nothing else
sees.**
Qwen2.5-VL-3B-Instruct (Q6_K GGUF) through `llama-mtmd`:
`./llama-mtmd-cli -m Qwen2.5-VL-3B-Instruct-q6_k_l.gguf --mmproj mmproj-qwen2.5-vl-f16.gguf -c 4096 -n 32 -p "<rubric>"`.
Ask **"which of these is on screen: (A) a street with a person, (B) a basement room, (C) an empty room"**, one letter
out, using the film's own location list as the answer set. Cost from the published CPU run: 744-token prefill at
20.4 tok/s + 32 tokens at 9.8 tok/s ≈ **40 s/frame**; 41 keyframes ≈ **27 min**. FAIL if the answer contradicts the
shot's declared location, or if the model answers anything outside the fixed set (that is the hallucination case, and
it should fail rather than pass).
Install: `pip install llama-cpp-python` or build llama.cpp with `-DLLAMA_BUILD_MTMD=ON`; ~2 GB of weights.

### What I would not build

- **A CLIP similarity gate.** Measured: true line 16/24, below the "empty room" decoy (§1.4). It will not survive its
  own negative control.
- **A scalar quality score from a VLM.** Published: scoring is where MLLM judges diverge from humans and 7B judges
  correlate at 0.411 (`https://arxiv.org/html/2401.06591`). Forced choice only.
- **A segmentation model as the primary subject source.** 56–66 ms/frame for a COCO model whose person class has never
  seen a cube-headed character, when the engine can project the box for free.

### The negative controls this plan must ship with

Each check above is worthless until it has been shown to fail. Frame 0 of `film2` is the fixture for checks 1 and 2
(caption at 82.6 % width over 1,635 colours; cap box at x = 1 px). `toon_cues.wav` is the fixture for the audio gate
(−70.0 LUFS, −91 dB). A correctly framed close-up from shot 3 is the pass case. This is the same rule as
`docs/DEFECTS.md`: **a gate that passes with and without the fix is not a gate.**

---

## 7. Sources, in one place

Models and metrics: CLIP `https://arxiv.org/abs/2103.00020` · CLIPScore `https://arxiv.org/html/2104.08718v1` ·
Winoground `https://arxiv.org/html/2204.03162` · SigLIP 2 `https://huggingface.co/papers/2502.14786` · BLIP-2
`https://arxiv.org/abs/2301.12597` · ImageBind
`https://openaccess.thecvf.com/content/CVPR2023/papers/Girdhar_ImageBind_One_Embedding_Space_To_Bind_Them_All_CVPR_2023_paper.pdf` ·
Qwen2.5-VL `https://arxiv.org/html/2502.13923` · InternVL 2.5 `https://arxiv.org/pdf/2412.05271` · LLaVA-OneVision
`https://arxiv.org/html/2408.03326v3` · Moondream `https://huggingface.co/vikhyatk/moondream2` · Florence-2
`https://huggingface.co/microsoft/Florence-2-large` · Prometheus-Vision `https://arxiv.org/html/2401.06591` ·
MLLM-as-a-Judge `https://arxiv.org/html/2402.04788v3` · YOLO11 `https://docs.ultralytics.com/models/yolo11`.

Craft and delivery standards: SMPTE ST 2046-1 via
`https://site-cbc.radio-canada.ca/documents/impact-and-accountability/technology-norms/Technical%20specifications%20for%20Program%20Delivery%20version%206_0%20%20%20Dec%202nd_2020.pdf` ·
headroom `https://en.wikipedia.org/wiki/Headroom_(photographic_framing)` · rule-of-thirds distance
`https://pmc.ncbi.nlm.nih.gov/articles/PMC12473481/` · BBC subtitles `https://www.bbc.co.uk/accessibility/forproducts/guides/subtitles` ·
EBU R 128 `https://tech.ebu.ch/docs/r/r128.pdf` · EBU Tech 3341
`https://tech.ebu.ch/files/live/sites/tech/files/shared/tech/tech3341v4_0.pdf` · ITU-R BS.1770-4
`https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.1770-4-201510-S!!MSW-E.docx`.

Tooling: PySceneDetect `https://www.scenedetect.com/docs/head/api/detectors.html` · TransNetV2
`https://github.com/soCzech/TransNetV2` · WhisperX `https://arxiv.org/html/2303.00747v2` · MFA vs WhisperX alignment
`https://arxiv.org/html/2406.19363v1` · ffmpeg `ebur128` `https://ayosec.github.io/ffmpeg-filters-docs/8.0/Filters/Multimedia/ebur128.html` ·
`loudnorm` `https://ayosec.github.io/ffmpeg-filters-docs/9.0/Filters/Audio/loudnorm.html` · `silencedetect`
`https://ffmpeg.org/ffmpeg-filters.html`.
