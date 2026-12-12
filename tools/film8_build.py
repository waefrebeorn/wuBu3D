#!/usr/bin/env python3
"""film8_build.py — "Who Painted The First Line Down The Middle Of A Road" (docs/FILM8_CENTRELINE.md).

The set draws the centre line itself, gated by film_set_centre(mode): 0 none, 1 white, 2 black, 3 yellow.
The film uses that gate as its argument — the line is absent in the 1906/1911 beats, appears white for
Sutton Coldfield, black for the autobahn standard, and yellow at the end.

Sources: Wikipedia *Lane* §History (accessed 2026-11-29); Wayne County road-commission history and the
Michigan DOT page for Edward N. Hines; Jones, *The Royal Town of Sutton Coldfield* (1994) for 1921.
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

TMP = "/tmp/film8"
FPS, FOV, W_, H_ = 30, 58.0, 540, 960
RATE = 48000
os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "The line down the middle of the road has two inventors. "
    "Detroit, 1906. A county road commission, formed to stop people dying. Henry Ford sat on it in its first year. "
    "In 1911 that commission drew the centre line. Edward Hines, its chairman, is credited with the idea. "
    "But an idea on a plan is not paint on a road. "
    "1917. A doctor in Indio, California, is run off the highway by a truck, and June McCarroll starts painting lines herself. "
    "She lobbies for seven years, and in 1924, California adopts it. "
    "1921 in England, Sutton Coldfield: the first lines in Europe, at one bad corner. "
    "Germany used black lines, because black reads better on pale concrete. "
    "By 1939 the whole country had lines. "
    "Two inventors. One drew it. One made them paint it."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
LINE = (0.0, -5.60)          # the centre line's own position in the set


def b(text, name, pose="TALK", at=(0.10, -4.30), centre=0, panel="", tag_a="", car=-80.0, frac=0.40):
    return dict(text=text, name=name, pose=pose, at=at, centre=centre, panel=panel, tag_a=tag_a,
                car=car, frac=frac)


BEATS = [
    b("The line down the middle of the road has two inventors.", "middle", "POINT", (0.10, -4.30), 3,
      panel="TWO INVENTORS|1911 + 1924|"),
    b("Detroit, 1906. A county road commission, formed to stop people dying.", "1906", "TALK", (0.10, -4.30), 0,
      tag_a="WAYNE COUNTY 1906"),
    b("Henry Ford sat on it in its first year.", "ford", "TALK", (0.10, -4.30), 0, tag_a="HENRY FORD"),
    b("In 1911 that commission drew the centre line.", "1911", "POINT", (0.10, -4.30), 1,
      panel="1911|THE LINE|IS DRAWN"),
    b("Edward Hines, its chairman, is credited with the idea.", "hines", "TALK", (0.10, -4.30), 1,
      tag_a="E. N. HINES"),
    b("But an idea on a plan is not paint on a road.", "idea", "SHRUG", (0.10, -4.30), 0,
      panel="PLAN != PAINT"),
    b("1917. A doctor in Indio, California, is run off the highway by a truck, and June McCarroll starts painting lines herself.",
      "1917", "POINT", (0.10, -4.30), 1, tag_a="JUNE MCCARROLL", car=14.0),
    b("She lobbies for seven years, and in 1924, California adopts it.", "1924", "TALK", (0.10, -4.30), 1,
      panel="1924|CALIFORNIA|ADOPTS"),
    b("1921 in England, Sutton Coldfield: the first lines in Europe, at one bad corner.", "england", "TALK",
      (0.10, -4.30), 1, tag_a="SUTTON COLDFIELD"),
    b("Germany used black lines, because black reads better on pale concrete.", "black", "POINT",
      (0.10, -4.30), 2, panel="AUTOBAHN|BLACK LINE|ON CONCRETE"),
    b("By 1939 the whole country had lines.", "1939", "TALK", (0.10, -4.30), 3, panel="1939|STANDARDISED"),
    b("Two inventors. One drew it. One made them paint it.", "end", "POINT", (0.10, -4.30), 3, frac=0.32),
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

    # Three camera set-ups, cycled — because the first cut used ONE constant camera for every beat and the film
    # was 57 seconds of a static talking head with a white band across it. A film about a line has to look at the
    # line, along it, and from the side of it:
    #   A: down at the paint (the object shot)
    #   B: along the road, the line receding (the "how long has this been here" shot)
    #   C: low from the kerb, the line crossing frame (the wide)
    set_ups = [
        ((LINE[0] - 0.30, 2.55, LINE[1] + 1.15), (LINE[0], 0.02, LINE[1])),      # A down at the paint
        ((LINE[0] + 0.85, 2.30, LINE[1] + 4.60), (LINE[0] + 0.55, 0.10, LINE[1] - 1.20)),  # B along the road
        ((LINE[0] + 3.10, 1.55, LINE[1] + 0.60), (LINE[0] - 0.40, 0.35, LINE[1] - 0.30)),  # C from the kerb
    ]
    for i, bb in enumerate(beats):
        cam, look = set_ups[i % 3]
        ax_, az_ = bb["at"]
        # keep the narrator out of the object shots so the paint is unobstructed, but leave him in the wides
        if i % 3 == 0:
            bb["at"] = (40.0, 40.0)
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

    with open(os.path.join(HERE, "film8_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film8_build.py — do not edit. */\n#ifndef FILM8_SCRIPT_H\n#define FILM8_SCRIPT_H\n")
        f.write("#define TOON_HAS_COVER 1\n#define TOON_HAS_CENTRE 1\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W_}\n#define TOON_H {H_}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n"
                "    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n"
                "    float car_x;\n    int stand_on;\n    int cover_on;\n    int signmode;\n"
                "    int centre_mode;\n    float want;\n    int crowd;\n    int post;\n    float key[3];\n    float fill[3];\n    float rim[3];\n    int bus_mode;\n    int head_frame;\n    float head_fill;\n    float bus_x;\n    float bus_z;\n    float ayaw1;\n    int dog_pose;\n    float dog_x, dog_z, dog_yaw;\n    float dog_wag, dog_pitch, dog_phase;\n    float grasp;\n    int mon_on;\n    int mon_state;\n    float mon_x, mon_z, mon_yaw;\n    float mon_tilt, mon_scale;\n    int kb_on;\n    float kb_x, kb_z, kb_yaw;\n    float kb_tilt, kb_press;\n    float kb_y;\n    float uw;\n    float puff;\n    float chart_on;\n    float gag_on;\n    int gag_n;\n    float cal_on;\n    float hud_on;\n    float hud_t0;\n    float hud_span;\n    float roll;\n    float flash;\n    float fg_on;\n    const char *loc;\n    float loc_t0;\n    float loc_dur;\n    const char *bump;\n    float bump_t0;\n    float bump_dur;\n    float poster_on;\n    float sit_on;\n    int head_b;\n    int   halo_on;\n    int   cloth_on;\n    int   footprint_on;\n    int   tet_on;    /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */\n    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for bb in beats:
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, %.3ff, '
                    '"%s", "", "%s", 0, 1, 0, 0, "", {0.0f,0.0f,0.0f}, %.3ff, 1, 0, 0, %d, 0.0f, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f },\n' % (
                        SETS["CITY"], bb["end"] - bb["start"],
                        bb["cam"][0], bb["cam"][1], bb["cam"][2], bb["look"][0], bb["look"][1], bb["look"][2], FOV,
                        bb["at"][0], bb["at"][1], bb["at"][0], bb["at"][1], bb["ayaw"],
                        40.0, 40.0, 0.0,
                        POSES[bb["pose"]], POSES["STAND"], 0,
                        0.85, 14.0, 0.68,
                        bb["tag_a"], bb["panel"], bb["car"], bb["centre"]))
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
    rng = np.random.default_rng(88)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = bed * (0.05 + 0.02 * np.sin(2 * np.pi * 0.05 * tt)).astype(np.float32)
    for bb in beats:
        nm = bb["name"]
        if nm in ("1911", "1924", "1939"):
            add(W.sfx_tick(f=1300.0, amp=0.09), bb["start"] + 0.2)
        elif nm == "1917":
            add(W.sfx_crash(dur=0.7, amp=0.16), bb["start"] + 0.3)
        elif nm == "black":
            add(W.sfx_clank(amp=0.10, f=560.0), bb["start"] + 0.2)
        elif nm == "end":
            add(W.sfx_tick(f=820.0, amp=0.10), bb["start"] + 0.1)
        else:
            add(W.sfx_tick(f=1000.0, amp=0.05), bb["start"] + 0.15)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
