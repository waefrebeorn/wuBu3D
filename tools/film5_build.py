#!/usr/bin/env python3
"""film5_build.py — "Why Manhole Covers Are Round" (docs/FILM5_MANHOLE.md).

Lane notes applied here, all learned from the references rather than guessed:
  * ONE WORD PER CAPTION (ref 19) — a word on screen is a label on the prop, not subtitles.
  * framing is authored as a distance CLASS and placed by framing_cam's constants (1.92 m subject at 1.55 m eye),
    because hand-written cam/look triples crop the head and fill the frame with pavement.
  * the covers are drawn by the set (film_set_cover: 1 round, 2 square, 3 both) so a beat can name the shape
    that is actually in frame.

Verified facts: docs/FILM5_MANHOLE.md (Wikipedia §Shape, citing Poundstone 2003 for the Microsoft interview).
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

TMP = "/tmp/film5"
FPS, FOV, W_, H_ = 30, 58.0, 540, 960
RATE = 48000
VOICE = "en-US-GuyNeural"
os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "Microsoft used to ask this in job interviews. "
    "Why are manhole covers round? "
    "A round cover cannot fall into its own hole. "
    "A square one can. It goes in on the diagonal. "
    "Every line across a circle is shorter than the circle. "
    "A Reuleaux triangle works too. A shape of constant width. "
    "So round is not the only safe answer. It is the cheap one. "
    "You can turn a round casting on a lathe. "
    "You can roll it down the street. "
    "You can lock it with a quarter turn. "
    "And it is heavy enough that traffic will not lift it. "
    "Round. The cheapest lid that cannot fall in."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
NARR = (0.10, -1.40)            # (x, z): stands on the sidewalk beside the covers
COVERS = (1.20, -3.60)
SQUARE = (2.60, -3.60)


def b(text, name, pose="TALK", at=NARR, cover=0, panel="", tag_a="", tx=6, lamp=1, car=-80.0, frac=None):
    return dict(text=text, name=name, pose=pose, at=at, cover=cover, panel=panel, tag_a=tag_a,
                tx=tx, lamp=lamp, car=car, frac=frac)


BEATS = [
    b("Microsoft used to ask this in job interviews.", "interview", "POINT", (0.30, -2.20), 3,
      tag_a="INTERVIEW", tx=4),
    b("Why are manhole covers round?", "why", "SHRUG", (0.60, -2.60), 3,
      panel="QUESTION|WHY ROUND?|MICROSOFT 2003"),
    b("A round cover cannot fall into its own hole.", "round", "POINT", COVERS, 1),
    b("A square one can. It goes in on the diagonal.", "square", "POINT", SQUARE, 2,
      panel="SQUARE|DIAGONAL = 1.41 x SIDE|IT FALLS IN"),
    b("Every line across a circle is shorter than the circle.", "maths", "TALK", COVERS, 1,
      tag_a="CHORD < DIAMETER"),
    b("A Reuleaux triangle works too. A shape of constant width.", "reuleaux", "TALK", COVERS, 1,
      panel="REULEAUX|CONSTANT WIDTH|ALSO SAFE"),
    b("So round is not the only safe answer. It is the cheap one.", "cheap", "SHRUG", COVERS, 0,
      panel="NOT THE ONLY SHAPE|THE CHEAPEST ONE"),
    b("You can turn a round casting on a lathe.", "lathe", "POINT", COVERS, 1, tag_a="LATHE"),
    b("You can roll it down the street.", "roll", "WALK", COVERS, 1, tx=10),
    b("You can lock it with a quarter turn.", "lock", "POINT", COVERS, 1, tag_a="QUARTER TURN"),
    b("And it is heavy enough that traffic will not lift it.", "heavy", "TALK", COVERS, 1,
      car=9.0, tag_a="45-135 KG"),
    b("Round. The cheapest lid that cannot fall in.", "end", "POINT", COVERS, 3, tx=-4),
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

    # Camera: look DOWN at the covers from above and in front, with NO presenter in the object shots.
    # Three iterations went wrong here before landing: a knee-height lens (road read as water), a presenter
    # beside the cover (his legs filled the frame as two pale columns because he stood 1.5 m off-axis), and a
    # presenter "off to the side" (still inside the lens). ref19 keeps its object close-ups object-only, so the
    # presenter is sent to the FAR sentinel for every beat that names a shape.
    for bb in beats:
        if bb["cover"] in (1, 3):
            tx_, tz_ = COVERS
        elif bb["cover"] == 2:
            tx_, tz_ = SQUARE
        else:
            tx_, tz_ = bb["at"]
        if bb["cover"] == 3:
            tx_, tz_ = (COVERS[0] + SQUARE[0]) * 0.5, COVERS[1]
        if bb["cover"]:
            bb["at"] = (40.0, 40.0)
            bb["cam"] = (tx_ - 0.10, 2.10, tz_ + 2.35)
            bb["look"] = (tx_, 0.16, tz_)
            bb["ayaw"] = 0.0
        else:
            # the presenter beats keep the narrator: frame him at eye level with headroom, not from the
            # cover's low object lens (that crop cut his head off at the top edge)
            ax_, az_ = bb["at"]
            bb["cam"] = (ax_ + 0.35, 1.62, az_ + 4.10)
            bb["look"] = (ax_, 1.20, az_)
            bb["ayaw"] = math.atan2(bb["cam"][0] - ax_, bb["cam"][2] - az_)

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

    with open(os.path.join(HERE, "film5_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film5_build.py — do not edit. */\n#ifndef FILM5_SCRIPT_H\n#define FILM5_SCRIPT_H\n")
        f.write("#define TOON_HAS_COVER 1\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W_}\n#define TOON_H {H_}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n"
                "    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n"
                "    float car_x;\n    int stand_on;\n    int cover_on;\n    int signmode;\n    float want;\n    int crowd;\n    int post;\n    float key[3];\n    float fill[3];\n    float rim[3];\n    int bus_mode;\n    int head_frame;\n    float head_fill;\n    float bus_x;\n    float bus_z;\n    float ayaw1;\n    int dog_pose;\n    float dog_x, dog_z, dog_yaw;\n    float dog_wag, dog_pitch, dog_phase;\n    float grasp;\n    int mon_on;\n    int mon_state;\n    float mon_x, mon_z, mon_yaw;\n    float mon_tilt, mon_scale;\n    int kb_on;\n    float kb_x, kb_z, kb_yaw;\n    float kb_tilt, kb_press;\n    float kb_y;\n    float uw;\n    float puff;\n    float chart_on;\n    float gag_on;\n    int gag_n;\n    float cal_on;\n    float hud_on;\n    float hud_t0;\n    float hud_span;\n    float roll;\n    float flash;\n    float fg_on;\n    const char *loc;\n    float loc_t0;\n    float loc_dur;\n    const char *bump;\n    float bump_t0;\n    float bump_dur;\n    float poster_on;\n    float sit_on;\n    int head_b;\n    int   halo_on;\n    int   cloth_on;\n    int   footprint_on;\n    int   tet_on;    /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */\n    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for bb in beats:
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, 0.660f, '
                    '"%s", "", "%s", 0, %d, 0, 0, "", {0.0f,0.0f,0.0f}, %.3ff, 0, %d, 0, 0.0f, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f },\n' % (
                        SETS["CITY"], bb["end"] - bb["start"],
                        bb["cam"][0], bb["cam"][1], bb["cam"][2], bb["look"][0], bb["look"][1], bb["look"][2], FOV,
                        bb["at"][0], bb["at"][1], bb["at"][0], bb["at"][1], bb["ayaw"],
                        40.0, 40.0, 0.0,
                        POSES[bb["pose"]], POSES["STAND"], 0,
                        0.85, 14.0,
                        bb["tag_a"], bb["panel"], bb["lamp"], bb["car"], bb["cover"]))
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
    rng = np.random.default_rng(55)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = bed * (0.05 + 0.02 * np.sin(2 * np.pi * 0.06 * tt)).astype(np.float32)
    for bb in beats:
        nm = bb["name"]
        if nm in ("interview", "why"):
            add(W.sfx_tick(f=1200.0, amp=0.10), bb["start"] + 0.2)
        elif nm in ("round", "square"):
            add(W.sfx_clank(amp=0.13, f=520.0), bb["start"] + 0.25)
        elif nm == "heavy":
            add(W.sfx_rumble(dur=1.8, amp=0.12), bb["start"] + 0.2)
        elif nm == "end":
            add(W.sfx_clank(amp=0.14, f=300.0), bb["start"] + 0.1)
        else:
            add(W.sfx_tick(f=900.0, amp=0.06), bb["start"] + 0.15)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
