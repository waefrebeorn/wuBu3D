#!/usr/bin/env python3
"""why_build.py — "Why Traffic Lights Are Red, Amber, Green", in the lane of refs 17 and 18.

The lane (docs/WHY_LANE.md) is a question for a title, one narrator answering it, and props that carry the
argument. The facts here are checked against Wikipedia (History of traffic lights; William Potts) and
todayifoundout: railways ran red/white/green from the 1830s with WHITE for go; in 1914 a red lens fell out of a
signal and the exposed white lamp read as go; green became go and yellow caution; London's 1868 signal outside
Parliament came from a railway engineer; Detroit's William Potts added the amber phase in 1917 and built the
first four-way three-lens signal in 1920.

Same two-clock edit as MAIN ST: beats from the narrator's own word timings, captions two words at a time.
"""
import asyncio
import json
import math
import os
import subprocess
import sys
import wave

import numpy as np

import beat_pace as BP

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TMP = "/tmp/why"
FPS = 30
FOV = 58.0
W, H = 540, 960
RATE = 48000
VOICE = "en-US-GuyNeural"

os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "A white light used to mean go. That was the problem. "
    "Railways ran on two colours since the 1830s: red for stop, white for go. "
    "But a white light is also what a signal looks like when its glass falls out. "
    "A red lens drops out, and the lamp behind it shows white. White means go. "
    "The system could fail into go. "
    "So they made the failure show stop: green for go, and yellow, because it looks like neither. "
    "In 1868, London copied the railways outside Parliament. "
    "Red, green, nothing in between. "
    "Then cars got fast, and two colours gave no time to stop. "
    "In 1917, a Detroit policeman added a third lamp. "
    "Amber: red is coming. "
    "William Potts drew the first four-way, three-lens signal in 1920. "
    "Red, amber, green. It has not changed since. "
    "Now you know why the middle one is yellow."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6, "TALK1": 1}
FAR = (40.0, 0.0, 40.0)

