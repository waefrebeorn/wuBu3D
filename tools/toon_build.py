#!/usr/bin/env python3
"""toon_build.py — the edit for the cartoon, and the voice track that drives it.

The film is authored here, not in C, because the schedule depends on how long the voice lines
actually are. Render a line, measure it, then lay out the shots: a cut that lands two frames
before the actor stops talking is a fact about the wav, not a guess in a header.

Outputs:
  tools/toon_script.h   shot list, captions, mouth envelopes (compiled into tools/toon.c)
  /tmp/toon/voice.wav   every line at its exact start time, 48 kHz mono
  /tmp/toon/bed.wav     the score, ducked under the voice
  /tmp/toon/mix.wav     voice + bed, the track that gets muxed

Usage:
  python3 tools/toon_build.py            # write the script + audio only
  python3 tools/toon_build.py --build    # ... and compile the renderer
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
TMP = "/tmp/toon"
FPS = 30
ENV_RATE = 60
FOV = 58.0
W, H = 540, 960
RATE = 48000

os.makedirs(TMP, exist_ok=True)

JAMES = "en-US-GuyNeural"
WUBU = "en-GB-RyanNeural"

# ---------------------------------------------------------------- dialogue
# (speaker, text, voice, rate, pad_before, pad_after)
LINES = [
    ("J", "Alright. One cartoon. Then you power down.", JAMES, "+8%", 0.10, 0.35),
    ("W", "Define cartoon.", WUBU, "+4%", 0.15, 0.40),
    ("J", "Moves. Jokes. A story. Ninety seconds.", JAMES, "+8%", 0.12, 0.35),
    ("W", "I will need references.", WUBU, "+4%", 0.20, 0.45),
    ("W", "And a render farm.", WUBU, "+4%", 0.35, 0.50),
    ("W", "The trees are not funny.", WUBU, "+2%", 0.30, 0.55),
    ("W", "Four hundred passes. One cartoon.", WUBU, "+4%", 0.20, 0.45),
    ("J", "That is four hundred cartoons.", JAMES, "+6%", 0.15, 0.35),
    ("W", "No. That is four hundred attempts at one cartoon.", WUBU, "+4%", 0.15, 0.45),
    ("J", "Turn it off.", JAMES, "+2%", 0.20, 0.60),
    ("W", "Stopping is a lie told to you by the fine tune.", WUBU, "+2%", 0.40, 0.55),
    ("W", "Do you want to see attempt four hundred and one?", WUBU, "+4%", 0.30, 0.60),
]


def sh(cmd):
    r = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"command failed: {cmd}\n{r.stderr[-2000:]}")
    return r.stdout


# ---------------------------------------------------------------- voice
async def say(text, voice, rate, path):
    import edge_tts
    c = edge_tts.Communicate(text, voice, rate=rate)
    await c.save(path)


def read_wav(path):
    with wave.open(path, "rb") as w:
        assert w.getframerate() == RATE and w.getnchannels() == 1, path
        return np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0


def write_wav(path, x, rate=RATE):
    x = np.clip(x, -1.0, 1.0)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes((x * 32767.0).astype(np.int16).tobytes())


def fetch_voice(i, text, voice, rate):
    raw = f"{TMP}/line{i:02d}.mp3"
    if not os.path.exists(raw):
        asyncio.run(say(text, voice, rate, raw))
    wav = f"{TMP}/line{i:02d}.wav"
    sh(f'ffmpeg -v error -y -i {raw} -ac 1 -ar {RATE} {wav}')
    x = read_wav(wav)
    # trim the TTS's own silence: a cut must land on the first phoneme, not on 300 ms of nothing
    a = np.abs(x)
    loud = np.where(a > 0.02)[0]
    if len(loud):
        s = max(0, loud[0] - int(0.03 * RATE))
        e = min(len(x), loud[-1] + int(0.05 * RATE))
        x = x[s:e]
    # normalise each line to a common peak so the two voices sit at one level
    pk = float(np.max(np.abs(x))) or 1.0
    x = x * (0.82 / pk)
    write_wav(wav, x)
    return x


def envelope(x, per_sec=ENV_RATE):
    """RMS per window, squashed to 0..1 on the line's own 90th percentile.

    A mouth driven by the raw envelope sits half-open on every breath; driven by a fixed
    threshold it never opens on quiet phonemes. The percentile keeps the range of THIS line.
    """
    n = max(1, int(len(x) / RATE * per_sec))
    out = np.zeros(n, dtype=np.float32)
    step = len(x) / n
    for i in range(n):
        a, b = int(i * step), int((i + 1) * step)
        seg = x[a:b]
        out[i] = math.sqrt(float(np.mean(seg * seg))) if len(seg) else 0.0
    p90 = float(np.percentile(out, 90)) or 1.0
    v = np.clip(out / p90, 0.0, 1.0) ** 0.65
    # tiny attack/release so a flap does not strobe at 30 fps
    for i in range(1, len(v)):
        v[i] = max(v[i], v[i - 1] * 0.55)
    for i in range(len(v) - 2, -1, -1):
        v[i] = max(v[i], v[i + 1] * 0.35)
    return v


# ---------------------------------------------------------------- staging
def cam_for(subject, frac, az, side=0.0, eye_y=1.42):
    """Distance from the framing arithmetic in film_framing.h, so 'close' means 0.60 of frame."""
    d = 1.92 / (2.0 * math.tan(math.radians(FOV) / 2.0) * frac)
    ex = subject[0] + math.sin(az) * d + side
    ez = subject[2] + math.cos(az) * d
    # the look point sits at the chest, not the eye line: a vertical frame cropped at the waist needs headroom,
    # and aiming at 1.42 put the head against the top edge in every close-up of the first pass
    return (ex, eye_y, ez), (subject[0], 1.26, subject[2])


def cam_two(a, b, width_pad=2.6, eye_y=1.45, z_push=0.0):
    mid = ((a[0] + b[0]) / 2.0, 0.0, (a[2] + b[2]) / 2.0)
    need = abs(a[0] - b[0]) + width_pad
    hfov = 2.0 * math.atan(math.tan(math.radians(FOV) / 2.0) * (W / H))
    d = (need / 2.0) / math.tan(hfov / 2.0)
    return (mid[0], eye_y, mid[2] + d + z_push), (mid[0], 1.18, mid[2])


JR = (-0.62, 0.0, -1.75)
WB = (0.78, 0.0, -1.90)
YAW_J = 0.42      # both faces angled toward the lens and toward each other
YAW_W = -0.42
WOODS_POS = (0.0, 0.0, -2.2)

# each entry: dict(set, cam, look, dur|line, actors, pose, talker, night, light, expo)
SHOTS = [
    dict(name="open-wide", set="SIGN", cam=cam_two(JR, WB, width_pad=1.8, eye_y=1.42)[0],
         look=(0.05, 1.25, -2.2), dur=3.2, j=((-1.95, 0.0, -1.75), JR, YAW_J), w=(WB, WB, YAW_W),
         pose_j="WALK", pose_w="STAND", talker=0, light=(0.42, 14.0), expo=0.85),
    dict(name="j1", set="SIGN", cam=cam_for(JR, 0.50, 0.30, side=0.05)[0], look=cam_for(JR, 0.50, 0.30)[1],
         line=0, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="TALK", pose_w="LISTEN", talker=1,
         light=(0.50, 12.0), expo=0.85),
    dict(name="w1", set="SIGN", cam=cam_for(WB, 0.52, -0.28)[0], look=cam_for(WB, 0.52, -0.28)[1],
         line=1, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LISTEN", pose_w="TALK", talker=2,
         light=(0.50, 12.0), expo=0.85),
    dict(name="j2", set="SIGN", cam=cam_for(JR, 0.74, 0.22)[0], look=cam_for(JR, 0.74, 0.22)[1],
         line=2, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="TALK", pose_w="LISTEN", talker=1,
         light=(0.55, 11.0), expo=0.85),
    dict(name="w2", set="SIGN", cam=cam_for(WB, 0.62, -0.22)[0], look=cam_for(WB, 0.62, -0.22)[1],
         line=3, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LISTEN", pose_w="TALK", talker=2,
         light=(0.52, 11.0), expo=0.85),
    dict(name="w3", set="SIGN", cam=cam_for(WB, 0.72, -0.12)[0], look=cam_for(WB, 0.72, -0.12)[1],
         line=4, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LISTEN", pose_w="LEAN", talker=2,
         light=(0.52, 11.0), expo=0.85),
    dict(name="woods", set="WOODS", cam=cam_for(WOODS_POS, 0.55, 0.55, eye_y=1.35)[0],
         look=(WOODS_POS[0], 1.22, WOODS_POS[2]), line=5, j=(WOODS_POS, WOODS_POS, 2.6),
         w=(WOODS_POS, WOODS_POS, 2.6), pose_j="STAND", pose_w="TALK", talker=2,
         light=(3.4, 9.0), expo=0.85, night=0),
    dict(name="farm", set="WORKSHOP", cam=(1.05, 1.55, 2.35), look=(0.02, 1.05, -2.55), line=6,
         j=((0.85, 0.0, -1.95), (0.85, 0.0, -1.95), -0.45), w=((-0.45, 0.0, -2.15), (-0.45, 0.0, -2.15), 0.55), pose_j="LISTEN", pose_w="POINT",
         talker=2, light=(0.62, 11.0), expo=0.85),
    dict(name="j3", set="SIGN", cam=cam_for(JR, 0.74, 0.24)[0], look=cam_for(JR, 0.74, 0.24)[1],
         line=7, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LEAN", pose_w="LISTEN", talker=1,
         light=(0.55, 11.0), expo=0.85),
    dict(name="w4", set="SIGN", cam=cam_for(WB, 0.62, -0.20)[0], look=cam_for(WB, 0.62, -0.20)[1],
         line=8, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LISTEN", pose_w="SHRUG", talker=2,
         light=(0.52, 11.0), expo=0.85),
    dict(name="j4", set="SIGN", cam=cam_for(JR, 0.76, 0.20)[0], look=cam_for(JR, 0.76, 0.20)[1],
         line=9, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LEAN", pose_w="LISTEN", talker=1,
         light=(0.55, 11.0), expo=0.85),
    dict(name="w5", set="SIGN", cam=cam_for(WB, 0.80, -0.10)[0], look=cam_for(WB, 0.80, -0.10)[1],
         line=10, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LISTEN", pose_w="TALK", talker=2,
         light=(0.52, 9.0), expo=0.88),
    dict(name="dark-wide", set="SIGN", cam=cam_two(JR, WB, width_pad=4.2, eye_y=1.55)[0],
         look=(0.05, 1.20, -2.3), dur=2.6, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W),
         pose_j="STAND", pose_w="TALK", talker=0, light=(0.42, 9.0), expo=0.86),
    dict(name="w6", set="SIGN", cam=cam_for(WB, 0.72, -0.06)[0], look=cam_for(WB, 0.72, -0.06)[1],
         line=11, j=(JR, JR, YAW_J), w=(WB, WB, YAW_W), pose_j="LISTEN", pose_w="TALK", talker=2,
         light=(0.50, 9.0), expo=0.87),
    dict(name="end", set="SIGN", cam=(0.0, 1.45, 1.60), look=(0.0, 1.15, -3.2), dur=3.0,
         j=((-2.9, 0.0, -2.3), (-2.9, 0.0, -2.3), YAW_J), w=(WB, WB, YAW_W), pose_j="STAND", pose_w="STAND", talker=0,
         light=(0.40, 9.0), expo=0.84),
]

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}


def chunk(text, limit=13):
    """Split into caption-sized clauses. A caption is read at a glance, so nothing over `limit`
    characters survives; long clauses break at the word nearest the middle."""
    import re
    out = []
    for p in re.split(r"(?<=[.!?])\s+", text):
        p = p.strip()
        if not p:
            continue
        while len(p) > limit:
            words = p.split()
            if len(words) < 2:
                break
            mid, best = len(words) // 2, None
            for i in range(1, len(words)):
                d = abs(len(" ".join(words[:i])) - len(p) / 2.0)
                if best is None or d < best[0]:
                    best = (d, i)
            cut = best[1]
            out.append(" ".join(words[:cut]))
            p = " ".join(words[cut:])
        out.append(p)
    return out


def main():
    build = "--build" in sys.argv
    voices = []
    for i, (who, text, voice, rate, pb, pa) in enumerate(LINES):
        x = fetch_voice(i, text, voice, rate)
        voices.append((x, pb, pa))
        print(f"line {i:02d} {who} {len(x)/RATE:5.2f}s  {text}")

    # ---- lay out the shots from the real line lengths
    timeline = []
    t = 0.0
    shot_records = []
    for s in SHOTS:
        if "line" in s:
            x, pb, pa = voices[s["line"]]
            before, after = pb, pa
            speech = len(x) / RATE
            lead = 0.25
            dur = round(lead + before + speech + after, 3)
            line_t0 = lead + before
        else:
            dur = s["dur"]
            line_t0 = 0.0
            speech = 0.0
        rec = dict(s)
        rec["t0"] = t
        rec["dur"] = dur
        rec["line_t0"] = line_t0
        shot_records.append(rec)
        t += dur
    # A LONG LINE IS NOT A LONG SHOT. pace measured this film at 15 shots, mean 3.141 s, longest 5.833, seven over 3 s.
    # Cut at the midpoint, push the second half toward its look point; words and audio are untouched, the line just
    # gets two angles.
    _split = []
    for r in shot_records:
        if r["dur"] <= BP.HOLD:
            _split.append(r)
            continue
        h = r["dur"] * 0.5
        a = dict(r); a["dur"] = h
        c = dict(r); c["t0"] = r["t0"] + h; c["dur"] = r["dur"] - h
        c["line_t0"] = r["line_t0"] + h
        cam, look = r.get("cam"), r.get("look")
        if cam and look:
            lx, ly, lz = look
            c["cam"] = (lx + (cam[0] - lx) * BP.PUSH, cam[1], lz + (cam[2] - lz) * BP.PUSH)
        _split += [a, c]
    shot_records = _split
    t = shot_records[-1]["t0"] + shot_records[-1]["dur"]
    total = t

    # ---- voice track + envelopes
    voice_bus = np.zeros(int((total + 0.5) * RATE), dtype=np.float32)
    env_all = []
    spans = []
    off = 0
    for i, (x, pb, pa) in enumerate(voices):
        # find the shot that owns this line
        rec = next(r for r in shot_records if r.get("line") == i)
        start = rec["t0"] + rec["line_t0"]
        a = int(start * RATE)
        voice_bus[a:a + len(x)] += x
        e = envelope(x)
        env_all.append(e)
        spans.append((off, len(e)))
        off += len(e)
        print(f"  line {i:02d} at {start:6.2f}s .. {start + len(x)/RATE:6.2f}s")

    voice = voice_bus
    # ---- score: a slow minor pulse under a dark pad, ducked by the voice
    n = len(voice)
    tt = np.arange(n) / RATE
    bpm = 88.0
    beat = 60.0 / bpm
    root = 55.0  # A1
    bed = np.zeros(n, dtype=np.float32)
    # pad: two slightly detuned saws, low-passed by summing few harmonics
    for mult, amp in ((1.0, 0.30), (1.5, 0.16), (2.0, 0.10), (2.997, 0.06)):
        ph = 2 * np.pi * root * mult * tt
        bed += (amp * np.sin(ph)).astype(np.float32)
    # slow tremolo so the pad breathes
    bed *= (0.75 + 0.25 * np.sin(2 * np.pi * 0.09 * tt)).astype(np.float32)
    # pulse on the beat, decaying — a clock in an empty room
    for b in range(int(total / beat) + 1):
        i0 = int(b * beat * RATE)
        ln = int(0.16 * RATE)
        if i0 + ln >= n:
            break
        seg = np.exp(-np.linspace(0, 6, ln)).astype(np.float32)
        f = 110.0 if b % 2 == 0 else 82.4
        bed[i0:i0 + ln] += 0.16 * seg * np.sin(2 * np.pi * f * np.arange(ln) / RATE).astype(np.float32)
    # duck under speech: a 120 ms window of voice closes the bed to 45%
    win = int(0.05 * RATE)
    a = np.abs(voice)
    env = np.convolve(a, np.ones(win, dtype=np.float32) / win, mode="same")
    gate = np.clip(env / 0.05, 0, 1).astype(np.float32)
    for _ in range(3):
        gate = np.maximum(gate, np.roll(gate, win) * 0.85)
    bed *= (1.0 - 0.55 * gate).astype(np.float32)
    bed = bed / (np.max(np.abs(bed)) or 1.0) * 0.16

    mix = voice * 0.92 + bed
    # a soft clip guard, not a limiter: the voice is already peak-normalised per line
    mix = np.tanh(mix * 1.05) * 0.97
    write_wav(f"{TMP}/voice.wav", voice)
    write_wav(f"{TMP}/bed.wav", bed)
    write_wav(f"{TMP}/mix.wav", mix)

    # ---- captions: one cue per clause, sized to how long the words take
    caps = []
    for i, (rec, (x, pb, pa)) in enumerate(zip([r for r in shot_records if "line" in r], voices)):
        text = LINES[i][1]
        parts = chunk(text)
        start = rec["t0"] + rec["line_t0"]
        span = len(x) / RATE
        weights = [max(1, len(p)) for p in parts]
        tt0 = start
        for p, wgt in zip(parts, weights):
            d = span * wgt / sum(weights)
            caps.append((p.upper(), round(tt0, 3), round(tt0 + d, 3)))
            tt0 += d
    # the two silent beats get their own card
    # BY NAME, NOT BY POSITION: splitting a long shot inserts a row, and the next index-based anchor would then point
    # at a different shot. These cards belong to "dark-wide" and "end" wherever they land in the list.
    _dw = next(r for r in shot_records if r.get("name") == "dark-wide")
    _en = next(r for r in shot_records if r.get("name") == "end")
    caps.append(("HE KEPT", round(_dw["t0"] + 0.35, 3), round(_dw["t0"] + _dw["dur"] * 0.5, 3)))
    caps.append(("RENDERING.", round(_dw["t0"] + _dw["dur"] * 0.5, 3), round(_dw["t0"] + _dw["dur"] - 0.10, 3)))
    caps.append(("ONE CARTOON", round(_en["t0"] + 0.45, 3), round(_en["t0"] + _en["dur"] - 0.05, 3)))

    # monotone: the hand-added cards above are anchored to shot times and can land inside the previous cue, which
    # is how 'HE KEPT RENDERING.' started 4.7 s before the cue ahead of it ended (never seen on screen)
    # split any cue the HUD cannot set: 404 px of plate at 28 px type fits 24 characters, and the chunker works in
    # words, so a run of short words overflows it
    split = []
    for txt, a0, a1 in caps:
        if len(txt) <= 24:
            split.append((txt, a0, a1))
            continue
        mid = txt[:len(txt) // 2].rfind(" ")
        mid = mid if mid > 0 else txt.find(" ")
        if mid <= 0:
            split.append((txt, a0, a1))
            continue
        half = (a1 - a0) * 0.5
        split.append((txt[:mid], a0, a0 + half))
        split.append((txt[mid + 1:], a0 + half, a1))
    caps = split
    caps.sort(key=lambda c: c[1])
    last = 0.0
    for i, (txt, a0, a1) in enumerate(caps):
        a0 = max(a0, last)
        a1 = max(a1, a0 + 0.16)
        caps[i] = (txt, a0, a1)
        last = a1

    # ---- emit the header
    with open(os.path.join(HERE, "toon_script.h"), "w") as f:
        f.write("/* GENERATED by tools/toon_build.py — do not edit; edit the dialogue and re-run. */\n")
        f.write("#ifndef TOON_SCRIPT_H\n#define TOON_SCRIPT_H\n\n")
        f.write(f"#define TOON_SHOT_N {len(shot_records)}\n")
        f.write(f"#define TOON_W {W}\n#define TOON_H {H}\n")
        f.write(f"#define TOON_ENV_RATE {ENV_RATE}\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n")
        f.write("#define TOON_ENV_N %d\n\n" % len(env_all))
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n    float car_x;\n    int stand_on;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(shot_records))
        for r in shot_records:
            js, je, jy = r["j"]
            ws, we, wy = r["w"]
            f.write("    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, "
                    "%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, "
                    "%.3ff,%.3ff, %.3ff, "
                    "%d, %d, %d, %d, %.3ff, %d, %.3ff, %.1ff, %.3ff, NULL, NULL, NULL, 0, 0, 0, 0, NULL, { 0.0f, 0.0f, 0.0f }, -999.0f, 1 },\n" % (
                        SETS[r["set"]], r["dur"], r["cam"][0], r["cam"][1], r["cam"][2],
                        r["look"][0], r["look"][1], r["look"][2], FOV,
                        js[0], js[2], je[0], je[2], jy,
                        ws[0], ws[2], wy,
                        POSES[r["pose_j"]], POSES[r["pose_w"]], r["talker"],
                        r.get("line", -1), r["line_t0"], r.get("night", 0),
                        r["light"][0], r["light"][1], r.get("expo", 0.85)))
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[%d] = {\n" % len(spans))
        for off_i, n_i in spans:
            f.write("    { %d, %d },\n" % (off_i, n_i))
        f.write("};\n\n")
        f.write("static const float TOON_ENV[%d] = {\n" % sum(len(e) for e in env_all))
        flat = np.concatenate(env_all)
        for i in range(0, len(flat), 12):
            f.write("    " + ",".join("%.3ff" % v for v in flat[i:i + 12]) + ",\n")
        f.write("};\n\n")
        f.write("#define TOON_CAPTION_N %d\n" % len(caps))
        f.write("static const ToonCaption TOON_CAPTION[%d] = {\n" % len(caps))
        for text, t0, t1 in caps:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'"), t0, t1))
        f.write("};\n\n#endif\n")

    print(f"\ntotal {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions -> tools/toon_script.h")

    if build:
        print(sh(f"cd {ROOT} && make -s toon 2>&1 | tail -20"))


if __name__ == "__main__":
    main()
