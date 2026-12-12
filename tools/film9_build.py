#!/usr/bin/env python3
"""film9_build.py — "Why School Buses Are Yellow" (docs/FILM9_BUSYELLOW.md).

The set can repaint the coach: film_set_bus(mode) — 0 none, 1 yellow, 2 red, 3 green. The film's test is that
only the yellow one carries black lettering legibly in half-dark, so the same bus is shown in three colours and
the panel does the judging.

Sources: Wikipedia *School bus yellow* §Origin (accessed 2026-11-29), citing Columbia's obituary of Frank W. Cyr
and the NYT ("Why the School Bus Never Comes in Red or Green", Barron, 2013).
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

TMP = "/tmp/film9"
FPS, FOV, W_, H_ = 30, 58.0, 540, 960
RATE = 48000
os.makedirs(TMP, exist_ok=True)

NARRATION = (
    "School buses are yellow for one reason, and it is not cheerfulness. "
    "April 1939. A professor at Columbia calls a conference. Frank Cyr, Teachers College. "
    "It was funded by a five thousand dollar grant. "
    "Officials from all forty-eight states came. DuPont and Pittsburgh Paints sent the paint experts. "
    "They wrote forty-four standards. One of them was the colour. "
    "Change it, and the bus stops working. "
    "Black letters read best on that yellow in half-dark. It is conspicuous a long way off. "
    "And no other vehicle is that colour, so it means one thing. "
    "It was called National School Bus Chrome. It was lead chromate. "
    "The pigment was toxic, so the paint changed. The colour stayed. "
    "They called Cyr the father of the yellow school bus."
)

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
BUS = (-3.10, -4.60)


def b(text, name, pose="TALK", at=(-1.55, -3.30), bus=1, panel="", tag_a="", frac=0.36):
    return dict(text=text, name=name, pose=pose, at=at, bus=bus, panel=panel, tag_a=tag_a, frac=frac)


BEATS = [
    b("School buses are yellow for one reason, and it is not cheerfulness.", "yellow", "POINT", bus=1,
      tag_a="NOT CHEERFULNESS"),
    b("April 1939. A professor at Columbia calls a conference. Frank Cyr, Teachers College.", "1939", "TALK", bus=0,
      panel="APRIL 1939|TEACHERS COLLEGE|COLUMBIA"),
    b("It was funded by a five thousand dollar grant.", "five", "TALK", bus=0, panel="GRANT|$5,000"),
    b("Officials from all forty-eight states came. DuPont and Pittsburgh Paints sent the paint experts.", "states",
      "TALK", bus=0, panel="48 STATES|DUPONT|PITTSBURGH PAINTS"),
    b("They wrote forty-four standards. One of them was the colour.", "standards", "POINT", bus=1,
      panel="44 STANDARDS|ONE OF THEM|THE COLOUR"),
    b("Change it, and the bus stops working.", "change", "SHRUG", bus=2, tag_a="CHANGE IT"),
    b("Black letters read best on that yellow in half-dark.", "dark", "POINT", bus=1, panel="BLACK ON YELLOW|READS IN|HALF-DARK"),
    b("It is conspicuous a long way off.", "distance", "TALK", bus=1, tag_a="AT DISTANCE"),
    b("And no other vehicle is that colour, so it means one thing.", "only", "TALK", bus=3,
      panel="NOTHING ELSE|IS THAT COLOUR"),
    b("It was called National School Bus Chrome. It was lead chromate.", "chrome", "POINT", bus=1,
      panel="NATIONAL|SCHOOL BUS|CHROME"),
    b("The pigment was toxic, so the paint changed. The colour stayed.", "lead", "TALK", bus=1,
      panel="PIGMENT TOXIC|PAINT CHANGED|COLOUR STAYED"),
    b("They called Cyr the father of the yellow school bus.", "father", "POINT", bus=1, tag_a="F. W. CYR", frac=0.30),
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

    # Three set-ups cycled — a single constant camera made films 7 and 8 into a static talking head with the
    # subject beside it, and both had to be re-rendered. The bus is the subject, so:
    #   A: close on the coach's flank and its black lettering (the legibility test the film argues)
    #   B: down the road from behind the narrator, coach filling the far side
    #   C: low front three-quarter, the nose of the bus and its lamps
    set_ups = [
        ((BUS[0] + 4.10, 2.05, BUS[1] + 5.60), (BUS[0] + 0.10, 1.15, BUS[1] + 1.10)),  # A the flank, three-quarter
        (None, None),                                                              # B authored per beat below
        ((BUS[0] + 4.20, 1.05, BUS[1] + 4.60), (BUS[0] + 0.60, 1.15, BUS[1] + 1.40)),  # C the nose
    ]
    for i, bb in enumerate(beats):
        ax_, az_ = bb["at"]
        cam, look = set_ups[i % 3]
        if i % 3 == 0:
            bb["at"] = (40.0, 40.0)   # the flank close-up: the narrator was standing inside the lens
        if cam is None:
            # He has to BE IN THE FRAME. This lens sat behind his shoulder aiming down the road and he came out as a
            # sliver of arm at the left edge — four probe renders of a street with no one in it. Camera is now
            # 2.4 m off his shoulder at chest height, aimed past him at the terrace: he sits right of centre, the
            # buildings fill the left, and the coach is still in shot.
            # Aimed AT him with a 6-degree offset, not past his shoulder: at 18 degrees off axis with a 58-degree
            # lens his shoulder sat on the frame edge and half the actor was outside the picture.
            # 3.1 m back, not 2.3: at 2.3 with a 58-degree lens his shoes fell off the bottom of the frame
            cam = (ax_ + 1.35, 1.58, az_ + 3.10)
            look = (ax_ - 0.25, 1.05, az_ - 1.30)
        bb["cam"] = cam
        bb["look"] = look
        bb["ayaw"] = math.atan2(cam[0] - ax_, cam[2] - az_)

    caps = []
    for bb in beats:
        auth = [w.strip(",.:;?$") for w in bb["text"].split() if W.norm(w)]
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

    if os.environ.get("WU_TOPDOWN"):
        for bb in beats:
            bb["cam"] = (-1.5, 4.2, -4.0); bb["look"] = (-1.5, 0.0, -9.0); bb["at"] = (40.0, 40.0)

    # A plate already carries the sentence, so a word-caption underneath it is the same words twice, twice the size.
    # Drop any cue that lands inside a shot with a three-line panel; the plate is the caption there.
    plated = [(bb["start"], bb["end"]) for bb in beats if bb["panel"]]
    caps = [c for c in caps if not any(a <= (c[1] + c[2]) * 0.5 <= b for a, b in plated)]

    # MEASURED against ref22 (tools/study_ref.py): the reference cuts every 1.25 s (87 cuts in 110 s, median 1.0 s)
    # while this film cut every 4.5 s. A cut rate is not a style detail — it is most of what "alive" means at phone
    # size. Each beat is now three shots — wide, medium, close — each holding a third of the beat.
    shots = []
    for bb in beats:
        d = (bb["end"] - bb["start"]) / 3.0
        ax_, az_ = bb["at"]
        cx_, cy_, cz_ = bb["cam"]
        setups = [
            ((cx_, cy_, cz_), (bb["look"][0], bb["look"][1], bb["look"][2])),
            ((ax_ + (cx_ - ax_) * 0.55, cy_ * 0.90 + 0.14, az_ + (cz_ - az_) * 0.55), (ax_, 1.15, az_)),
            ((ax_ + (cx_ - ax_) * 0.36 + (1.15 if ax_ < 0 else -1.15), 1.62,
              az_ + (cz_ - az_) * 0.36 + 1.90), (ax_, 1.55, az_)),
        ]
        for j, (c_, l_) in enumerate(setups):
            s2 = dict(bb)
            s2["start"] = bb["start"] + j * d
            s2["end"] = s2["start"] + d
            s2["cam"], s2["look"] = c_, l_
            # a plate reads for a whole beat; on a third of a beat it would flash, so only the wide shot keeps it
            if j > 0:
                s2["panel"] = ""
            shots.append(s2)

    with open(os.path.join(HERE, "film9_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film9_build.py — do not edit. */\n#ifndef FILM9_SCRIPT_H\n#define FILM9_SCRIPT_H\n")
        f.write("#define TOON_HAS_COVER 1\n#define TOON_HAS_BUS 1\n")
        f.write(f"#define TOON_SHOT_N {len(shots)}\n#define TOON_W {W_}\n#define TOON_H {H_}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N 0\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n"
                "    int lamp, train_x10, train_two;\n    const char *tag_c;\n    float tagc[3];\n"
                "    float car_x;\n    int stand_on;\n    int cover_on;\n    int signmode;\n"
                "    int bus_mode;\n    float want;\n    int crowd;\n    int post;\n    float key[3];\n    float fill[3];\n    float rim[3];\n    int head_frame;\n    float head_fill;\n    float bus_x;\n    float bus_z;\n    float ayaw1;\n    int dog_pose;\n    float dog_x, dog_z, dog_yaw;\n    float dog_wag, dog_pitch, dog_phase;\n    float grasp;\n    int mon_on;\n    int mon_state;\n    float mon_x, mon_z, mon_yaw;\n    float mon_tilt, mon_scale;\n    int kb_on;\n    float kb_x, kb_z, kb_yaw;\n    float kb_tilt, kb_press;\n    float kb_y;\n    float uw;\n    float puff;\n    float chart_on;\n    float gag_on;\n    int gag_n;\n    float cal_on;\n    float hud_on;\n    float hud_t0;\n    float hud_span;\n    float roll;\n    float flash;\n    float fg_on;\n    const char *loc;\n    float loc_t0;\n    float loc_dur;\n    const char *bump;\n    float bump_t0;\n    float bump_dur;\n    float poster_on;\n    float sit_on;\n    int head_b;\n    int   halo_on;\n    int   cloth_on;\n    int   footprint_on;\n    int   tet_on;    /* 1 = F17 volumetric body prop beside the lead (toon_tet.c) */\n    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(shots))
        for bb in shots:
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, -1, 0.000f, 0, %.3ff, %.1ff, %.3ff, '
                    '"%s", "", "%s", 0, 1, 0, 0, "", {0.0f,0.0f,0.0f}, -80.000f, 0, 0, 0, %d, 0, 0, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, 0.0f, 0.0f, 0.0f, 0.0f },\n' % (
                        SETS["CITY"], bb["end"] - bb["start"],
                        bb["cam"][0], bb["cam"][1], bb["cam"][2], bb["look"][0], bb["look"][1], bb["look"][2], FOV,
                        bb["at"][0], bb["at"][1], bb["at"][0], bb["at"][1], bb["ayaw"],
                        40.0, 40.0, 0.0,
                        POSES[bb["pose"]], POSES["STAND"], 0,
                        0.85, 14.0, 0.62,
                        bb["tag_a"], bb["panel"], bb["bus"]))
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 0 } };\n")
        f.write("static const float TOON_ENV[1] = { 0.0f };\n\n")
        f.write("#define TOON_CAPTION_N %d\n" % len(caps))
        f.write("static const ToonCaption TOON_CAPTION[%d] = {\n" % len(caps))
        for text, t0, t1 in caps:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'"), max(0.0, t0), t1))
        f.write("};\n\n#endif\n")

    n = int((total + 0.4) * RATE)
    bus_ = np.zeros(n, dtype=np.float32)
    bus_[: len(voice)] += voice[: n]
    tt = np.arange(n) / RATE
    rng = np.random.default_rng(99)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus_[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(900, dtype=np.float32) / 900.0, mode="same")
    bed = bed * (0.05 + 0.02 * np.sin(2 * np.pi * 0.05 * tt)).astype(np.float32)
    for bb in beats:
        nm = bb["name"]
        if nm in ("1939", "five"):
            add(W.sfx_tick(f=1250.0, amp=0.08), bb["start"] + 0.2)
        elif nm in ("states", "standards"):
            add(W.sfx_clank(amp=0.09, f=640.0), bb["start"] + 0.2)
        elif nm == "change":
            add(W.sfx_crash(dur=0.6, amp=0.14), bb["start"] + 0.3)
        elif nm in ("dark", "distance"):
            add(W.sfx_rumble(dur=1.6, amp=0.09), bb["start"] + 0.2)
        elif nm == "father":
            add(W.sfx_tick(f=700.0, amp=0.09), bb["start"] + 0.1)
        else:
            add(W.sfx_tick(f=1000.0, amp=0.05), bb["start"] + 0.15)

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    mix = bus_ * 0.94 + bed * duck
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