# lamp: 0 red+white, 1 red+green, 2 red+amber+green, 3 the incident (red lens gone, white showing)
BEATS = [
    # The film opened on the dusk railway and its first 15 frames measured 18/255 mean luma — a near-black opening
    # on a feed loses the viewer before the first word. The hook is the white light, and a white light reads
    # perfectly well against a daylight street, so the opening is CITY and the railway arrives with beat 3.
    dict(text="A white light used to mean go. That was the problem.", name="hook", set="CITY",
         cam=(1.05, 1.72, 2.85), look=(3.05, 1.95, -1.95), lamp=0, tx=10, two=0,
         a=((2.35, 0.0, -1.55), 0.35), b=(FAR, 0.0), pa="POINT", pb="STAND", tag_a="WHITE = GO", tag_b="", panel="", fx=0),
    dict(text="Railways ran on two colours since the 1830s:", name="rule", set="RAIL",
         cam=(-0.80, 1.60, 5.20), look=(2.60, 1.80, -1.20), lamp=0, tx=14, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="RED = STOP", tag_b="", panel="", fx=0),
    dict(text="red for stop, white for go.", name="two", set="RAIL",
         cam=(1.20, 2.50, 3.40), look=(3.40, 2.70, -1.75), lamp=0, tx=16, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="But a white light is also what a signal looks like when its glass falls out.", name="flaw", set="RAIL",
         cam=(1.00, 1.80, 4.60), look=(3.40, 2.20, -1.75), lamp=0, tx=-9, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="A red lens drops out, and the lamp behind it shows white. White means go.", name="incident", set="RAIL",
         cam=(1.60, 2.40, 4.40), look=(3.40, 2.90, -1.75), lamp=3, tx=6, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="The system could fail into go.", name="fail", set="RAIL",
         cam=(-1.60, 1.60, 7.40), look=(-0.60, 1.40, -0.40), lamp=3, tx=0, two=1,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="So they made the failure show stop:", name="swap", set="RAIL",
         cam=(-0.20, 1.90, 5.40), look=(2.80, 2.00, -1.30), lamp=1, tx=8, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="GREEN = GO", tag_b="", panel="", fx=0),
    dict(text="green for go, and yellow, because it looks like neither.", name="yellow", set="RAIL",
         cam=(0.80, 2.20, 4.80), look=(3.40, 2.60, -1.75), lamp=2, tx=-4, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="In 1868, London copied the railways outside Parliament.", name="london", set="CITY",
         cam=(1.10, 1.55, 2.20), look=(3.40, 2.85, -1.95), lamp=0, tx=0, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="Red, green, nothing in between.", name="twocol", set="CITY",
         cam=(2.20, 1.40, 1.10), look=(3.55, 2.70, -1.95), lamp=0, tx=0, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="Then cars got fast, and two colours gave no time to stop.", name="fast", set="CITY",
         cam=(0.60, 1.30, 1.90), look=(-2.20, 0.90, -7.10), lamp=0, tx=0, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="In 1917, a Detroit policeman added a third lamp.", name="potts", set="RAIL",
         cam=(0.20, 1.50, 5.60), look=(2.90, 1.90, -1.20), lamp=2, tx=-20, two=0,
         a=((2.05, 0.0, 0.35), -0.55), b=(FAR, 0.0), pa="POINT", pb="STAND",
         tag_a="W. POTTS  [DETROIT PD]", tag_b="", panel="", fx=0),
    dict(text="Amber: red is coming.", name="amber", set="RAIL",
         cam=(1.40, 2.60, 3.90), look=(3.40, 2.80, -1.75), lamp=2, tx=6, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="William Potts drew the first four-way, three-lens signal in 1920.", name="1920", set="RAIL",
         cam=(-2.00, 1.60, 6.60), look=(2.40, 1.70, -1.20), lamp=2, tx=10, two=0,
         a=((1.55, 0.0, 0.60), -0.45), b=(FAR, 0.0), pa="POINT", pb="STAND",
         tag_a="", tag_b="", panel="FOUR-WAY|THREE LENS|1920", fx=0),
    dict(text="Red, amber, green.", name="three", set="CITY",
         cam=(2.35, 1.55, 0.75), look=(3.72, 2.85, -1.95), lamp=2, tx=0, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="It has not changed since.", name="since", set="CITY",
         cam=(0.95, 1.60, 4.10), look=(2.60, 2.10, -1.90), lamp=2, tx=0, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
    dict(text="Now you know why the middle one is yellow.", name="end", set="RAIL",
         cam=(1.20, 2.20, 4.20), look=(3.40, 2.70, -1.70), lamp=2, tx=-2, two=0,
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="", panel="", fx=0),
]


def sh(cmd):
    r = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"failed: {cmd}\n{r.stderr[-1200:]}")
    return r.stdout


async def say(text, path, rate=None):
    # RATE IS A MEASUREMENT, NOT A TASTE. The lane's talkers deliver 2.83 words a second (docs/research/
    # AUDIO_FINGERPRINTS.md, measured off the transcript); edge_tts at its default spoke our script at 3.65, so every
    # line arrived 29% too fast and every one-word card flashed for a fifth of a second where the reference holds a
    # word for 0.5-1.2 s. WU_TTS_RATE overrides; the default is the value that measured closest to the reference.
    import edge_tts
    await edge_tts.Communicate(text, VOICE, rate=rate or os.environ.get("WU_TTS_RATE", "-20%")).save(path)


def read_wav(path):
    with wave.open(path, "rb") as w:
        return np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0


def write_wav(path, x, rate=RATE):
    x = np.clip(x, -1.0, 1.0)
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes((x * 32767.0).astype(np.int16).tobytes())


def voice_track():
    mp3 = f"{TMP}/vo.mp3"
    if not os.path.exists(mp3):
        asyncio.run(say(NARRATION, mp3))
    wav = f"{TMP}/vo.wav"
    sh(f"ffmpeg -v error -y -i {mp3} -ac 1 -ar {RATE} {wav}")
    x = read_wav(wav)
    a = np.abs(x); loud = np.where(a > 0.02)[0]
    if len(loud):
        x = x[max(0, loud[0] - int(0.05 * RATE)): min(len(x), loud[-1] + int(0.12 * RATE))]
    x = x * (0.88 / (float(np.abs(x).max()) or 1.0))
    write_wav(wav, x)
    return x


