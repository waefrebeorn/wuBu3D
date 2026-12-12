#!/usr/bin/env python3
"""film10_build.py — "Why Crosswalks Have Stripes" (docs/FILM10_CROSSWALK.md).

The set gates the stripes and the 1934 belisha beacons: film_set_crosswalk(stripes_on, beacons_on).
The argument is that the paint is a legal status, not decoration — before 1951 a British crossing was two poles
with orange globes that warned but did not compel.

Sources: Wikipedia *Zebra crossing* §History (accessed 2026-11-29); Smithsonian (Eschner) for Slough 31 Oct 1951;
Road Traffic Act 1934 s.18 for the beacons.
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
import beat_pace as BP

TMP = "/tmp/film10"
FPS, FOV, W_, H_ = 30, 58.0, 540, 960
RATE = 48000
os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "Every evening, half past six, he waits at the crossing. "
    "A bus used to come to that crossing. It stopped years ago. "
    "He knows the bus is not coming. He waits anyway. "
    "The crossing had poles before it had paint. "
    "Two poles and two orange globes. Globes warn. They do not stop a bus. "
    "Then somebody painted the crossing. Stripes, not globes. "
    "On stripes the one on foot goes first, and the bus stops for paint. "
    "That is why he waits at the crossing in the cold. "
    "The bus stops. He crosses. He says thank you to nobody. "
    "He walks back to the kerb and waits. The paint is still paint. "
    "It is the only thing in this town that stops, and it is paint. "
    "Half past six. Tomorrow. The same crossing, the same paint."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
CROSS = (0.0, -2.60)


def b(text, name, pose="TALK", at=(-1.60, -2.90), cross=1, beacon=1, panel="", tag_a="", frac=0.34):
    return dict(text=text, name=name, pose=pose, at=at, cross=cross, beacon=beacon, panel=panel,
                tag_a=tag_a, frac=frac)


BEATS = [
    # A STORY, not an entry. The first cut of this film narrated the history of the zebra crossing -- beacons, the
    # 1934 Act, Slough 1951 -- and the note that came back was "listens like a wiki article bleh". The facts were never
    # the point; the crossing is. This second rewrite is the callback budget: story_shape measured callback 0.15 with
    # 7.6 s in which nothing was carried over, because every sentence introduced a new noun and the film tied nothing
    # together until its last three seconds. The nouns now return -- crossing, bus, waits, poles, paint, stripes, globes
    # -- and each return is what makes the next beat a payment instead of an introduction.
    b("Every evening, half past six, he waits at the crossing.", "waits", "STAND", (-1.60, -2.90), 1, 0,
      tag_a="HALF PAST SIX"),
    b("A bus used to come to that crossing. It stopped years ago.", "bus", "TALK", (-1.60, -2.90), 1, 0,
      panel="THE BUS|STOPPED|RUNNING"),
    b("He knows the bus is not coming. He waits anyway.", "knows", "TALK", (-1.60, -2.90), 1, 0, tag_a="ANYWAY"),
    b("The crossing had poles before it had paint.", "poles", "POINT", (-1.60, -2.90), 0, 1,
      panel="TWO POLES|NO PAINT|NO PROMISE"),
    b("Two poles and two orange globes. Globes warn. They do not stop a bus.", "globes", "SHRUG", (-1.60, -2.90), 0, 1,
      tag_a="ONLY WARNED"),
    b("Then somebody painted the crossing. Stripes, not globes.", "paint", "TALK", (-1.60, -2.90), 1, 1,
      panel="THEN|THE PAINT"),
    b("On stripes the one on foot goes first, and the bus stops for paint.", "law", "POINT", (-1.60, -2.90), 1, 1,
      panel="ON FOOT|GOES FIRST"),
    b("That is why he waits at the crossing in the cold.", "reason", "TALK", (-1.60, -2.90), 1, 1,
      tag_a="THE REASON"),
    b("The bus stops. He crosses. He says thank you to nobody.", "cross", "WALK", (1.60, -2.90), 1, 1, frac=0.30),
    b("He walks back to the kerb and waits. The paint is still paint.", "back", "STAND", (-1.60, -2.90), 1, 1,
      tag_a="AND WAITS"),
    b("It is the only thing in this town that stops, and it is paint.", "only", "TALK", (-1.60, -2.90), 1, 1,
      panel="THE ONLY|THING THAT|STOPS"),
    b("Half past six. Tomorrow. The same crossing, the same paint.", "tomorrow", "STAND", (-1.60, -2.90), 1, 1,
      tag_a="TOMORROW"),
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
    # A LONG LINE IS NOT A LONG SHOT. Measured by pace_all before this line: 12 shots, mean 3.895 s, longest 5.980,
    # every one of the twelve over 3 s -- the worst-paced film in the tree. Cut at the midpoint, push the second half.
    beats = BP.split_holds(beats)
    total = beats[-1]["end"]

    # THREE set-ups, cycled. One camera for every beat made this film 52 s of the same picture with the panel
    # changing — the defect that had to be re-rendered out of films 7, 8 and 9.
    for i, bb in enumerate(beats):
        ax_, az_ = bb["at"]
        camx = ax_ + (1.9 if ax_ < 0 else -1.9)
        if i % 3 == 0:
            # A: high, looking down the stripes — the crossing as a graphic
            # 8 m back and 5 m up: at 3.6/3.3 the stripes filled the frame as four grey slabs and read as an
            # abstract pattern rather than a crossing. Wide enough to see both kerbs and the road either side.
            bb["cam"] = (ax_ * 0.3 + 0.4, 5.00, CROSS[1] + 8.20)
            bb["look"] = (ax_ * 0.3, 0.00, CROSS[1] - 0.60)
            # he stays IN shot: moving him off left empty frames with a panel and no subject, which reads as a missing
            # model rather than a deliberate object shot
            bb["cross"] = 1          # the stripes ARE this shot: a crossing film with no crossing in frame
        elif i % 3 == 1:
            # B: eye level along the road, crossing and characters in the same frame
            bb["cam"] = (camx, 1.60, CROSS[1] + 4.30)
            bb["look"] = (ax_ * 0.55, 0.35, CROSS[1])
        else:
            # C: close on the presenter, crossing behind him
            bb["cam"] = (ax_ + 1.20, 1.62, az_ + 2.60)
            bb["look"] = (ax_ - 0.15, 1.10, az_ - 1.60)
        bb["ayaw"] = math.atan2(bb["cam"][0] - bb["at"][0], bb["cam"][2] - bb["at"][1])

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

    with open(os.path.join(HERE, "film10_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film10_build.py — do not edit. */\n#ifndef FILM10_SCRIPT_H\n#define FILM10_SCRIPT_H\n")
        f.write("#define TOON_HAS_COVER 1\n#define TOON_HAS_CROSSWALK 1\n")
        # guarded so the same generated script can be built at another resolution: wu_frame takes w/h, and this
        # header was the only place a film's size was fixed at compile time with no way to override it.
        f.write(f"#define TOON_SHOT_N {len(beats)}\n")
        f.write(f"#ifndef TOON_W\n#define TOON_W {W_}\n#endif\n#ifndef TOON_H\n#define TOON_H {H_}\n#endif\n")
        f.write("#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n"
                "    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n"
                "    float car_x;\n    int stand_on;\n    int cover_on;\n    int signmode;\n"
                "    int cross_on, beacon_on;\n    float want;\n    int crowd;\n    int post;\n    float key[3];\n    float fill[3];\n    float rim[3];\n    int bus_mode;\n    int head_frame;\n    float head_fill;\n    float bus_x;\n    float bus_z;\n    float ayaw1;\n    int dog_pose;\n    float dog_x, dog_z, dog_yaw;\n    float dog_wag, dog_pitch, dog_phase;\n    float grasp;\n    int mon_on;\n    int mon_state;\n    float mon_x, mon_z, mon_yaw;\n    float mon_tilt, mon_scale;\n    int kb_on;\n    float kb_x, kb_z, kb_yaw;\n    float kb_tilt, kb_press;\n    float kb_y;\n    float uw;\n    float puff;\n    float chart_on;\n    float gag_on;\n    int gag_n;\n    float cal_on;\n    float hud_on;\n    float hud_t0;\n    float hud_span;\n    float roll;\n    float flash;\n    float fg_on;\n    const char *loc;\n    float loc_t0;\n    float loc_dur;\n    const char *bump;\n    float bump_t0;\n    float bump_dur;\n    float poster_on;\n    float sit_on;\n    int head_b;\n    int   halo_on;\n    int   cloth_on;\n    int   footprint_on;\n    int   tet_on;    /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */\n    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for bb in beats:
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, %.3ff, '
                    '"%s", "", "%s", 0, 1, 0, 0, "", {0.0f,0.0f,0.0f}, -80.000f, 1, 0, 0, %d, %d, 0.0f, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f },\n' % (
                        SETS["CITY"], bb["end"] - bb["start"],
                        bb["cam"][0], bb["cam"][1], bb["cam"][2], bb["look"][0], bb["look"][1], bb["look"][2], FOV,
                        bb["at"][0], bb["at"][1], bb["at"][0], bb["at"][1], bb["ayaw"],
                        40.0, 40.0, 0.0,
                        POSES[bb["pose"]], POSES["STAND"], 0,
                        0.85, 14.0, 0.66,
                        bb["tag_a"], bb["panel"], bb["cross"], bb["beacon"]))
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
    rng = np.random.default_rng(101)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = bed * (0.05 + 0.02 * np.sin(2 * np.pi * 0.045 * tt)).astype(np.float32)
    for bb in beats:
        nm = bb["name"]
        if nm in ("1934", "beacon"):
            add(W.sfx_tick(f=760.0, amp=0.08), bb["start"] + 0.2)
        elif nm == "1951":
            add(W.sfx_clank(amp=0.11, f=880.0), bb["start"] + 0.25)
        elif nm in ("priority", "paint"):
            add(W.sfx_tick(f=1200.0, amp=0.08), bb["start"] + 0.2)
        elif nm == "road":
            add(W.sfx_tick(f=520.0, amp=0.09), bb["start"] + 0.1)
        else:
            add(W.sfx_tick(f=980.0, amp=0.05), bb["start"] + 0.15)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
