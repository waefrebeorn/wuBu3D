#!/usr/bin/env python3
"""film4_build.py — "Why Trains Are Four Feet Eight and a Half Inches Apart" (docs/FILM4_GAUGE.md).

The house rule for this lane: the myth is the hook, the mechanism is the film. Everything asserted here was
checked — 1,435 mm standard gauge; Snopes rates the Roman-chariot lineage "Mixture" (similar width, not
inheritance); Britain's Gauge Act 1846; and US standardisation owed as much to the North winning the Civil War as
to English example.

Reuses why_build's synthesiser, aligner and I/O.
"""
import asyncio
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import why_build as W

ROOT = os.path.dirname(HERE)
TMP = "/tmp/film4"
FPS, FOV, W_, H_ = 30, 58.0, 540, 960
RATE = 48000
VOICE = "en-US-GuyNeural"
os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "Four feet, eight and a half inches. "
    "That is the gap between the rails of almost every railway on earth. "
    "The story says it comes from Roman chariots. "
    "The width is similar. The lineage is not. "
    "It comes from coal wagons in Northumberland. "
    "George Stephenson built his lines to the width of the tramways he learned on. "
    "In 1846, Parliament made that width the law. "
    "America bought English engines, and the English width came with them. "
    "Then America had a civil war, and the winning side's width became the country's. "
    "A gauge is not a detail. Two of them is a border. "
    "So: not chariots. Coal carts, a law, and a war."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
FAR = (40.0, 0.0, 40.0)


def b(text, name, cam, look, set_="RAIL", a=(FAR, 0.0), pa="STAND", tag_a="", panel="", fx=0,
      lamp=1, tx=8, two=0):
    return dict(text=text, name=name, set=set_, cam=cam, look=look, a=a, b=(FAR, 0.0), pa=pa, pb="STAND",
                tag_a=tag_a, tag_b="", panel=panel, fx=fx, lamp=lamp, tx=tx, two=two,
                tag_c=None, tagc=(0.0, 0.0, 0.0), car_x=-999.0, stand_on=1)


BEATS = [
    b("Four feet, eight and a half inches.", "gauge",
      (1.10, 1.30, 4.60), (1.90, 1.20, 1.10), lamp=1, tx=6,
      a=(NARR, 1.10), pa="POINT", tag_a="1435 mm"),
    b("That is the gap between the rails of almost every railway on earth.", "earth",
      (1.40, 1.40, 7.20), (1.90, 1.10, 1.10), lamp=1, tx=12, a=(NARR, 1.10), pa="TALK"),
    b("The story says it comes from Roman chariots.", "myth",
      (1.40, 1.40, 5.20), (3.00, 1.10, -1.20), lamp=1, tx=14, tag_a="ROMAN CHARIOTS?"),
    b("The width is similar. The lineage is not.", "mixture",
      (0.20, 1.35, 5.60), (2.20, 1.00, -1.20), lamp=1, tx=-8, panel="CLAIM: MIXTURE|WIDTH: SIMILAR|LINEAGE: NO"),
    b("It comes from coal wagons in Northumberland.", "coal",
      (-2.60, 1.35, 6.40), (1.80, 1.20, -0.60), lamp=1, tx=4),
    b("George Stephenson built his lines to the width of the tramways he learned on.", "stephenson",
      (0.60, 1.45, 5.80), (2.60, 1.30, -0.80), lamp=1, tx=10,
      a=((1.90, 0.0, 1.10), -0.60), pa="POINT", tag_a="G. STEPHENSON"),
    b("In 1846, Parliament made that width the law.", "act",
      (0.40, 1.40, 6.00), (2.40, 1.10, -1.00), lamp=1, tx=-6, panel="GAUGE ACT|1846|NARROW GAUGE WINS"),
    b("America bought English engines, and the English width came with them.", "america",
      (1.20, 1.30, 6.60), (1.60, 0.80, -1.20), lamp=1, tx=0),
    b("Then America had a civil war, and the winning side's width became the country's.", "war",
      (-1.80, 1.40, 7.60), (0.40, 1.20, -0.40), lamp=1, tx=2, two=1),
    b("A gauge is not a detail. Two of them is a border.", "border",
      (0.00, 1.30, 6.00), (2.40, 0.90, -1.00), lamp=1, tx=12, panel="BREAK OF GAUGE|TRANSFER|DELAY"),
    b("So: not chariots. Coal carts, a law, and a war.", "end",
      (1.60, 1.55, 6.20), (2.20, 1.10, -1.20), lamp=2, tx=-4),
]


