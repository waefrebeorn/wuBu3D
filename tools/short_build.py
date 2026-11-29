#!/usr/bin/env python3
"""short_build.py — MAIN ST, a short in the language of reference 16.

The reference is 73 cuts in 131 s, one or two words per caption, a narrator in past tense, name tags
pinned over every head and a system panel that shows the rules of the world. So this edit has two
clocks: the BEAT clock (one shot per sentence fragment, from the narrator's own word timings) and the
CAPTION clock (two or three words at a time, from the same word timings). That is why the words are
transcribed out of the finished wav with faster-whisper instead of being estimated from character
counts — a caption that lands 300 ms late is visible when it is one word long.
"""
import asyncio
import json
import math
import os
import subprocess
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TMP = "/tmp/short"
FPS = 30
FOV = 58.0
W, H = 540, 960
RATE = 48000
VOICE = "en-US-GuyNeural"

os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "I sell hot dogs on Main Street. Same car. Same dogs. Same eight smiling people, every single day. "
    "Then one Tuesday, I counted nine. "
    "So I stepped off the sidewalk. The road did not like that. "
    "MAP, Main Street. NPCs, nine. Server, stable. "
    "Stable. Eight NPCs, and me. So who is the ninth? "
    "Unregistered entity detected. Right. Me. "
    "Now the stand is empty, the car is on its third lap, and everybody is still smiling. "
    "Say hi to the new guy."
)

# --- staging -------------------------------------------------------------------------------------
WUBU = (0.15, 0.0, 0.15)
STAND = (-2.05, 0.0, -0.75)
NEWGUY = (0.55, 0.0, -0.10)
ROW = [(-4.30, 0.0, -0.95), (-3.30, 0.0, -0.95), (-2.30, 0.0, -0.95), (-1.30, 0.0, -0.95)]
FAR = (14.0, 0.0, 14.0)      # an actor parked off-set


def cam_for(subject, frac, az, side=0.0, eye_y=1.50, look_y=1.20):
    d = 1.92 / (2.0 * math.tan(math.radians(FOV) / 2.0) * frac)
    return ((subject[0] + math.sin(az) * d + side, eye_y, subject[2] + math.cos(az) * d),
            (subject[0], look_y, subject[2]))


