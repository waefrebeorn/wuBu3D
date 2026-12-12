#!/usr/bin/env python3
"""film7_build.py — "Why Fire Hydrants Are Different Colours" (docs/FILM7_HYDRANT.md).

The hydrant carries two independent colour codes, so the set takes two parameters: film_set_hydrant(body, cap).
Bodies: 0 chrome yellow (municipal), 1 red (private), 2 violet (non-potable), 3 bare.
Caps:   0 blue (AA >=1500 gpm), 1 green (A 1000-1499), 2 orange (B 500-999), 3 red (C <500).
Every number is NFPA 291 Table 5.1 via MTAS MTAS-1900 (reviewed 2026-07-17).
"""
import asyncio
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import why_build as W

TMP = "/tmp/film7"
FPS, FOV, W_, H_ = 30, 58.0, 540, 960
RATE = 48000
os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "A fire hydrant is not one colour. It is two. "
    "The body says whose water it is. "
    "Chrome yellow is the city's water. Red is a private main. Violet is not drinking water. "
    "The caps say something else. They say how much you will get. "
    "Blue is fifteen hundred gallons a minute, or more. "
    "Green is a thousand to fifteen hundred. Orange, five hundred to a thousand. Red caps, under five hundred. "
    "All of it measured with twenty psi still left in the main. "
    "Get that wrong, and up to half the hydrants in a city carry the wrong colour. "
    "Which is why the paint is reflective, and why the number is stencilled on. "
    "Two colours. One says whose. One says how much."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
HYD = (3.02, -1.12)          # where the set draws the hydrant


def b(text, name, pose="TALK", at=(2.00, -1.95), body=1, cap=3, panel="", tag_a="", car=-80.0, frac=0.40):
    return dict(text=text, name=name, pose=pose, at=at, body=body, cap=cap, panel=panel, tag_a=tag_a,
                car=car, frac=frac)