def words_of(wav):
    from faster_whisper import WhisperModel
    m = WhisperModel("small.en", device="cpu", compute_type="int8")
    segs, _ = m.transcribe(wav, word_timestamps=True, language="en", vad_filter=False, beam_size=1)
    out = []
    for s in segs:
        for w in (s.words or []):
            out.append({"w": w.word.strip(), "t0": float(w.start), "t1": float(w.end)})
    return out


def norm(s):
    return "".join(ch for ch in s.lower() if ch.isalnum())


# ---- sound ---------------------------------------------------------------------------------------
def sfx_horn(dur=1.10, amp=0.18):
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    env = np.minimum(1.0, t * 8) * np.exp(-t * 1.2)
    tone = np.sin(2 * np.pi * 233 * t) + 0.7 * np.sin(2 * np.pi * 311 * t) + 0.4 * np.sin(2 * np.pi * 466 * t)
    return (amp * env * tone).astype(np.float32)


def sfx_crash(dur=0.90, amp=0.34, seed=4):
    rng = np.random.default_rng(seed)
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    x = rng.standard_normal(ln).astype(np.float32) * np.exp(-t * 6.0)
    x += 0.8 * np.sin(2 * np.pi * 46 * t) * np.exp(-t * 3.0)
    return (amp * x).astype(np.float32)


def sfx_clank(dur=0.22, amp=0.14, f=1180.0):
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    env = np.exp(-t * 24.0)
    return (amp * env * (np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 2.7 * t))).astype(np.float32)


def sfx_tick(dur=0.09, amp=0.10, f=2100.0):
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    return (amp * np.exp(-t * 40.0) * np.sin(2 * np.pi * f * t)).astype(np.float32)


def sfx_rumble(dur=2.4, amp=0.10, seed=9):
    rng = np.random.default_rng(seed)
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    x = rng.standard_normal(ln).astype(np.float32)
    x = np.convolve(x, np.ones(180, dtype=np.float32) / 180.0, mode="same")
    return (amp * np.sin(np.pi * np.clip(t / dur, 0, 1)) * x).astype(np.float32)