# Each beat: the words it covers (must appear verbatim in NARRATION), the shot, and the two actors.
BEATS = [
    dict(text="I sell hot dogs on Main Street.", name="establish",
         cam=(0.75, 1.58, 5.40), look=(0.05, 1.15, -0.60),
         a=(WUBU, 0.18), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="WUBU  [NPC 8]", tag_b="", panel="", fx=0),
    dict(text="Same car.", name="car",
         cam=(1.90, 1.35, -3.10), look=(-1.60, 0.75, -7.10),
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="Same dogs.", name="stand",
         cam=(-3.55, 1.62, 1.35), look=(-1.95, 0.80, -0.80),
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="Same eight smiling people,", name="row",
         cam=(-2.60, 1.55, 4.40), look=(-2.80, 1.20, -1.00),
         a=(WUBU, 0.15), b=(ROW[1], -2.55), pa="STAND", pb="STAND",
         tag_a="WUBU  [NPC 8]", tag_b="CITIZEN  [NPC]", panel="", fx=0),
    dict(text="every single day.", name="close",
         cam=cam_for(WUBU, 0.66, 0.22)[0], look=cam_for(WUBU, 0.66, 0.22)[1],
         a=(WUBU, 0.15), b=(FAR, 0.0), pa="TALK1", pb="STAND",
         tag_a="WUBU  [NPC 8]", tag_b="", panel="", fx=0),
    dict(text="Then one Tuesday,", name="wide2",
         cam=(3.10, 1.70, 3.60), look=(-0.40, 1.10, -1.20),
         a=(WUBU, 0.25), b=(ROW[2], -2.4), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="I counted nine.", name="count",
         cam=cam_for(WUBU, 0.55, -0.18)[0], look=cam_for(WUBU, 0.55, -0.18)[1],
         a=(WUBU, 0.10), b=(FAR, 0.0), pa="TALK1", pb="STAND",
         tag_a="COUNT  9", tag_b="", panel="", fx=0),
    dict(text="So I stepped off the sidewalk.", name="step",
         cam=(1.70, 1.38, 2.70), look=(0.45, 1.05, -1.30),
         a=((0.15, 0.0, 0.15), 0.30), b=(FAR, 0.0), pa="WALK", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="The road did not like that.", name="road",
         cam=(0.20, 0.48, -0.40), look=(1.15, 0.90, -3.40),
         a=((1.05, 0.0, -2.60), 0.30), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=1),
    dict(text="MAP, Main Street.", name="sys1",
         cam=(0.90, 1.55, 3.20), look=(0.40, 1.10, -1.40),
         a=((1.05, 0.0, -2.60), 0.10), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="MAP: MAIN STREET|NPCS: 9|SERVER: STABLE", fx=0),
    dict(text="NPCs, nine.", name="sys2",
         cam=(1.60, 1.45, 1.60), look=(1.05, 1.10, -2.60),
         a=((1.05, 0.0, -2.60), 0.05), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="MAP: MAIN STREET|NPCS: 9|SERVER: STABLE", fx=0),
    dict(text="Server, stable.", name="sys3",
         cam=(0.30, 1.35, 0.90), look=(1.05, 1.05, -2.60),
         a=((1.05, 0.0, -2.60), -0.10), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="MAP: MAIN STREET|NPCS: 9|SERVER: STABLE", fx=0),
    dict(text="Stable. Eight NPCs, and me.", name="stable",
         cam=cam_for((1.05, 0.0, -2.60), 0.50, 0.30)[0], look=cam_for((1.05, 0.0, -2.60), 0.50, 0.30)[1],
         a=((1.05, 0.0, -2.60), 0.15), b=(FAR, 0.0), pa="TALK1", pb="STAND",
         tag_a="WUBU  [NPC 8]", tag_b="", panel="", fx=0),
    dict(text="So who is the ninth?", name="who",
         cam=cam_for((1.05, 0.0, -2.60), 0.78, 0.12)[0], look=cam_for((1.05, 0.0, -2.60), 0.78, 0.12)[1],
         a=((1.05, 0.0, -2.60), 0.05), b=(FAR, 0.0), pa="TALK1", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="Unregistered entity detected.", name="unreg",
         cam=(0.60, 1.50, 1.90), look=(1.05, 1.10, -2.60),
         a=((1.05, 0.0, -2.60), 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="UNREGISTERED ENTITY|COUNT: 9 -> 8|ACTION: BAN", fx=2),
    dict(text="Right. Me.", name="me",
         cam=cam_for((1.05, 0.0, -2.60), 1.05, 0.06, eye_y=1.62, look_y=1.30)[0],
         look=cam_for((1.05, 0.0, -2.60), 1.05, 0.06, look_y=1.30)[1],
         a=((1.05, 0.0, -2.60), 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=1),
    dict(text="Now the stand is empty,", name="empty",
         cam=(-0.95, 1.42, 2.10), look=(-2.05, 0.95, -0.85),
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="the car is on its third lap,", name="lap",
         cam=(2.60, 1.30, -2.20), look=(-0.80, 0.80, -7.10),
         a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND",
         tag_a="", tag_b="", panel="", fx=0),
    dict(text="and everybody is still smiling.", name="smile",
         cam=(-3.75, 1.55, 4.30), look=(-3.75, 1.10, -0.95),
         a=(ROW[0], -2.5), b=(ROW[1], -2.5), pa="STAND", pb="STAND",
         tag_a="CITIZEN  [NPC]", tag_b="CITIZEN  [NPC]", panel="", fx=0),
    dict(text="Say hi to the new guy.", name="new",
         cam=cam_for(NEWGUY, 0.62, 0.10)[0], look=cam_for(NEWGUY, 0.62, 0.10)[1],
         a=(NEWGUY, 0.10), b=(FAR, 0.0), pa="TALK1", pb="STAND",
         tag_a="NEW GUY  [NPC 8]", tag_b="", panel="", fx=0),
]

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6, "TALK1": 1}


def sh(cmd):
    r = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"failed: {cmd}\n{r.stderr[-1500:]}")
    return r.stdout


async def say(text, path):
    import edge_tts
    await edge_tts.Communicate(text, VOICE, rate="+4%").save(path)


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
    x = x * (0.86 / (float(np.abs(x).max()) or 1.0))
    write_wav(wav, x)
    return x


def words_of(wav):
    """Word timings out of the finished wav. faster-whisper, small.en, CPU: ~20 s for a 40 s line."""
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


# ---- sound design -------------------------------------------------------------------------------
# The genre puts a small sound on every beat: a pop when something appears, a whoosh when someone
# moves, a gasp when the count changes. All synthesised — a film this shape does not need a sample
# library, it needs an envelope and a frequency that falls.

def sfx_pop(rate=RATE, f0=940.0, f1=300.0, dur=0.09, amp=0.16):
    ln = int(dur * rate); t = np.arange(ln) / rate
    f = f0 * (f1 / f0) ** (t / dur)
    ph = 2 * np.pi * np.cumsum(f) / rate
    return (amp * np.exp(-t * 26.0) * np.sin(ph)).astype(np.float32)


def sfx_whoosh(dur=0.45, amp=0.13, seed=3):
    rng = np.random.default_rng(seed)
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    x = rng.standard_normal(ln).astype(np.float32)
    x = np.convolve(x, np.ones(24, dtype=np.float32) / 24.0, mode="same")
    return (amp * np.sin(np.pi * np.clip(t / dur, 0, 1)) ** 2 * x).astype(np.float32)