BEATS = [
    b("A fire hydrant is not one colour. It is two.", "two", "POINT", (2.05, -2.05), 1, 3,
      panel="TWO CODES|BODY + CAPS|NFPA 291"),
    b("The body says whose water it is.", "body", "TALK", (2.05, -2.05), 1, 3, tag_a="THE BODY"),
    b("Chrome yellow is the city's water.", "yellow", "POINT", (2.05, -2.05), 0, 3, tag_a="MUNICIPAL"),
    b("Red is a private main.", "red", "POINT", (2.05, -2.05), 1, 3, tag_a="PRIVATE"),
    b("Violet is not drinking water.", "violet", "POINT", (2.05, -2.05), 2, 3, tag_a="NON-POTABLE"),
    b("The caps say something else. They say how much you will get.", "caps", "POINT", (2.05, -2.05), 0, 0,
      tag_a="THE CAPS"),
    b("Blue is fifteen hundred gallons a minute, or more.", "blue", "POINT", (2.05, -2.05), 0, 0,
      panel="BLUE|CLASS AA|1500+ GPM"),
    b("Green is a thousand to fifteen hundred.", "green", "TALK", (2.05, -2.05), 0, 1,
      panel="GREEN|CLASS A|1000-1499"),
    b("Orange, five hundred to a thousand.", "orange", "TALK", (2.05, -2.05), 0, 2,
      panel="ORANGE|CLASS B|500-999"),
    b("Red caps, under five hundred.", "redcap", "TALK", (2.05, -2.05), 0, 3,
      panel="RED|CLASS C|UNDER 500"),
    b("All of it measured with twenty psi still left in the main.", "twenty", "TALK", (2.05, -2.05), 0, 0,
      panel="MEASURED AT|20 PSI|RESIDUAL"),
    b("Get that wrong, and up to half the hydrants in a city carry the wrong colour.", "half", "SHRUG",
      (2.05, -2.05), 0, 2, panel="GET IT WRONG|UP TO 50%|WRONG CLASS"),
    b("Which is why the paint is reflective, and why the number is stencilled on.", "night", "POINT",
      (2.05, -2.05), 0, 0, tag_a="REFLECTIVE"),
    b("Two colours. One says whose. One says how much.", "end", "POINT", (2.05, -2.05), 0, 0, frac=0.32),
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

    beats = W.align_beats(BEATS, words)
    for i, bb in enumerate(beats):
        bb["start"] = 0.0 if i == 0 else bb["t0"] - 0.16
        bb["end"] = (beats[i + 1]["t0"] - 0.16) if i + 1 < len(beats) else (bb["t1"] + 1.40)
    for i, bb in enumerate(beats):
        if i > 0:
            bb["start"] = max(bb["start"], beats[i - 1]["start"] + 0.40)
        bb["end"] = max(bb["end"], bb["start"] + 0.40)
    total = beats[-1]["end"]

    # Aim AT the hydrant: the first pass framed the midpoint between the narrator and the post, which put the
    # hydrant off the right edge — a film about hydrant colours with no hydrant in shot. Camera sits south-west
    # of it at 1.15 m so the body and the cap are both legible, and the narrator stands to its right.
    # Three set-ups cycled, not one constant camera: with a single framing the film is 50 seconds of the same
    # picture with the cap repainted, which is what the first cut was (docs/EDIT_SIGNATURE.md — the lane's mean
    # shot is 3.1-3.5 s because the picture changes, not only the caption).
    set_ups = [
        ((HYD[0] + 0.60, 1.46, HYD[1] + 2.70), (HYD[0] - 0.35, 0.60, HYD[1])),      # A three-quarter on the cap
        ((HYD[0] - 1.60, 0.95, HYD[1] + 1.30), (HYD[0], 0.55, HYD[1])),             # B low, from the kerb
        ((HYD[0] + 2.10, 1.85, HYD[1] + 0.90), (HYD[0] - 0.20, 0.70, HYD[1] - 0.20)),  # C from the far side
    ]
    for i, bb in enumerate(beats):
        cam, look = set_ups[i % 3]
        bb["at"] = (HYD[0] - 1.10, HYD[1] - 0.70)
        ax_, az_ = bb["at"]
        bb["cam"] = cam
        bb["look"] = look
        bb["ayaw"] = math.atan2(cam[0] - ax_, cam[2] - az_)

    caps = []
    for bb in beats:
        auth = [w.strip(",.:;?") for w in bb["text"].split() if W.norm(w)]
        ws = words[bb["wi"]: bb["wi"] + bb["wn"]]
        if len(ws) == len(auth):
            times = [(w["t0"], w["t1"]) for w in ws]
        else:
            span = max(0.05, bb["t1"] - bb["t0"])
            times = [(bb["t0"] + span * i / len(auth), bb["t0"] + span * (i + 1) / len(auth)) for i in range(len(auth))]
        for w, t in zip(auth, times):
            if w.upper() not in ("A", "AN", "THE"):
                caps.append((w.upper(), t[0], t[1]))
    last = 0.0
    for i, (txt, aa, bb2) in enumerate(caps):
        aa = max(aa, last)
        bb2 = max(bb2, aa + 0.16)
        caps[i] = (txt, aa, bb2)
        last = bb2

    with open(os.path.join(HERE, "film7_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film7_build.py — do not edit. */\n#ifndef FILM7_SCRIPT_H\n#define FILM7_SCRIPT_H\n")
        f.write("#define TOON_HAS_COVER 1\n#define TOON_HAS_HYDRANT 1\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W_}\n#define TOON_H {H_}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n"
                "    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n"
                "    float car_x;\n    int stand_on;\n    int cover_on;\n    int signmode;\n"
                "    int hy_body, hy_cap;\n    float want;\n    int crowd;\n    int post;\n    float key[3];\n    float fill[3];\n    float rim[3];\n    int bus_mode;\n    int head_frame;\n    float head_fill;\n    float bus_x;\n    float bus_z;\n    float ayaw1;\n    int dog_pose;\n    float dog_x, dog_z, dog_yaw;\n    float dog_wag, dog_pitch, dog_phase;\n    float grasp;\n    int mon_on;\n    int mon_state;\n    float mon_x, mon_z, mon_yaw;\n    float mon_tilt, mon_scale;\n    int kb_on;\n    float kb_x, kb_z, kb_yaw;\n    float kb_tilt, kb_press;\n    float kb_y;\n    float uw;\n    float puff;\n    float chart_on;\n    float gag_on;\n    int gag_n;\n    float cal_on;\n    float hud_on;\n    float hud_t0;\n    float hud_span;\n    float roll;\n    float flash;\n    float fg_on;\n    const char *loc;\n    float loc_t0;\n    float loc_dur;\n    const char *bump;\n    float bump_t0;\n    float bump_dur;\n    float poster_on;\n    float sit_on;\n    int head_b;\n    int   halo_on;\n    int   cloth_on;\n    int   footprint_on;\n    int   tet_on;    /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */\n    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for bb in beats:
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, %.3ff, '
                    '"%s", "", "%s", 0, 1, 0, 0, "", {0.0f,0.0f,0.0f}, %.3ff, 1, 0, 0, %d, %d, 0.0f, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f },\n' % (
                        SETS["CITY"], bb["end"] - bb["start"],
                        bb["cam"][0], bb["cam"][1], bb["cam"][2], bb["look"][0], bb["look"][1], bb["look"][2], FOV,
                        bb["at"][0], bb["at"][1], bb["at"][0], bb["at"][1], bb["ayaw"],
                        40.0, 40.0, 0.0,
                        POSES[bb["pose"]], POSES["STAND"], 0,
                        0.85, 14.0, 0.66,
                        bb["tag_a"], bb["panel"], bb["car"], bb["body"], bb["cap"]))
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
    rng = np.random.default_rng(77)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = bed * (0.05 + 0.02 * np.sin(2 * np.pi * 0.05 * tt)).astype(np.float32)
    for bb in beats:
        nm = bb["name"]
        if nm in ("two", "body", "caps"):
            add(W.sfx_tick(f=1000.0, amp=0.08), bb["start"] + 0.2)
        elif nm in ("blue", "green", "orange", "redcap"):
            add(W.sfx_clank(amp=0.10, f=700.0), bb["start"] + 0.25)
        elif nm == "twenty":
            add(W.sfx_tick(f=1500.0, amp=0.09), bb["start"] + 0.2)
        elif nm == "half":
            add(W.sfx_rumble(dur=1.4, amp=0.10), bb["start"] + 0.2)
        elif nm == "end":
            add(W.sfx_clank(amp=0.12, f=420.0), bb["start"] + 0.1)
        else:
            add(W.sfx_tick(f=900.0, amp=0.05), bb["start"] + 0.15)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