def align_beats(beats, words):
    """Map each beat's authored words onto the transcript by GLOBAL alignment, not by scanning forward.

    The forward scan ("advance until the first word matches") is what produced film 2's first cut: one beat that
    the ASR wrote differently made every later beat match near the END of the audio, and twenty shots collapsed
    into 0.45 s stubs. SequenceMatcher over the whole narration fixes the mapping in one pass and degrades
    gracefully on the words the transcript spells differently.
    """
    import difflib
    narrated, spans = [], []
    for b in beats:
        toks = [norm(t) for t in b["text"].split() if norm(t)]
        spans.append((len(narrated), len(narrated) + len(toks)))
        narrated += toks
    heard = [norm(w["w"]) for w in words]
    sm = difflib.SequenceMatcher(None, narrated, heard, autojunk=False)
    m = {}
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        for k in range(i2 - i1):
            if tag == "equal":
                m[i1 + k] = j1 + k
            elif j2 > j1:
                m[i1 + k] = j1 + min(j2 - j1 - 1, (k * (j2 - j1)) // max(1, i2 - i1))
            else:
                m[i1 + k] = min(j1, len(words) - 1)
    out = []
    for b, (i0, i1) in zip(beats, spans):
        a = m.get(i0, 0)
        z = m.get(max(i0, i1 - 1), a)
        if z < a:
            z = a
        out.append(dict(b, t0=words[a]["t0"], t1=words[z]["t1"], wi=a, wn=max(1, z - a + 1)))
    # a transcript that merges two one-word beats ("Stand. Smile.") maps both onto the same word, which gave two
    # shots the same start and two captions the same window. Push each one past its predecessor.
    for i in range(1, len(out)):
        if out[i]["t0"] <= out[i - 1]["t0"]:
            out[i]["t0"] = out[i - 1]["t0"] + 0.34
        if out[i]["t1"] <= out[i]["t0"]:
            out[i]["t1"] = out[i]["t0"] + 0.3
    return out

def _frame_city_beats():
    """The city beats had no actor and a 1.3 m lens aimed at the ground, which renders as a white rectangle:
    put the narrator at the crossing and look at him. Also a city daylight rig is hotter than dusk, so the
    exposure drops for these beats only."""
    import math
    for b in BEATS:
        if b["set"] != "CITY" or b["name"] == "hook":
            continue   # the hook keeps its authored framing: the signal has to be in shot
        ax, az = (0.30, 1.20) if b["a"][0][0] > 35.0 else (b["a"][0][0], b["a"][0][2])
        frac = 0.46
        d = 1.92 / (2.0 * math.tan(math.radians(58.0) / 2.0) * frac)
        azm = math.atan2(0.0 - ax, 3.6 - az)
        b["cam"] = (ax + math.sin(azm) * d, 1.62, az + math.cos(azm) * d)
        b["look"] = (ax, 1.20, az)
        b["a"] = ((ax, 0.0, az), 0.0)
        b["pa"] = "TALK" if b["pa"] == "STAND" else b["pa"]
        b["expo"] = 0.60


def main():
    voice = voice_track()
    print(f"voice: {len(voice)/RATE:.2f} s, {len(NARRATION.split())} words")
    wpath = f"{TMP}/words.json"
    if os.path.exists(wpath):
        words = json.load(open(wpath))
    else:
        words = words_of(f"{TMP}/vo.wav")
        json.dump(words, open(wpath, "w"))

    _frame_city_beats()
    beats = align_beats(BEATS, words)

    for i, b in enumerate(beats):
        b["start"] = 0.0 if i == 0 else b["t0"] - 0.20
        b["end"] = (beats[i + 1]["t0"] - 0.20) if i + 1 < len(beats) else (b["t1"] + 1.30)
    # monotone and long enough to cut to: a loosely-matched single word can end AFTER the next beat starts,
    # which produced a negative duration and a shot the film record rejected
    for i, b in enumerate(beats):
        if i > 0:
            b["start"] = max(b["start"], beats[i - 1]["start"] + 0.45)
        b["end"] = max(b["end"], b["start"] + 0.45)
    # A LONG LINE IS NOT A LONG SHOT (pace_all measured 17 shots, mean 3.427 s, longest 5.660 before this line). Same rule as film2 and film10.
    beats = BP.split_holds(beats)
    total = beats[-1]["end"]

    # captions from the AUTHORED words, timed by the transcript. ASR writes "lap" for "lamp" and "colors" for
    # "colours"; the picture should not inherit a transcription error just because the timing comes from one.
    caps = []
    for b in beats:
        auth = [w.strip(",.:;") for w in b["text"].split() if norm(w)]
        ws = words[b["wi"]: b["wi"] + b["wn"]]
        if not auth:
            continue
        if len(ws) == len(auth):
            times = [(w["t0"], w["t1"]) for w in ws]
        else:
            span = max(0.05, b["t1"] - b["t0"])
            times = [(b["t0"] + span * i / len(auth), b["t0"] + span * (i + 1) / len(auth)) for i in range(len(auth))]
        # ONE WORD PER CAPTION — ref 19's grammar (docs/REF19_STUDY.md). The chunked version shipped in film 3
        # and is why its captions read as subtitles instead of labels on the prop.
        for w, t in zip(auth, times):
            if w.upper() not in ("A", "AN", "THE"):
                caps.append((w.upper(), t[0], t[1]))

    # monotone, and never shorter than a frame pair: a word the ASR gave t0 == t1 produced a caption that was
    # written to the header with zero duration and never appeared on screen ("AMBER" in film 3's first cut).
    last = 0.0
    for i, (txt, a0, a1) in enumerate(caps):
        a0 = max(a0, last)
        a1 = max(a1, a0 + 0.16)
        caps[i] = (txt, a0, a1)
        last = a1

    with open(os.path.join(HERE, "why_script.h"), "w") as f:
        f.write("/* GENERATED by tools/why_build.py — do not edit. */\n#ifndef WHY_SCRIPT_H\n#define WHY_SCRIPT_H\n\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W}\n#define TOON_H {H}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n    float car_x;\n    int stand_on;\n    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for b in beats:
            a, ayaw = b["a"]
            bb, byaw = b["b"]
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, %.3ff, '
                    '"%s", "%s", "%s", %d, %d, %d, %d, "%s", {%.3ff,%.3ff,%.3ff}, %.3ff, %d },\n' % (
                        SETS[b["set"]], b["end"] - b["start"],
                        b["cam"][0], b["cam"][1], b["cam"][2], b["look"][0], b["look"][1], b["look"][2], FOV,
                        a[0], a[2], a[0], a[2], ayaw,
                        bb[0], bb[2], byaw,
                        POSES[b["pa"]], POSES[b["pb"]], 0,
                        0.85, 14.0, b.get("expo", 0.720),
                        b["tag_a"], b["tag_b"], b["panel"], b["fx"],
                        b["lamp"], b["tx"], b["two"],
                        b.get("tag_c") or "", *b.get("tagc", (0.0, 0.0, 0.0)),
                        b.get("car_x", -999.0), b.get("stand_on", 1)))
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 0 } };\n")
        f.write("static const float TOON_ENV[1] = { 0.0f };\n\n")
        f.write("#define TOON_CAPTION_N %d\n" % len(caps))
        f.write("static const ToonCaption TOON_CAPTION[%d] = {\n" % len(caps))
        for text, t0, t1 in caps:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'"), max(0.0, t0), t1))
        f.write("};\n\n#endif\n")

    # ---- audio: voice, a night wind bed, a horn, the crash, a relay clank on every lamp beat
    n = int((total + 0.4) * RATE)
    bus = np.zeros(n, dtype=np.float32)
    bus[: len(voice)] += voice[: n]
    tt = np.arange(n) / RATE
    rng = np.random.default_rng(11)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    wind = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = wind * (0.05 + 0.025 * np.sin(2 * np.pi * 0.05 * tt)).astype(np.float32)

    for i in range(int(total / 3.2) + 1):        # a low held pedal, four notes, very quiet
        f0 = [73.42, 98.0, 87.31, 65.41][i % 4]
        ln = int(3.0 * RATE); t = np.arange(ln) / RATE
        env = np.minimum(1.0, t * 2.5) * np.exp(-t * 0.9)
        bed[i * int(3.2 * RATE): i * int(3.2 * RATE) + ln] += (0.030 * env * np.sin(2 * np.pi * f0 * t)).astype(np.float32)[:max(0, min(ln, n - i * int(3.2 * RATE)))]

    for b in beats:
        name = b["name"]
        if name == "incident":
            add(sfx_clank(amp=0.20, f=1500.0), b["start"] + 0.35)
        elif name == "crash":
            add(sfx_horn(), b["start"] + 0.10)
            add(sfx_crash(), b["start"] + 0.55)
        elif name == "white":
            add(sfx_tick(f=2600.0, amp=0.09), b["start"] + 0.2)
        elif name in ("rule", "two"):
            add(sfx_rumble(), b["start"])
        elif name == "swap":
            add(sfx_clank(amp=0.13, f=980.0), b["start"] + 0.15)
        elif name == "yellow":
            add(sfx_clank(amp=0.13, f=1240.0), b["start"] + 0.15)
        elif name == "london":
            add(sfx_tick(amp=0.08), b["start"] + 0.1)
        elif name == "fast":
            add(sfx_rumble(dur=1.6, amp=0.13), b["start"])
        elif name == "potts":
            add(sfx_clank(amp=0.15, f=880.0), b["start"] + 0.3)
        elif name == "amber":
            add(sfx_tick(f=1700.0, amp=0.10), b["start"] + 0.15)
        elif name == "end":
            add(sfx_tick(f=2300.0, amp=0.09), b["start"] + 0.25)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