def sfx_gasp(dur=0.30, amp=0.10, seed=5):
    rng = np.random.default_rng(seed)
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    x = rng.standard_normal(ln).astype(np.float32)
    x = np.diff(np.concatenate([[0.0], x])).astype(np.float32)
    env = np.minimum(1.0, t * 40.0) * np.exp(-t * 9.0)
    return (amp * env * x).astype(np.float32)


def sfx_boom(dur=0.85, amp=0.22, f=52.0):
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    return (amp * np.exp(-t * 4.5) * np.sin(2 * np.pi * f * t)).astype(np.float32)


def sfx_car(dur=1.20, amp=0.16, seed=11):
    rng = np.random.default_rng(seed)
    ln = int(dur * RATE); t = np.arange(ln) / RATE
    x = rng.standard_normal(ln).astype(np.float32)
    x = np.convolve(x, np.ones(60, dtype=np.float32) / 60.0, mode="same")
    env = np.sin(np.pi * np.clip(t / dur, 0, 1)) ** 1.6
    hum = 0.5 * np.sin(2 * np.pi * (88.0 - 30.0 * t / dur) * t)
    return (amp * env * (x + hum.astype(np.float32))).astype(np.float32)


def main():
    build = "--build" in sys.argv
    voice = voice_track()
    total_vo = len(voice) / RATE
    print(f"voice: {total_vo:.2f} s, {len(NARRATION.split())} words")

    wpath = f"{TMP}/words.json"
    if os.path.exists(wpath):
        words = json.load(open(wpath))
    else:
        words = words_of(f"{TMP}/vo.wav")
        json.dump(words, open(wpath, "w"))
    print(f"asr: {len(words)} words, last at {words[-1]['t1']:.2f}s")

    # align each beat's words to the transcript, in order
    idx = 0
    beats = []
    for b in BEATS:
        target = [norm(x) for x in b["text"].split() if norm(x)]
        j = idx
        best = None
        while j + len(target) <= len(words):
            if [norm(words[j + k]["w"]) for k in range(len(target))] == target:
                best = j
                break
            j += 1
        if best is None:
            j = idx
            while j < len(words) and norm(words[j]["w"]) != target[0]:
                j += 1
            best = min(j, max(0, len(words) - 1))
            print(f"  WARN beat '{b['text'][:24]}' matched loosely")
        t0 = words[best]["t0"]
        t1 = words[min(best + len(target) - 1, len(words) - 1)]["t1"]
        beats.append(dict(b, t0=t0, t1=t1, wi=best, wn=len(target)))
        idx = best + len(target)

    tail = 1.25
    for i, b in enumerate(beats):
        b["start"] = 0.0 if i == 0 else b["t0"] - 0.22
        b["end"] = (beats[i + 1]["t0"] - 0.22) if i + 1 < len(beats) else (b["t1"] + tail)
    # monotone and long enough to cut to: a loosely-matched single word can end AFTER the next beat starts,
    # which produced a negative duration and a shot the film record rejected
    for i, b in enumerate(beats):
        if i > 0:
            b["start"] = max(b["start"], beats[i - 1]["start"] + 0.45)
        b["end"] = max(b["end"], b["start"] + 0.45)
    total = beats[-1]["end"]
    for b in beats:
        print(f"  {b['name']:10s} {b['start']:6.2f}..{b['end']:6.2f}  {b['text']}")

    # captions: two words at a time, three only when the third is short, so a phrase never breaks
    # where the eye trips ("I SELL HOT" / "DOGS ON MAIN STREET")
    caps = []
    for b in beats:
        ws = words[b["wi"]: b["wi"] + b["wn"]]
        if not ws:
            continue
        cur = [ws[0]]
        for w in ws[1:]:
            too_long = len(cur) >= 2 and not (len(cur) == 2 and len(w["w"]) <= 3)
            gap = w["t0"] - cur[-1]["t1"] > 0.28
            if too_long or gap:
                caps.append((" ".join(x["w"] for x in cur).upper(), cur[0]["t0"], w["t0"]))
                cur = [w]
            else:
                cur.append(w)
        caps.append((" ".join(x["w"] for x in cur).upper(), cur[0]["t0"], cur[-1]["t1"]))

    # ---- emit the script header
    with open(os.path.join(HERE, "short_script.h"), "w") as f:
        f.write("/* GENERATED by tools/short_build.py — do not edit. */\n#ifndef SHORT_SCRIPT_H\n#define SHORT_SCRIPT_H\n\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W}\n#define TOON_H {H}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n    float car_x;\n    int stand_on;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for b in beats:
            a, ayaw = b["a"]
            bb, byaw = b["b"]
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, 0.660f, '
                    '"%s", "%s", "%s", %d, 0, 0, 0, NULL, { 0.0f, 0.0f, 0.0f }, -999.0f, 1 },\n' % (
                        SETS["CITY"], b["end"] - b["start"],
                        b["cam"][0], b["cam"][1], b["cam"][2], b["look"][0], b["look"][1], b["look"][2], FOV,
                        a[0], a[2], a[0], a[2], ayaw,
                        bb[0], bb[2], byaw,
                        POSES[b["pa"]], POSES[b["pb"]], 0,
                        0.85, 14.0,
                        b["tag_a"].replace('"', "'"), b["tag_b"].replace('"', "'"),
                        b["panel"].replace('"', "'"), b["fx"]))
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 0 } };\n")
        f.write("static const float TOON_ENV[1] = { 0.0f };\n\n")
        f.write("#define TOON_CAPTION_N %d\n" % len(caps))
        f.write("static const ToonCaption TOON_CAPTION[%d] = {\n" % len(caps))
        for text, t0, t1 in caps:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'"), max(0.0, t0), t1))
        f.write("};\n\n#endif\n")

    # ---- audio: voice, street bed, a small sound on every beat, and a quiet motif under it
    n = int((total + 0.4) * RATE)
    bus = np.zeros(n, dtype=np.float32)
    bus[: len(voice)] += voice[: n]
    tt = np.arange(n) / RATE
    rng = np.random.default_rng(7)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    noise = rng.standard_normal(n).astype(np.float32)
    bed = np.convolve(noise, np.ones(600, dtype=np.float32) / 600.0, mode="same")
    bed = bed * (0.055 + 0.020 * np.sin(2 * np.pi * 0.07 * tt)).astype(np.float32)
    bed += 0.010 * np.sin(2 * np.pi * 58.0 * tt).astype(np.float32)

    motif = [220.0, 277.18, 329.63, 277.18]
    for i in range(int(total / 1.6) + 1):
        f0 = motif[i % len(motif)]
        ln = int(1.5 * RATE); t = np.arange(ln) / RATE
        env = np.minimum(1.0, t * 8.0) * np.exp(-t * 1.6)
        tone = np.sin(2 * np.pi * f0 * t) + 0.35 * np.sin(2 * np.pi * 2 * f0 * t)
        add((0.035 * env * tone).astype(np.float32), i * 1.6)

    for b in beats:
        name = b["name"]
        if name == "establish":
            add(sfx_whoosh(dur=0.9, amp=0.10), b["start"])
            add(sfx_pop(), b["start"] + 0.15)
        elif name in ("car", "lap"):
            add(sfx_car(), b["start"] - 0.1)
        elif name == "stand":
            add(sfx_pop(f0=520.0, amp=0.12), b["start"] + 0.05)
        elif name in ("row", "smile"):
            for k in range(4):
                add(sfx_pop(f0=700.0 + 90.0 * k, amp=0.07), b["start"] + 0.10 + 0.13 * k)
        elif name == "count":
            add(sfx_gasp(), b["start"] + 0.10)
            add(sfx_pop(f0=1200.0, f1=420.0, amp=0.18), b["start"] + 0.55)
        elif name == "step":
            add(sfx_whoosh(dur=0.7, amp=0.12, seed=9), b["start"] + 0.20)
        elif name == "road":
            add(sfx_boom(), b["start"] + 0.05)
        elif name in ("sys1", "sys2", "sys3"):
            for k in range(3):
                add(sfx_pop(f0=1500.0, f1=900.0, dur=0.05, amp=0.05), b["start"] + 0.08 + 0.09 * k)
        elif name == "unreg":
            add(sfx_boom(f=44.0, amp=0.26), b["start"])
            add(sfx_gasp(amp=0.12, seed=13), b["start"] + 0.3)
        elif name == "me":
            add(sfx_boom(f=38.0, dur=1.4, amp=0.28), b["start"])
        elif name == "empty":
            add(sfx_whoosh(dur=1.1, amp=0.09, seed=17), b["start"])
        elif name == "new":
            add(sfx_pop(f0=660.0, f1=990.0, dur=0.14, amp=0.20), b["start"] + 0.1)
            add(sfx_pop(f0=990.0, f1=1320.0, dur=0.10, amp=0.12), b["start"] + 0.26)
        if b["fx"]:
            add(sfx_gasp(dur=0.5, amp=0.11, seed=21), b["start"])
            add(sfx_boom(f=70.0, dur=0.4, amp=0.16), b["start"])

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.6 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.35, 1.0)
    mix = bus * 0.92 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    # not mix.wav: the host writes its cue track to argv[2], which is where a render would land on this file
    write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix ** 2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")

    if build:
        print(sh(f"cd {ROOT} && make -s short 2>&1 | tail -25"))


if __name__ == "__main__":
    main()
