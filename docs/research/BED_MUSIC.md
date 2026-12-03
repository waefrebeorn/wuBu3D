# BED_MUSIC — a procedural tension bed for narration shorts

**Scope.** How to synthesise, in C or numpy, a 40-second music bed that sits under
narration in a short-form horror/story video: six layers, all generated from
oscillators and noise, no samples. The reference implementation is
`tools/bed_synth.c` (plain C11, no dependencies); every level and timing in §6.1
is measured from a render of it, not estimated.

**What we are replacing.** Our measured lane has no true silence: it carries a
sustained drone plus a one-pole noise floor from first frame to last. The
measurement in `docs/research/AUDIO_FINGERPRINTS.md` §6 puts that bed at
**−10.2 to −14.2 dB RMS under dialogue with no measurable pulse**. Published
mixing practice puts a bed **12–18 dB** below dialogue
([Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/)),
so our current bed is at the loud end and, more importantly, it never changes.
A bed that never changes is heard as a drone. The fix is not a better drone; it
is layers that enter and leave.

---

## 1. What the beds actually are

### 1.1 The ingredients

Practitioner guides for horror and thriller cues converge on the same short list.
A tension cue is built from a **low drone foundation**, a **dissonant mid layer**,
a **riser**, and an **impact**, all in one key so the pieces can be stacked and
thinned without the harmony turning to mud
([Duende Sounds](https://duendesounds.com/tension-horror-music-editors/)).
The same page names the essential move: *"Pulling everything back to one low
pulse is often scarier than a wall of sound."*

| Ingredient | Musical content | Job in the mix | Source |
|---|---|---|---|
| Drone | Sustained low tone or noise that never resolves; low strings, woodwinds or synths stacked at the bottom | Fills the floor; defines "something is wrong" before anything happens | [Duende](https://duendesounds.com/tension-horror-music-editors/), [AI Scary Voice](https://aiscaryvoice.com/guides/horror-sound-design) |
| Dissonant mid layer | A second texture a semitone or a tritone away from the drone | Keeps the ear from settling; "sounds wrong" without the viewer knowing why | [Duende](https://duendesounds.com/tension-horror-music-editors/) |
| Pulse / heartbeat | A repeated low thump, often a kick with the low end softened (the SOS cue's "heartbeat" kick is at 80 bpm) | Puts a body in the room; gives the edit a clock | [Sound On Sound](https://www.soundonsound.com/techniques/sos-artists-writing-cinematic-sci-fi-cue) |
| Ostinato | A short repeating figure, usually strings, usually minor | Forward motion without melody | [Movie Music UK on Herrmann's *Psycho*](https://moviemusicuk.us/2017/08/07/psycho-bernard-herrmann/) |
| Riser / reverse swell | Noise or a reversed decay whose level and brightness climb | Announces that something is coming | [Duende](https://duendesounds.com/tension-horror-music-editors/), [Vocal Cut](https://vocalcut.com/learn/how-to-make-a-riser-or-whoosh-effect) |
| Metallic tick | A short inharmonic click, clock-like, 1–4 kHz | Time passing; the thing in the walls | [TV Tropes: Tick Tock Terror](https://tvtropes.org/pmwiki/pmwiki.php/Main/TickTockTerror) (trope, not research) |
| Impact / stinger | One loud hit on the cut | Releases the tension the riser built | [Duende](https://duendesounds.com/tension-horror-music-editors/), [AI Scary Voice](https://aiscaryvoice.com/guides/horror-sound-design) |

Two cautions on the table. The heartbeat and the ticking clock are **conventions**,
documented as tropes, not as measured audience effects
([heartbeat](https://tvtropes.org/pmwiki/pmwiki.php/Main/HeartbeatSoundtrack),
[clock](https://tvtropes.org/pmwiki/pmwiki.php/Main/TickTockTerror)). And the
"ostinato" row is a claim about a specific score, not a general law: Herrmann's
*Psycho* is a string orchestra playing driving ostinati because the budget allowed
only strings ([Cleveland Orchestra](https://www.clevelandorchestra.com/posts/the-thrilling-scores-of-bernard-herrmann)).
It is evidence that the technique exists and works, not that every bed needs it.

### 1.2 What makes the sound

The short-form beds are synth beds, not orchestral recordings. The cinematic-synth
cue recipe is explicit: "classic analogue synth sounds ... providing pulse-like
bass elements that help define the rhythm, evolving pads for texture and harmony",
plus drones and risers from a sample library, arranged at about **80 bpm**
([Sound On Sound](https://www.soundonsound.com/techniques/sos-artists-writing-cinematic-sci-fi-cue)).
That cue is built in three sections — an intro that builds, a middle section with
**no rhythmic pulse** to release tension, then the pulse restored and intensified
to a final hit. That structure is the model for §5.

The drone itself is usually a **detuned oscillator stack** rather than a single
sine. The Roland Super Saw is the canonical example: seven sawtooth waves with
asymmetric detune offsets (measured at roughly −34, −78, −89, 0, +34, +70, +72
cents), giving 21 simultaneous beat rates that never repeat on a short timescale
([Tonalux](https://tonalux.org/blog/jp-8000-supersaw-oscillator-physics-detune-beating)).
Two detuned oscillators beat at the **difference frequency** — 440 Hz and 441 Hz
give a 1 Hz amplitude modulation ([same source](https://tonalux.org/blog/jp-8000-supersaw-oscillator-physics-detune-beating)).
That is the whole trick behind a "living" drone: not chorus, just arithmetic.

### 1.3 What the short-form format does with it

The format guidance for scary-story shorts is consistent: 60–90 seconds is the
sweet spot, the hook lands in the first 1–3 seconds, and the scare is preceded by
**a half-second of silence** — "pull out ALL audio for half a second"
([GhostShorts](https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026)).
The same guide puts the ambient bed at **15–20% volume** under the voiceover and
says never to use a trending song, because it "completely kills the mood".
Twenty percent amplitude is −14 dB, which lands inside the 12–18 dB range from
mixing practice — two independent sources agreeing on the same number from
different directions.

There is no published spectral analysis of Roblox story shorts specifically. The
Roblox story-video format is documented as a production recipe (narrated,
vertical, blocky visuals) rather than as an audio style
([oVideo](https://ovideo.io/resources/roblox-horror-story-video)), and Roblox's
own Creator Store files suspense cues under a "Suspenseful" tag without
publishing their content. Treat "Roblox bed" as shorthand for the same
TikTok/Shorts horror-bed convention, not as a separately measured genre. The
recipes below are for that convention.

### 1.4 Why ours sounds like a drone

Three reasons, all fixable:

1. **No entry or exit.** Every layer runs the whole time. A constant spectrum is
   the definition of a drone; the ear stops tracking it after ~10 s.
2. **No pulse.** The measurement found no measurable beat in either reference
   (`AUDIO_FINGERPRINTS.md` §6). A bed with no rhythmic information cannot tell
   the viewer that time is passing.
3. **Too loud.** −10 to −14 dB under dialogue is 2–4 dB above the top of the
   published range, which forces the mixer to compensate with EQ rather than
   arrangement.

---

## 2. Levels and ducking

### 2.1 Delivery loudness

| Target | Value | Standard |
|---|---|---|
| European broadcast | −23 LUFS integrated | [EBU R 128 / Tech 3343](https://tech.ebu.ch/docs/tech/tech3343.pdf) |
| US broadcast | −24 LKFS integrated | ATSC A/85 ([Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/)) |
| TikTok / Reels / Shorts | ≈ −14 LUFS integrated, true peak ≤ −1 dBTP | [CutScore](https://cutscore.io/blog/lufs-for-tiktok) |

Platforms normalise playback, so a hotter upload is turned down and only loses
headroom ([CutScore](https://cutscore.io/blog/lufs-for-tiktok)). The −23 LUFS
broadcast figure is not our delivery spec; it matters only because most published
"music under dialogue" numbers come from broadcast drama, where the dynamic range
is wider than a phone feed.

### 2.2 Bed level under voice

| Situation | Music relative to voice | Source |
|---|---|---|
| Words matter (documentary, explainer) | 12–18 dB below | [Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/) |
| Calm narration | 18–22 dB below | [Asendify](https://www.asendify.co/blog/how-loud-should-the-music-bed-be-under-a-voiceover/) |
| Documentary, sparse narration | 15–20 dB below, rising in gaps | [Asendify](https://www.asendify.co/blog/how-loud-should-the-music-bed-be-under-a-voiceover/) |
| Horror-story short, ambient bed | 15–20% of voice amplitude (≈ −14 to −16 dB) | [GhostShorts](https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026) |
| **Our spec** | **−12 dB during speech, −6 dB in gaps** | mid-range of the above |

Take −12 dB as the working number for this format: it is inside every published
range, and the low-frequency-heavy material in §6 measures 55% of its power below
120 Hz, so it does not compete with the 1–4 kHz band that carries consonants
([Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/)).

A caveat that matters more than the exact number: **dense music masks more than
sparse music at the same level** ([Asendify](https://www.asendify.co/blog/how-loud-should-the-music-bed-be-under-a-voiceover/)),
and phone speakers reproduce almost none of the sub band, so the phone check is
the real test ([Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/)).

### 2.3 Ducking: depth, attack, release

Two published starting points disagree slightly, which is useful — it shows the
range that works:

| Parameter | Tunary | Infinite Creation | Our spec |
|---|---|---|---|
| Depth | 3–6 dB | 6–10 dB | **4.5 dB** |
| Attack | 20–50 ms | 1–10 ms | **25 ms** |
| Release | 300–600 ms | 200–400 ms | **450 ms** |
| Ratio (if compressor) | — | 4:1–8:1 | n/a (envelope written directly) |
| Sidechain filter | high-pass the dialogue copy | — | **120 Hz HPF** |

Sources: [Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/),
[Infinite Creation](https://infinitecreation.io/tutorial-ducking-music). Tunary's
warning is the design rule: *"Fast release makes the music pump up between every
word, which is far more distracting than the masking you were fixing."*

The measured evidence for that warning is better than the advice. Infinite
Creation ran a steady −18 dBFS tone through FFmpeg's sidechain compressor with
speech-like bursts (four 300 ms words, 100 ms gaps) and read the gain every
millisecond:

| Release | Music during a word | Music in a 100 ms gap | Back within 1 dB after speech |
|---|---|---|---|
| 50 ms | −9.7 dB | 0.0 dB | 32 ms |
| 250 ms | −10.5 dB | −5.4 dB | 190 ms |
| **500 ms** | **−10.6 dB** | **−8.1 dB** | **391 ms** |
| 1000 ms | −10.8 dB | −9.5 dB | 797 ms |

([Infinite Creation](https://infinitecreation.io/tutorial-ducking-music))

Read the 250 ms row: the music rises by more than 5 dB in every 100 ms inter-word gap. That
is the pump. At 500 ms it moves 2.5 dB — inaudible under speech — and still
recovers fully within a 1 s pause. 500 ms is the right order, and our 450 ms is
inside it.

The attack matters less but is not free: 10 ms into the first word the bed was
10.7 dB down with a 1 ms attack, 8.4 dB with 20 ms, and only 6.6 dB with 50 ms,
so a slow attack lets the first syllable land on a bed still near full level
([same](https://infinitecreation.io/tutorial-ducking-music)). Use 20–30 ms and
10 ms of lookahead rather than a 1 ms slam, which is audible as a click on
sibilance.

### 2.4 The EQ pocket

A broad, shallow dip in the bed at **2 kHz, about −3 dB, wide Q** gives the
consonants room without sounding like a hole. More than 5 dB of cut means the
arrangement is wrong, not the EQ
([Tunary](https://tunaryinstruments.com/guides/mixing-music-under-dialogue/)).
Our bed has almost nothing sustained in that band by design (§6), so the pocket
is a safety net for the tick layer rather than a fix.

### 2.5 Our numbers

Set the fader so the **ducked** bed sits **12 dB under the voice during speech**.
With a 4.5 dB duck that means the bed is **7.5 dB under the voice in the gaps** —
the 3–6 dB lift the guides ask for in pauses
([Asendify](https://www.asendify.co/blog/how-loud-should-the-music-bed-be-under-a-voiceover/)).

In generator terms: voice bus at **−21 dBFS RMS** (≈ −16 LUFS for speech), bed
generator output at −21.5 dBFS (§6), so a bus fader of **−7 dB** puts the unducked
bed at −28.5 dBFS (7.5 dB under) and the duck takes it to −33 dBFS (12 dB under)
for the duration of each line. No separate gap automation is needed; the duck's
release *is* the gap lift.

---

## 3. Psychoacoustics of tension

### 3.1 Low frequency: what is actually audible

Human hearing spans roughly 20 Hz–20 kHz, and is **most sensitive between 2 and
5 kHz**, because of the ear canal and ossicle transfer function
([Equal-loudness contour / ISO 226](https://en.wikipedia.org/wiki/Equal-loudness_contour)).
Below a few hundred hertz, sensitivity falls steeply: a 40 Hz tone needs far more
sound pressure than a 1 kHz tone to be judged equally loud, and measured
equal-loudness contours over 10–250 Hz confirm the slope steepens as frequency
drops ([PubMed 29289096](https://pubmed.ncbi.nlm.nih.gov/29289096/)).

Two practical consequences:

- **Energy below ~50 Hz is felt more than heard**, and phone speakers reproduce
  almost none of it. Put the *audible* movement in the low mids — slow swells and
  a texture on top — rather than relying on sub
  ([AI Scary Voice](https://aiscaryvoice.com/guides/horror-sound-design)).
- **Loudness meters under-read this material.** A bed that is 54% below 120 Hz
  will measure quieter in LUFS than its RMS suggests, because K-weighting
  de-emphasises the bottom. Judge it by the phone check, not the meter alone.

### 3.2 Infrasound: the claim and the evidence

The claim is that content below 20 Hz — the "fear frequency" around 18.9 Hz —
causes anxiety, dread, even apparitions. The evidence is real but much narrower
than the claim.

**What is supported:**

- In 2003, 750 people at a London concert heard music with a 17.5 Hz tone from a
  7 m pipe, in some pieces and not others, without being told which. **22%**
  reported unusual effects during the laced pieces: sorrow, chills, unease,
  revulsion, fear. They could not consciously detect the tone
  ([IFLScience](https://www.iflscience.com/the-infrasonic-17-hz-tone-experiment-induced-revulsion-and-fear-in-participants-77093),
  [Gizmodo](https://gizmodo.com/some-ghosts-may-be-sound-waves-just-below-human-heari-1737065693)).
- In 2026, 36 participants listened to music with hidden subwoofers playing
  **18 Hz** in half the sessions. Exposed participants had **higher salivary
  cortisol**, reported more irritability, and rated the music sadder, and could
  not reliably say when the tone was on
  ([EurekAlert](https://www.eurekalert.org/news-releases/1124671),
  [paper](https://pmc.ncbi.nlm.nih.gov/articles/PMC13158192/)). The authors
  themselves flag the small sample and single frequency.

**What is not supported:**

- That infrasound is a reliable scare tool at normal playback levels. Perception
  of infrasound requires **high sound pressure**
  ([Wikipedia: Infrasound](https://en.wikipedia.org/wiki/Infrasound)); at the
  levels a phone can produce, it is not there at all.
- The "brown note" and the more lurid claims about structural damage. Those
  stories trace to 1960s–70s press and have not held up
  ([Gizmodo](https://gizmodo.com/some-ghosts-may-be-sound-waves-just-below-human-heari-1737065693)).
- Much of the haunting literature: the Psi Encyclopedia's review finds poor
  acoustic measurement, incomplete reporting and exaggerated public claims
  ([Psi Encyclopedia](https://psi-encyclopedia.spr.ac.uk/articles/infrasound/)).
- The often-repeated claim that *Irréversible* uses a 28 Hz drone "to cause
  nausea" is a press claim, not a measurement
  ([Sinister Film Fest](https://sinisterfilmfest.com/2025/07/28/sculpting-silence-advanced-sound-design-techniques-in-horror-cinema/)).
  Do not put it in a design doc as fact.

**Design conclusion:** do not spend the sub layer on 18 Hz. Spend it on 35–90 Hz,
where the content is actually audible on earbuds and laptop speakers, and let the
*arrangement* do the fear. If we want the physiological effect, the honest lever
is **level and suddenness**, not a magic frequency.

### 3.3 Roughness, dissonance and register

Dissonance is not a mood; it is a physical beating. When two components are
closer than the **critical bandwidth** — about 10–20% of the centre frequency —
their amplitude fluctuations are heard as roughness rather than as two pitches
([PMC4829599](https://pmc.ncbi.nlm.nih.gov/articles/PMC4829599/)).

Register makes this worse at the bottom. In a study of tetrads across seven
registers from 30 to 2600 Hz, **low registers reduced consonance ratings**, and
the effect was predicted by roughness, with a separate high-frequency penalty
from sharpness ([Eerola & Lahdelma, 2022](https://pmc.ncbi.nlm.nih.gov/articles/PMC9166839/)).
That is the psychoacoustic licence for putting the minor second **low**: at 82 Hz
the critical band is roughly 8–17 Hz wide, so E2 (82.41) against F2 (87.31) — a
**4.9 Hz** difference — sits well inside it and beats audibly.

The same mechanism explains why scream-like sounds are disturbing: they modulate
at **30–150 times per second**, against 4–5 for normal speech, and land in the
roughness range; dissonant intervals and alarms fall in the same band and raise
amygdala activity ([Arnal et al., *Current Biology* 2015](https://www.sciencedirect.com/science/article/pii/S096098221500737X)).
We are not making screams, but a detuned stack at 0.3–5 Hz beat rates is the
slow, musical end of the same continuum.

### 3.4 Slow pulse and rhythmic disruption

A pulse at 60–80 bpm is the tempo of a resting-to-alert heart, and the cinematic
cue recipe uses a kick "heartbeat" pattern at 80 bpm under a pulse bass
([Sound On Sound](https://www.soundonsound.com/techniques/sos-artists-writing-cinematic-sci-fi-cue)).
The stronger effect is not the pulse itself but its **interruption**: build a
steady pattern — footsteps, dripping, breathing — then break it, and the break
triggers a fight-or-flight response precisely because the rhythm had become
"safe" ([Sinister Film Fest](https://sinisterfilmfest.com/2025/07/28/sculpting-silence-advanced-sound-design-techniques-in-horror-cinema/)).
That is why §5 stops the pulse before the reveal rather than fading it.

Rising intensity has a separate, well-replicated effect: **auditory looming**.
Sounds that approach — rising level, rising brightness — are perceived as nearer
and more urgent than receding ones, and the bias appears at early perceptual
stages ([PMC7612677](https://pmc.ncbi.nlm.nih.gov/articles/PMC7612677/)). A riser
is a looming sound by construction.

### 3.5 The endless rise

A Shepard tone is a stack of sine waves an octave apart with a bell-shaped
spectral envelope; as the stack glides up, the top octave fades out and a new one
fades in at the bottom, so the pitch seems to rise forever without leaving the
register ([Wikipedia: Shepard tone](https://en.wikipedia.org/wiki/Shepard_tone)).
It is a favourite of film composers — *Dunkirk* is the standard example — and is
built from four octaves of sine with gain automation on the outer voices
([Attack Magazine](https://www.attackmagazine.com/technique/tutorials/how-to-make-an-endless-riser/)).
Use it for a riser that must not resolve; use a plain noise sweep when the riser
is supposed to land on a hit.

### 3.6 What not to claim

- "Infrasound makes people scared" — only at high SPL, with small effects and
  weak identification ([§3.2](#32-infrasound-the-claim-and-the-evidence)).
- "Minor keys are inherently sad" — not needed and not well supported as a
  universal; the usable claim is about **roughness in low registers**, which is
  measurable ([PMC9166839](https://pmc.ncbi.nlm.nih.gov/articles/PMC9166839/)).
- "60 bpm synchronises heartbeats" — no source here supports entrainment at that
  precision; the defensible claim is convention and tempo/arousal association.

---

## 4. Synthesis recipes in code

All snippets are C11 and match `tools/bed_synth.c`, which compiles and runs as
written. Sample rate 48 kHz throughout. The same code translates to numpy
line-for-line (replace the per-sample loops with vectorised phase arrays).

### 4.1 Shared primitives

**One-pole low-pass.** The coefficient for a cutoff `fc` is
`a = 1 - exp(-2*pi*fc/SR)`; the update is `z += a*(x - z)`
([EarLevel](https://www.earlevel.com/main/2012/12/15/a-one-pole-filter/)).
At 620 Hz and 48 kHz, `a = 0.0810`.

```c
static double lp1_coef(double fc) { return 1.0 - exp(-2.0*M_PI*fc/SR); }
/* per sample */ z += a * (x - z);
```

**Band-limited saw (polyBLEP).** A naive saw at 82 Hz aliases badly once you add
harmonics; polyBLEP removes the discontinuity in one line and costs nothing.

```c
static double polyblep(double t, double dt) {
    if (t < dt)      { t /= dt; return t + t - t*t - 1.0; }
    if (t > 1.0-dt)  { t = (t-1.0)/dt; return t*t + t + t + 1.0; }
    return 0.0;
}
static double saw(double *ph, double f) {
    double dt = f/SR;
    *ph += dt; if (*ph >= 1.0) *ph -= 1.0;
    return 2.0 * *ph - 1.0 - polyblep(*ph, dt);
}
```

**Pink noise.** Paul Kellet's economy filter gives −3 dB/oct to within about
±0.05 dB from 10 Hz to 20 kHz; it is seven one-poles and a sum. Pink noise is
1/f power ([Wikipedia: Pink noise](https://en.wikipedia.org/wiki/Pink_noise)),
which is what room tone sounds like; brown noise (−6 dB/oct) is too dark for air
and is what you get by low-passing white at ~20 Hz
([Nord Modular book, ch. 4](https://cim.mcgill.ca/~clark/nordmodularbook/nm_noise.html)).

```c
typedef struct { double b0,b1,b2,b3,b4,b5,b6; } Pink;
static double pink(Pink *p, double x) {
    p->b0 = 0.99886*p->b0 + x*0.0555179;
    p->b1 = 0.99332*p->b1 + x*0.0750759;
    p->b2 = 0.96900*p->b2 + x*0.1538520;
    p->b3 = 0.86650*p->b3 + x*0.3104856;
    p->b4 = 0.55000*p->b4 + x*0.5329522;
    p->b5 = -0.7616*p->b5 - x*0.0168980;
    double o = p->b0+p->b1+p->b2+p->b3+p->b4+p->b5+p->b6 + x*0.5362;
    p->b6 = x*0.115926;
    return o * 0.11;
}
```

### 4.2 Minor drone (L1 + L2)

**Notes.** E1 41.20, E2 82.41, G2 98.00, B2 123.47, plus **F2 87.31** as the
friction tone at −10.5 dB. E–G–B is E minor; F is the minor second above E and
exists only to beat against it.

**Oscillators.** Two saws per note at ±7 cents. At E2 that is a 0.33 Hz beat; the
pair at E1 is ±4 cents, a 0.095 Hz beat (one swell every 10.5 s). The detune is
multiplicative, not additive — `f * exp2(7.0/1200.0)` — which is the bug worth
naming: `f * 2.0*(7.0/1200.0)` is a *frequency of 0.96 Hz*, not a detune.

**Filter.** One-pole low-pass at **620 Hz**, swept ±180 Hz at **0.045 Hz** (22 s
period) so the drone opens and closes across the film. No high-pass is needed:
the lowest note is E2 (82 Hz), an octave above the sub layer, so the two cannot
collide.

**Level.** L1 −27.3 dBFS RMS, L2 −23.6 dBFS RMS at the generator reference.

```c
/* per note, per sample */
double f = note_hz[n];
double v = saw(&ph[n][0], f*exp2( 7.0/1200.0))
         + saw(&ph[n][1], f*exp2(-7.0/1200.0));
v *= 0.5 * gain[n];                 /* E2 1.0, G2 0.72, B2 0.55, F2 0.30 */
drone_lp += c * (v - drone_lp);     /* c from 620 + 180*sin(2pi*0.045*t) */
```

### 4.3 Heartbeat pulse (L3)

**Timing.** 60 bpm (1.000 s period). Each beat is **lub** at t and **dub** at
t + **0.180 s**, the dub 3 dB quieter. That interval is the audible cue: two
thumps, not one.

**Sound.** A sine sweeping **96 → 44 Hz** exponentially over **100 ms**, with an
exponential amplitude decay of **τ = 100 ms** (dub 85 ms), then `tanh(1.6·x)` for
weight. A 4 ms noise click at −30 dB adds the valve transient. Peak level
−19.1 dBFS, RMS −35.3 dBFS (it is a transient layer; judge it by peak).

```c
static void thump(double tt, double gain, double tau, double *l, double *r) {
    if (tt < 0.0 || tt > 0.6) return;
    double f   = 96.0 * pow(44.0/96.0, fmin(tt/0.100, 1.0));
    double env = exp(-tt/tau) * (1.0 - exp(-tt/0.002));
    double v   = tanh(1.6 * sin(2.0*M_PI*f*tt)) * env * gain;
    *l += v; *r += v;
}
/* in the layer: */
thump(phase,        db2lin(-24.0+1.5), 0.100, l, r);
thump(phase - 0.18, db2lin(-24.0-3.0), 0.085, l, r);
```

Vary the accent every other beat by ±1.5 dB, or the pattern becomes a metronome.
Do **not** quantise the dub exactly — 180 ms is late enough to read as a second
event and early enough to stay inside the beat.

### 4.4 Rising swell (L5)

**Noise sweep.** Pink or white noise through a state-variable band-pass whose
centre rises **250 → 6000 Hz exponentially** over **8.0 s** (4.58 octaves,
0.57 oct/s), Q = 2.5. Amplitude rises as **u^2.2**, so most of the level arrives
in the last third — a linear ramp reads as "already loud" too early.

**Shepard stack (optional).** Six sines at 55·2^k, k = 0..5, each gliding up one
octave over the same 8.0 s, weighted by `exp(-((log2(f)-log2(700))/2.5)^2)` and
faded out above u = 0.85 so the top octave cannot chirp at the cut
([Attack Magazine](https://www.attackmagazine.com/technique/tutorials/how-to-make-an-endless-riser/)).

**Level.** −29.1 dBFS RMS, peak −3.5 dBFS. This is the loudest layer on purpose;
it is the only one allowed to approach the ceiling.

```c
double env = pow(u, 2.2);
double fc  = 250.0 * pow(6000.0/250.0, u);
/* chamberlin SVF */
lp += f*bp; hp = x - lp - damp*bp; bp += f*hp;
```

A reversed decay is the other way to build the same shape: take a hit, reverse
it, and the decay becomes a swell into the cut
([Vocal Cut](https://vocalcut.com/learn/how-to-make-a-riser-or-whoosh-effect)).
In code that is just a noise burst with an exponential *rise* instead of a
fall — cheaper than a reverb tail and it fits the no-samples rule.

### 4.5 Metallic tick (L4)

**Partials.** Four inharmonic partials from 880 Hz: ratios **1.000, 1.731, 2.417,
3.171** → 880, 1523, 2127, 2790 Hz. That is deliberately not a harmonic series;
a harmonic stack sounds like a bell, an inharmonic one sounds like metal.

**Envelopes.** Independent decays of **120, 70, 48, 32 ms**, amplitudes 1.00,
0.60, 0.40, 0.25, plus a **3 ms** noise transient for the strike.

**Timing.** One tick every **2.0 s** from 12.0 s to 31.0 s, panned alternately
±0.35. Level −48.8 dBFS RMS, **−19.3 dBFS peak** — the peak is what matters, and
it sits in the consonant band, so this is the one layer to check against the voice.

```c
static const double ratio[4] = {1.0, 1.731, 2.417, 3.171};
static const double decay[4] = {0.120, 0.070, 0.048, 0.032};
static const double amp[4]   = {1.00, 0.60, 0.40, 0.25};
for (int k = 0; k < 4; k++)
    v += amp[k] * exp(-tt/decay[k]) * sin(2.0*M_PI*880.0*ratio[k]*tt);
if (tt < 0.006) v += 0.8 * white() * exp(-tt/0.0015);
```

### 4.6 Noise floor / air (L6)

Decorrelated pink noise per channel, low-passed at **1.5 kHz**, high-passed at
**70 Hz**, with a 0.02 Hz amplitude wobble of ±0.10. Level −42.1 dBFS RMS.
This is the layer that makes "silence" a place rather than a fault: real horror
silence is room tone with everything else pulled out, never digital zero
([AI Scary Voice](https://aiscaryvoice.com/guides/horror-sound-design)).

### 4.7 Anti-click rules

Every gate is a raised cosine, never a step:

```c
static double gate(double t, double a, double b, double c, double d) {
    if (t <= a || t >= d) return 0.0;
    if (t < b) { double u=(t-a)/(b-a); return 0.5 - 0.5*cos(M_PI*u); }
    if (t > c) { double u=(t-c)/(d-c); return 0.5 + 0.5*cos(M_PI*u); }
    return 1.0;
}
```

Minimum ramp: **30 ms** for a fade that should be inaudible, **10 ms** at the very
shortest. A hard stop at a zero crossing still clicks after the 4 kHz low-pass in
a phone speaker; a 10 ms cosine does not. And on the master, a soft ceiling
`v = 0.891*tanh(v/0.891)` catches the riser peak without flat-topping.

---

## 5. Arrangement over 40 seconds

Forty seconds is short for this format — the guidance is 60–90 s
([GhostShorts](https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026)) —
so the bed gets **one build, one hole, one return**, not the three sections of a
90 s cue. The structure below is the Sound On Sound three-part shape
([SOS](https://www.soundonsound.com/techniques/sos-artists-writing-cinematic-sci-fi-cue))
compressed: intro with pulse, middle without pulse, final pulse restored.

| Time | Event | Layer state | Why |
|---|---|---|---|
| 0.0–0.5 | Air only, −42 dBFS | L6 | The first frame must not be digital silence — a cut to nothing sounds like a fault ([AI Scary Voice](https://aiscaryvoice.com/guides/horror-sound-design)) |
| 0.0–3.0 | Sub fades in | L1 ramp | Establishes the floor under the hook, which lands in the first 1–3 s ([GhostShorts](https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026)) |
| 0.5–3.5 | Drone fades in | L2 ramp | Harmony arrives before rhythm; the viewer should not notice the moment it starts |
| 8.0 | Pulse enters | L3 on | After the hook, when the story starts moving. A beat at 0 s would compete with the first line |
| 12.0 | Tick enters, every 2 s | L4 on | The clock starts when the character starts waiting |
| 23.0 | Riser starts, 8.0 s, peaks at 31.0 | L5 ramp | Looming: rising level and brightness read as approach ([PMC7612677](https://pmc.ncbi.nlm.nih.gov/articles/PMC7612677/)) |
| 31.0 | Risers and pulse stop dead | L3/L5 off | Rhythmic disruption after entrainment ([Sinister Film Fest](https://sinisterfilmfest.com/2025/07/28/sculpting-silence-advanced-sound-design-techniques-in-horror-cinema/)) |
| 31.0–31.45 | Drone + sub fall away | L1/L2 ramp | "Pull the bed out a beat early" is the cheapest lead-in to a hit ([AI Scary Voice](https://aiscaryvoice.com/guides/horror-sound-design)) |
| 31.0–31.6 | The hole: riser and pulse cut at 31.0, drone/sub gone by 31.45, air only to 31.6 | L6 only after 31.45 | Half a second of near-silence before the scare ([GhostShorts](https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026)) |
| 31.6 | Reveal / impact | — | The hit lands in the hole, not over the bed |
| 32.0–36.0 | Pulse returns, +1.5 dB | L3 | The pulse restored and intensified is the third section of the SOS shape ([SOS](https://www.soundonsound.com/techniques/sos-artists-writing-cinematic-sci-fi-cue)) |
| 36.0–39.0 | Drone out, tick out | L2/L4 off | Thin to the foundation; "pulling everything back to one low pulse" ([Duende](https://duendesounds.com/tension-horror-music-editors/)) |
| 36.5–40.0 | Sub fades to −inf | L1 ramp | The last thing heard is the floor disappearing |
| 39.7–40.0 | Air fades out | L6 ramp | 300 ms, so the file ends without a click |

Two rules that are not in the table:

- **Do not resolve.** No cadence, no major chord, no final impact after the
  reveal if the story ends on an open question — the format's strongest endings
  are the twist, the open "what if", or the callback
  ([GhostShorts](https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026)).
- **Do not fill the hole.** The 0.6 s gap at 31.45 is the most important 0.6 s in
  the bed. If the mix bus has a reverb return, mute it there too, or the tail
  fills the gap and the trick disappears.

The ducking runs underneath this arrangement and does not replace it. The duck
supplies the 4.5 dB gap lift; the **arrangement** supplies everything larger than
that — entries, exits, the hole. A bed that only ducks is static between sections;
a bed that only arranges pumps on every syllable. Both are needed.

---

## 6. The spec we can implement

### 6.1 Six layers

Levels are **solo RMS at the generator reference**, measured from
`bed_synth.c` renders; "in mix" adds the +3.8 dB bus gain that brings the sum to
−21.5 dBFS RMS. Timing is seconds into a 40.0 s file.

| # | Layer | Content | Band | Level (solo / in mix) | Plays |
|---|---|---|---|---|---|
| L1 | **Sub** | E1 41.20 Hz, two sines ±4 c, + E2 at −9 dB; 0.035 Hz AM | 30–120 Hz | −31.1 / **−27.3 dBFS RMS** | 0.0–40.0, 3 s fade in, 3.5 s fade out |
| L2 | **Drone** | E2/G2/B2 saws ±7 c, F2 friction at −10.5 dB; LP 620 ±180 Hz at 0.045 Hz | 60–500 Hz | −27.4 / **−23.6 dBFS RMS** | 0.5–39.0 |
| L3 | **Pulse** | 60 bpm lub-dub, 180 ms apart; 96→44 Hz sweep, τ 100/85 ms | 35–130 Hz | −39.1 / **−35.3 RMS, −19.1 peak** | 8.0–31.0, 32.0–36.0 |
| L4 | **Tick** | 880/1523/2127/2790 Hz inharmonic, 32–120 ms decays | 0.85–3.2 kHz | −52.6 / **−48.8 RMS, −19.3 peak** | 12.0–31.0, every 2.0 s |
| L5 | **Riser** | Noise BP 250→6000 Hz over 8.0 s, u^2.2; Shepard stack +12 st | 250 Hz–8 kHz | −32.9 / **−29.1 RMS, −3.5 peak** | 23.0–31.0 |
| L6 | **Air** | Decorrelated pink, LP 1.5 kHz / HP 70 Hz | 70–1500 Hz | −46.0 / **−42.1 dBFS RMS** | 0.0–40.0 |

Sum: **−21.5 dBFS RMS, −4.6 dBFS peak**, 0 samples at ceiling. Spectral split
during speech (8–30 s): **54.1% of power below 120 Hz, 3.8% in 1–4 kHz** — the
consonant band stays clear by construction.

### 6.2 Bus chain

```
sum → HPF 30 Hz (2nd order) → EQ: −3 dB @ 2 kHz, Q 0.7
    → soft clip 0.891*tanh(x/0.891)
    → fader: −7 dB (unducked bed 7.5 dB under voice)
    → sidechain duck: −4.5 dB, attack 25 ms, release 450 ms, hold 120 ms,
      key = dialogue HPF 120 Hz, lookahead 10 ms
```

Ducking is computed from the narration gate, not from a compressor detector, so
the depth is exact and the release is a known time constant. If a compressor is
used instead: threshold set for 4–5 dB, ratio 4:1, attack 25 ms, release 450 ms,
sidechain high-passed at 120 Hz.

### 6.3 Acceptance tests

Run against the rendered WAV; all pass on the current build.

| Test | Pass condition | Measured |
|---|---|---|
| Peak | ≤ −3 dBFS, no sample at ceiling | −4.6 dBFS, 0 hits |
| Bed RMS | −21.5 ±1 dBFS | −21.5 |
| Duck depth in speech | −4.5 ±0.5 dB | −4.47 |
| Recovery in a 1.3 s gap | ≥ 85% (residual ≤ 0.7 dB) | −0.63 dB |
| Consonant band | < 5% of power in 1–4 kHz | 3.8% |
| Sub band | 40–70% of power below 120 Hz | 54.1% |
| Pulse tempo | 60 ±1 bpm, dub at 180 ±10 ms | 60.0, 180 ms |
| Riser | monotonic level, 23.0→31.0 | −73 → −23 dBFS per second |

### 6.4 Build and run

```sh
cc -O2 -std=c11 -o bed_synth tools/bed_synth.c -lm
./bed_synth bed.wav            # raw bed
./bed_synth bed_ducked.wav 1   # with the stand-in narration gate
./bed_synth solo2.wav 0 2      # solo layer bitmask: 1,2,4,8,16,32
```

The generator writes 48 kHz 16-bit stereo PCM and normalises on the **un-ducked**
mix, so ducking does not ride the bed back up. The stand-in narration gate is ten
lines of 2.4–3.2 s with 1.3–1.8 s gaps, matching the 5-word-line, 1.7 s-gap
measurement in `AUDIO_FINGERPRINTS.md` §3–4.

---

## 7. Sources

- Duende Sounds — *How to Build Tension and Horror Music From Tonal Layers* — https://duendesounds.com/tension-horror-music-editors/
- AI Scary Voice — *Horror Sound Design* — https://aiscaryvoice.com/guides/horror-sound-design
- Sound On Sound — *Writing a Cinematic Sci-Fi Cue* — https://www.soundonsound.com/techniques/sos-artists-writing-cinematic-sci-fi-cue
- Sound On Sound — *Duck Tales* — https://www.soundonsound.com/techniques/duck-tales
- Tunary Instruments — *How to mix music under dialogue* — https://tunaryinstruments.com/guides/mixing-music-under-dialogue/
- Asendify — *How loud should the music bed be under a voiceover?* — https://www.asendify.co/blog/how-loud-should-the-music-bed-be-under-a-voiceover/
- Infinite Creation — *Mixing Music Under Dialogue: Ducking and Sidechain Compression* — https://infinitecreation.io/tutorial-ducking-music
- GhostShorts — *How to Make Scary Story Videos for TikTok* — https://ghostshorts.com/blog/how-to-make-scary-story-videos-for-tiktok-2026
- oVideo — *Roblox Horror Story Video* — https://ovideo.io/resources/roblox-horror-story-video
- EBU — *Tech 3343: Guidelines for R 128* — https://tech.ebu.ch/docs/tech/tech3343.pdf
- CutScore — *What LUFS should a TikTok video be?* — https://cutscore.io/blog/lufs-for-tiktok
- IFLScience — *The Infrasonic 17 Hz Tone Experiment* — https://www.iflscience.com/the-infrasonic-17-hz-tone-experiment-induced-revulsion-and-fear-in-participants-77093
- Gizmodo — *Some "Ghosts" May Be Sound Waves Just Below Human Hearing* — https://gizmodo.com/some-ghosts-may-be-sound-waves-just-below-human-heari-1737065693
- EurekAlert — *Infrasound and cortisol* (2026) — https://www.eurekalert.org/news-releases/1124671
- Scatterty et al., *Front. Behav. Neurosci.* 2026 — https://pmc.ncbi.nlm.nih.gov/articles/PMC13158192/
- Wikipedia — *Infrasound* — https://en.wikipedia.org/wiki/Infrasound
- Psi Encyclopedia — *Infrasound* — https://psi-encyclopedia.spr.ac.uk/articles/infrasound/
- Eerola & Lahdelma, *Psychon. Bull. Rev.* 2022 — https://pmc.ncbi.nlm.nih.gov/articles/PMC9166839/
- *Differential Processing of Consonance and Dissonance* (critical band) — https://pmc.ncbi.nlm.nih.gov/articles/PMC4829599/
- Arnal et al., *Current Biology* 2015 — https://www.sciencedirect.com/science/article/pii/S096098221500737X
- Wikipedia — *Shepard tone* — https://en.wikipedia.org/wiki/Shepard_tone
- Attack Magazine — *How To Make An Endless Riser* — https://www.attackmagazine.com/technique/tutorials/how-to-make-an-endless-riser/
- Tonalux — *The Super Saw: Why Seven Detuned Oscillators Beat 21 Times at Once* — https://tonalux.org/blog/jp-8000-supersaw-oscillator-physics-detune-beating
- Wikipedia — *Equal-loudness contour* — https://en.wikipedia.org/wiki/Equal-loudness_contour
- *The detailed shapes of equal-loudness-level contours at low frequencies* — https://pubmed.ncbi.nlm.nih.gov/29289096/
- Sinister Film Fest — *Sculpting Silence* — https://sinisterfilmfest.com/2025/07/28/sculpting-silence-advanced-sound-design-techniques-in-horror-cinema/
- *Neural Mechanisms Underlying the Auditory Looming Bias* — https://pmc.ncbi.nlm.nih.gov/articles/PMC7612677/
- EarLevel — *A one-pole filter* — https://www.earlevel.com/main/2012/12/15/a-one-pole-filter/
- Wikipedia — *Pink noise* — https://en.wikipedia.org/wiki/Pink_noise
- Nord Modular book, ch. 4 — *Noise Generation* — https://cim.mcgill.ca/~clark/nordmodularbook/nm_noise.html
- Movie Music UK — *Psycho / Bernard Herrmann* — https://moviemusicuk.us/2017/08/07/psycho-bernard-herrmann/
- Cleveland Orchestra — *The Thrilling Scores of Bernard Herrmann* — https://www.clevelandorchestra.com/posts/the-thrilling-scores-of-bernard-herrmann
- Vocal Cut — *Make a Riser or Whoosh* — https://vocalcut.com/learn/how-to-make-a-riser-or-whoosh-effect
- TV Tropes — *Heartbeat Soundtrack* — https://tvtropes.org/pmwiki/pmwiki.php/Main/HeartbeatSoundtrack
- TV Tropes — *Tick Tock Terror* — https://tvtropes.org/pmwiki/pmwiki.php/Main/TickTockTerror