def main():
    W.TMP = TMP
    mp3 = f"{TMP}/vo.mp3"
    if not os.path.exists(mp3):
        asyncio.run(W.say(NARRATION, mp3))
    W.sh(f"ffmpeg -v error -y -i {mp3} -ac 1 -ar {RATE} {TMP}/vo.wav")
    x = W.read_wav(f"{TMP}/vo.wav")
    a = np.abs(x)
    loud = np.where(a > 0.02)[0]
    if len(loud):
        x = x[max(0, loud[0] - int(0.05 * RATE)): min(len(x), loud[-1] + int(0.12 * RATE))]
    x = x * (0.88 / (float(np.abs(x).max()) or 1.0))
    W.write_wav(f"{TMP}/vo.wav", x)
    voice = x
    print(f"voice: {len(voice)/RATE:.2f}s, {len(NARRATION.split())} words")

    wpath = f"{TMP}/words.json"
    if os.path.exists(wpath):
        words = json.load(open(wpath))
    else:
        from faster_whisper import WhisperModel
        m = WhisperModel("small.en", device="cpu", compute_type="int8")
        segs, _ = m.transcribe(f"{TMP}/vo.wav", word_timestamps=True, language="en", vad_filter=False, beam_size=1)
        words = [{"w": w.word.strip(), "t0": float(w.start), "t1": float(w.end)} for s in segs for w in (s.words or [])]
        json.dump(words, open(wpath, "w"))

    import math as _m
    CLOSE = {"gauge", "myth", "coal", "war", "end"}
    # the presenter stands by the track in this set; if a beat authored no actor, he is the actor
    for bb in BEATS:
        if bb["a"][0][0] > 35.0:
            bb["a"] = ((1.90, 0.0, 1.10), bb["a"][1])
            bb["pa"] = bb["pa"] if bb["pa"] != "STAND" else "TALK"
        ax_, az_ = bb["a"][0][0], bb["a"][0][2]
        frac = 0.60 if bb["name"] in CLOSE else 0.34
        d = 1.92 / (2.0 * _m.tan(_m.radians(FOV) / 2.0) * frac)
        az = _m.atan2(bb["cam"][0] - ax_, bb["cam"][2] - az_)
        bb["cam"] = (ax_ + _m.sin(az) * d, 1.55, az_ + _m.cos(az) * d)
        bb["look"] = (ax_, 1.26, az_)

    beats = W.align_beats(BEATS, words)
    for i, bb in enumerate(beats):
        bb["start"] = 0.0 if i == 0 else bb["t0"] - 0.18
        bb["end"] = (beats[i + 1]["t0"] - 0.18) if i + 1 < len(beats) else (bb["t1"] + 1.30)
    for i, bb in enumerate(beats):
        if i > 0:
            bb["start"] = max(bb["start"], beats[i - 1]["start"] + 0.45)
        bb["end"] = max(bb["end"], bb["start"] + 0.45)
    total = beats[-1]["end"]

    caps = []
    for bb in beats:
        auth = [w.strip(",.:;") for w in bb["text"].split() if W.norm(w)]
        ws = words[bb["wi"]: bb["wi"] + bb["wn"]]
        if len(ws) == len(auth):
            times = [(w["t0"], w["t1"]) for w in ws]
        else:
            span = max(0.05, bb["t1"] - bb["t0"])
            times = [(bb["t0"] + span * i / len(auth), bb["t0"] + span * (i + 1) / len(auth)) for i in range(len(auth))]
        # ONE WORD PER CAPTION, ref19's grammar (docs/REF19_STUDY.md): a single word reads as a label on the
        # image, and nothing can be read ahead. Two-word chunks are the story lane's device, not this one.
        for w, t in zip(auth, times):
            if w.upper() not in ("A", "AN", "THE"):
                caps.append((w.upper(), t[0], t[1]))
    last = 0.0
    for i, (txt, aa, bb2) in enumerate(caps):
        aa = max(aa, last)
        bb2 = max(bb2, aa + 0.18)
        caps[i] = (txt, aa, bb2)
        last = bb2

    with open(os.path.join(HERE, "film4_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film4_build.py — do not edit. */\n#ifndef FILM4_SCRIPT_H\n#define FILM4_SCRIPT_H\n\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W_}\n#define TOON_H {H_}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n    int lamp, train_x10, train_two;\n"
                "    const char *tag_c;\n    float tagc[3];\n    float car_x;\n    int stand_on;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for bb in beats:
            a_, ayaw = bb["a"]
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, 0.760f, '
                    '"%s", "%s", "%s", %d, %d, %d, %d, "%s", {%.3ff,%.3ff,%.3ff}, %.3ff, %d },\n' % (
                        SETS[bb["set"]], bb["end"] - bb["start"],
                        bb["cam"][0], bb["cam"][1], bb["cam"][2], bb["look"][0], bb["look"][1], bb["look"][2], FOV,
                        a_[0], a_[2], a_[0], a_[2], ayaw,
                        FAR[0], FAR[2], 0.0,
                        POSES[bb["pa"]], POSES[bb["pb"]], 0,
                        0.85, 14.0,
                        bb["tag_a"], bb["tag_b"], bb["panel"], bb["fx"],
                        bb["lamp"], bb["tx"], bb["two"], bb["tag_c"] or "", *bb["tagc"], bb["car_x"], bb["stand_on"]))
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 0 } };\n")
        f.write("static const float TOON_ENV[1] = { 0.0f };\n\n")
        f.write("#define TOON_CAPTION_N %d\n" % len(caps))
        f.write("static const ToonCaption TOON_CAPTION[%d] = {\n" % len(caps))
        for text, t0, t1 in caps:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'"), max(0.0, t0), t1))
        f.write("};\n\n#endif\n")

    n = int((total + 0.4) * RATE)
    bus = np.zeros(n, dtype=np.float32)
    bus[: len(voice)] += voice[: n]
    tt = np.arange(n) / RATE
    rng = np.random.default_rng(33)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = bed * (0.05 + 0.02 * np.sin(2 * np.pi * 0.05 * tt)).astype(np.float32)
    for i in range(int(total / 3.0) + 1):
        f0 = [73.42, 87.31, 98.0, 65.41][i % 4]
        ln = int(2.8 * RATE); t = np.arange(ln) / RATE
        env = np.minimum(1.0, t * 2.5) * np.exp(-t * 0.9)
        add((0.028 * env * np.sin(2 * np.pi * f0 * t)).astype(np.float32), i * 3.0)

    for bb in beats:
        nm = bb["name"]
        if nm in ("gauge", "earth"):
            add(W.sfx_rumble(dur=2.0, amp=0.10), bb["start"])
        elif nm in ("myth", "mixture"):
            add(W.sfx_clank(amp=0.11, f=640.0), bb["start"] + 0.2)
        elif nm == "coal" or nm == "stephenson":
            add(W.sfx_rumble(dur=1.6, amp=0.09), bb["start"])
        elif nm == "act":
            add(W.sfx_clank(amp=0.12, f=880.0), bb["start"] + 0.15)
        elif nm == "war":
            add(W.sfx_crash(dur=0.8, amp=0.22), bb["start"] + 0.4)
        elif nm == "border":
            add(W.sfx_tick(f=1500.0, amp=0.09), bb["start"] + 0.2)
        elif nm == "end":
            add(W.sfx_horn(), bb["start"] + 0.1)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
