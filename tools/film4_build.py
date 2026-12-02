#!/usr/bin/env python3
"""film4_build.py — "The Room That Wasn't There", the first STANDARDIZED film.

Follows the genre formula (docs/STORY_FORMULA.md): rule stated as fact, hook first, life under it, the one kid,
but one day, crisis in visible steps, twist that uses the rule against itself, cliffhanger. The devices from ref
16 carry the plot: the tag over a head IS the character's identity, so when the tag edits, the character is being
edited.

Reuses the synthesiser and I/O from tools/why_build.py rather than copying them.
"""
import asyncio
import math
import json
import os
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import why_build as W        # sh, say, write_wav, read_wav, words_of, norm, sfx_*

ROOT = os.path.dirname(HERE)
TMP = "/tmp/film4"
# 40 deg, from 58. The lens was 58 deg and the framing solver parked it 2.4 m from a 1.92 m subject, so every portrait was a
# wide-angle close-up: the head swelled, the torso stretched and the legs foreshortened to a quarter of the figure. A longer
# lens at the same subject size has to stand further back, and that alone restores the proportions -- the figure keeps the
# height it gained from the 1.28 eye without the chibi distortion. The references are all long-lens portraits.
FPS, FOV, W_, H_ = 30, 40.0, 540, 960
RATE = 48000
VOICE = "en-US-GuyNeural"
os.makedirs(TMP, exist_ok=True)

# NINE LINES, 4-7 WORDS, WRITTEN SILENCES. Measured off the reference (docs/research/AUDIO_RULES.md): the talker
# is 55 words in nine speech blocks, median five words a line, 170 wpm, 1.5-2.1 s of digital silence between
# lines, the longest silence immediately BEFORE the reveal, and the last sentences running on unbroken to the end
# of the film. The previous draft of this film was 12 lines of 10-14 words with no silence at all -- a deadpan
# talker performed at story cadence -- which is the defect the audio pass found and no still frame could show.
NARRATION = (
    "In this town, doors cost a year. "
    "I only open mine once a month. "
    "My neighbour opens his every day. "
    "He looks younger than me now. "
    "I asked him how. "
    "He said he never opens his own. "
    "I stopped opening mine last year. "
    "He came through it anyway. "
    "He is wearing my face. I let him in.")

SETS = {"STAGE": 0, "SIGN": 1, "BOXES": 2, "WOODS": 3, "WORKSHOP": 4, "CITY": 5, "RAIL": 6}
POSES = {"STAND": 0, "TALK": 1, "POINT": 2, "SHRUG": 3, "WALK": 4, "LEAN": 5, "LISTEN": 6}
FAR = (40.0, 0.0, 40.0)
WUBU = (0.15, 0.0, 0.15)
NEWGUY = (0.55, 0.0, -0.10)
ROW = [(-4.30, 0.0, -0.95), (-3.30, 0.0, -0.95), (-2.30, 0.0, -0.95), (-1.30, 0.0, -0.95)]


def beat(text, name, cam, look, a=(FAR, 0.0), b=(FAR, 0.0), pa="STAND", pb="STAND", tag_a="", tag_b="",
         panel="", fx=0, tag_c=None, tagc=(0.0, 0.0, 0.0), car_x=-999.0, stand_on=1, gap=1.7):
    # gap = seconds of TRUE digital silence after this line, written into the timeline rather than hoped for.
    # It is a first-class field because the reference's rhythm IS the silence: 1.5-2.1 s between lines, and the
    # longest one before the reveal. A line without a gap is a line the next one steps on.
    return dict(text=text, name=name, set="STAGE", cam=cam, look=look, a=a, b=b, pa=pa, pb=pb,
                tag_a=tag_a, tag_b=tag_b, panel=panel, fx=fx, lamp=0, tx=0, two=0,
                tag_c=tag_c, tagc=tagc, car_x=car_x, stand_on=stand_on, gap=gap)


BEATS = [
    #                     line                                        name     cam                look
    beat("In this town, doors cost a year.", "hook",  (0.55, 1.28, 3.10), (0.52, 1.22, 0.10), a=(WUBU, 0.10), gap=1.7),
    beat("I only open mine once a month.",              "rule",  (-1.43, 1.35, -3.60), (-1.43, 1.06, -5.98), a=(WUBU, 0.10), gap=1.5),
    beat("My neighbour opens his every day.",            "rule2", (-0.70, 1.30, 3.20), (0.52, 1.24, 0.10), a=(WUBU, 0.05), gap=1.9),
    beat("He looks younger than me now.",        "v1",    (-1.43, 1.18, -4.55), (-1.43, 1.20, -5.98), a=(WUBU, 0.20), gap=1.6),
    beat("I asked him how.",                     "v2",    (0.62, 1.34, 2.95), (0.52, 1.26, 0.10), a=(WUBU, 0.10), gap=1.9),
    beat("He said he never opens his own.",          "v3",    (-0.48, 1.30, 3.05), (0.52, 1.20, 0.10), a=(WUBU, 0.15), gap=1.7),
    beat("I stopped opening mine last year.",                   "turn",  (0.22, 1.32, 3.00), (0.52, 1.26, 0.10), a=(WUBU, 0.10), gap=2.1),
    beat("He came through it anyway.",                 "name",  (-0.35, 1.36, 2.85), (0.52, 1.24, 0.10), a=(WUBU, 0.05), gap=0.0),
    beat("He is wearing my face. I let him in.", "back", (0.30, 1.30, 2.90), (0.52, 1.20, 0.10), a=(WUBU, 0.10), gap=0.0),
]


def main():
    W.TMP = TMP
    # VOICE: one line at a time, then the written silences spliced in. Saying the whole script in one call is why
    # the old cut had no rhythm to time shots against -- edge_tts joins sentences with ~120 ms of inter-sentence
    # gap, which is a comma, not a beat. Each line is rendered alone, trimmed to its own first and last audible
    # sample, and joined by exact zeros of the beat's gap length, so the silences in the finished film are the
    # silences in the script rather than a side effect of the synthesiser.
    if os.path.exists(f"{TMP}/vo.wav") and not os.path.exists(f"{TMP}/vo.stamp"):
        os.remove(f"{TMP}/vo.wav")
    parts = []
    for i, b in enumerate(BEATS):
        lp = f"{TMP}/ln{i}.mp3"
        lw = f"{TMP}/ln{i}.wav"
        if not os.path.exists(lw) or not os.path.exists(f"{TMP}/ln{i}.stamp"):
            asyncio.run(W.say(b["text"], lp))
            W.sh(f"ffmpeg -v error -y -i {lp} -ac 1 -ar {RATE} {lw}")
            open(f"{TMP}/ln{i}.stamp", "w").write("1")
        lx = W.read_wav(lw)
        la = np.abs(lx)
        loud = np.where(la > 0.02)[0]
        if len(loud):
            lx = lx[max(0, loud[0] - int(0.04 * RATE)): min(len(lx), loud[-1] + int(0.06 * RATE))]
        # level each line identically: the reference is one voice at one volume, and per-line TTS calls come back
        # with different peaks, so a single normalisation over the assembled track would make the quiet lines quieter.
        pk = float(np.abs(lx).max()) or 1.0
        lx = lx * (0.88 / pk)
        parts.append(lx)
        if b.get("gap", 0.0) > 0:
            parts.append(np.zeros(int(round(b["gap"] * RATE)), dtype=lx.dtype))
    voice = np.concatenate(parts) if parts else np.zeros(1)
    W.write_wav(f"{TMP}/vo.wav", voice)
    x = voice
    print(f"voice: {len(voice)/RATE:.2f}s, {len(NARRATION.split())} words, "
          f"{sum(1 for b in BEATS if b.get('gap', 0) > 0)} written gaps totalling "
          f"{sum(b.get('gap', 0) for b in BEATS):.1f}s")

    wpath = f"{TMP}/words.json"
    if os.path.exists(wpath):
        words = json.load(open(wpath))
    else:
        from faster_whisper import WhisperModel
        m = WhisperModel("small.en", device="cpu", compute_type="int8")
        segs, _ = m.transcribe(f"{TMP}/vo.wav", word_timestamps=True, language="en", vad_filter=False, beam_size=1)
        words = [{"w": w.word.strip(), "t0": float(w.start), "t1": float(w.end)} for s in segs for w in (s.words or [])]
        json.dump(words, open(wpath, "w"))

    # Framing: author a distance CLASS per beat, not a camera position, and let framing_cam's own constants
    # (subject 1.92 m, eye 1.55 m) place the lens. Hand-authored cam/look values kept cropping the head and
    # filling the bottom half of the frame with sidewalk, because "0.42 m eye height at 3 m" is a floor shot.
    import math as _m
    CLOSE = {"hook", "still", "name", "sodo", "sodo2", "rule2", "turn", "back", "v1", "v2", "v3"}
    SIDE = {"name", "still", "sodo", "sodo2", "turn", "v1", "v2", "v3", "back"}
    # SHOT VARIETY. Twenty-three shots of one man at one height is not a film, it is a locked-off camera on a walk -- and the
    # references cut between heights, not just distances. LOW is the beats about being erased and put back: eye at 0.92 (below
    # his chin, so the lens looks UP at him), look at 1.46 instead of 1.26, and closer than a normal close. Everything else
    # keeps the 1.28 eye.
    LOW = {"rule2", "sodo2"}   # "Stand." (the order), "Then me." (erased), "The town put me back." -- the three beats
    # the lead is the subject of, not a bystander in; a LOW shot on a beat he is not in would just be a floor shot
    # THE CYCLE COUNTS CLOSE BEATS, NOT BEATS. Indexing the ladder by the beat's position in the film meant the class a
    # beat got depended on which other beats came before it: after the modulo was fixed, one class appeared twice and
    # the close-up appeared once in twenty-three shots. Counting the beats that actually use the ladder is what makes
    # the four classes land evenly -- and `WU_SHOTSIZE=1` prints the landed size of every shot, so this is checkable
    # rather than intended.
    _ci = 0
    # THE CLASS THE SCRIPT ASKED FOR, CARRIED TO THE SHOT TABLE. align_beats splits a beat into more than one shot
    # when the voice lands two sentences inside it, so a shot's index is not a beat's index (the film has 23 shots of
    # 20 beats) and the ladder cannot be read back by position. Writing the ask into the table is what lets a gate
    # compare it with the size the frame actually got instead of inferring one from the other.
    WANT = {}
    _prev_frac = -1.0
    for _bi, bb in enumerate(BEATS):
        ax_, az_, _ = (bb["a"][0][0], bb["a"][0][2], 0) if isinstance(bb["a"][0], tuple) else (bb["a"][0], bb["a"][1], 0)
        if ax_ > 35.0:
            # NOBODY IS MARKED IN THIS BEAT, BUT THE LEAD IS STILL IN THE SHOT. These beats used to keep their hand-authored
            # camera, which pointed at whatever the writer imagined -- and the lead, who stands at (0.15, 0.15) all film,
            # drifted to the frame edge and got his sleeve cut (frame 700). If the authored look point is within 4 m of the
            # lead, frame HIM; if it is far away it is aiming at a prop on purpose (the car), and is left alone.
            lx_, lz_ = bb["look"][0], bb["look"][2]
            if _m.hypot(lx_ - 0.15, lz_ - 0.15) > 4.0:
                continue
            ax_, az_ = 0.15, 0.15
        # THREE DISTANCES AND A SWING, so consecutive beats are not the same shot twice. The film is 23 medium shots of
        # one man on one street; at least the coverage can move. frac cycles 0.45 / 0.62 / 0.75 and the azimuth swings
        # +-32 degrees off the authored line, which changes the background behind him without moving him out of the lane.
        # FOUR SIZES, not three medium ones. With the lens arithmetic right, the cycle is what decides whether the film
        # ever cuts to a face: 0.88 is a close-up (the guard's own ceiling is 0.92 on a 2.11 m figure), 0.72 a tight
        # medium, 0.58 a medium and 0.42 the widest the street allows before the guard calls it a floor shot.
        # SIX CLASSES, WEIGHTED TOWARD FACES. A four-class cycle spent a quarter of the close beats on a wide, and
        # measured that gave the film two close-ups in twenty-three shots -- a film about a man being erased by his
        # town, in which the town is never seen on his face. The reference shorts cut to the face on the line that
        # matters; this cycle keeps all four sizes and gives the two close-ups two slots each.
        # ONE CLASS IS A CROP. Everything above is a whole figure at a distance: at 0.88 of frame height the 2.11 m
        # subject still fits inside 960 px, so the film's "close-up" is a big whole body and nothing in it is ever
        # cropped -- measured on the sheet, five sizes and not one cut at the chest. 1.15 is a figure taller than the
        # frame with the head inside, which is what the reference shorts cut to on a line that matters.
        # THE CROP IS 1.45, NOT 2.20. 2.20 is the arithmetic for a true face crop (a 0.96 m frame, head at 0.55 of the
        # height) and it rendered a flat teal wall: the eye has to stand 1.31 m off the subject to draw it, and the
        # street set puts a shopfront in that space, so the near plane cuts through the wall and the head is not in
        # the picture at all. 1.45 crops at the chest, keeps the head with headroom, and the set can stand it.
        # 1.90 IS THE FACE. 1.45 crops the chest and the head sits with a hand of headroom; 1.90 puts the face at the
        # top of the frame with a finger of air over the cap -- the cut the reference shorts make on a line ((checked by
        # forcing the class with WU_FORCE_FRAC and looking: at 2.20 the cap touches the top edge, at 1.90 it does not).
        # 1.90 was a crop THROUGH the cap: the opening frame had the brim at the top edge with the crown out of
        # frame, which is a mistake on the first frame of the film and the one frame a viewer is guaranteed to see. 1.70
        # leaves a finger of air over the cap and still reads as an extreme crop.
        import os as _os
        _CYC = tuple(float(v) for v in _os.environ.get(
            "WU_CYC", "1.15,1.45,0.88,1.15,0.58,0.72,0.42,0.88").split(","))   # override exists for the headroom control
        # len(_CYC), NOT 3. The tuple has four classes and the index ran % 3, so the fourth -- 0.72, the tight
        # medium -- was never emitted by any beat. Measured per shot with WU_SHOTSIZE, the film's CLOSE beats came
        # back 0.42 / 0.88 / 0.58 and nothing between 0.62 and 0.86: a class that exists in this line and nowhere
        # in the picture.
        frac = _CYC[_ci % len(_CYC)] if bb["name"] in CLOSE else 0.34
        _ci += 1 if bb["name"] in CLOSE else 0
        if bb["name"] in LOW:
            frac = 0.56
        # AFTER the LOW override, not before it: the three LOW beats are asked for 0.56 and the first version of this
        # record wrote 0.34 for them, which reads as a 0.22 misframe on three shots that framed exactly what they asked.
        # NO TWO SHOTS IN A ROW AT THE SAME SIZE. Two consecutive wides of the same street with the same man at the
        # same height in frame is a camera nudge, not a cut -- the frames read as nearly identical and the eye has to
        # re-find him. Every beat that lands on the previous beat's class steps one rung of the ladder instead.
        if abs(frac - _prev_frac) < 0.10:
            frac = 0.62 if _prev_frac < 0.50 else 0.34
        _prev_frac = frac
        WANT[bb["name"]] = frac
        # THE LENS THE FILM ACTUALLY USES. This formula was written for a 58 degree lens and the shots are emitted at
        # FOV = 40: every figure came out 1.47x larger than the class asked for, so 0.45 and 0.75 both rendered near
        # 0.66, failed the framing guard's composition test, and were re-aimed to the guard's own 0.62 -- which is why
        # one frame per shot measured 0.60 on fourteen of twenty-three shots with nothing outside 0.53..0.62. The
        # authored variety was real and the arithmetic was measuring a wider lens than the one on the camera.
        # 2.11, THE HEIGHT THE FRAMING GUARD MEASURES. This formula used a 1.92 m figure while toon_framing_holds
        # projects 0.034..2.110, so every class rendered 1.099x bigger than it asked for: a 0.88 close-up reached 0.97,
        # failed the guard's 0.92 ceiling, and was re-aimed to the guard's own 0.62 -- which is why every CLOSE beat in
        # film2 measured 0.60 whatever the cycle said. One constant, and it is the one the guard uses.
        d = 2.11 / (2.0 * _m.tan(_m.radians(FOV) / 2.0) * frac)
        az = _m.atan2(bb["cam"][0] - ax_, bb["cam"][2] - az_)
        if bb["name"] in CLOSE:
            az += (0.56 if (_bi % 2) else -0.56)   # 32 degrees, alternating side
        # AND A DRIFT, because alternating can still land two beats on the same angle when the side turns above cancel
        # it -- one cut in forty came back 0.2 degrees and one class apart, two frames the eye cannot tell apart.
        az += 0.13 * (_bi % 3)
        # SIDES, NOT ANGLES. Measured with tools/coverage.c: 29 shots, one location, and 25 of them inside a 66.5 deg
        # arc -- the film shoots one side of one man for a minute, which is why a sheet of it reads as a talking head
        # however many sizes the ladder hits. These beats turn the lens a quarter turn around him instead: same
        # distance, same eye height, the street running across the frame behind instead of a shopfront square to it.
        # Alternate the direction so the film sees both of his sides, not one side from further away.
        if bb["name"] in SIDE:
            az += _m.radians(115.0 if (_bi % 2) else -115.0)
        eye_y = 0.92 if bb["name"] in LOW else 1.28
        look_y = 1.46 if bb["name"] in LOW else 1.26
        if frac > 1.05:
            # A CROP LOOKS AT THE FACE, NOT AT THE CHEST. Aimed at 1.26 a 1.15 figure puts the head above the top edge
            # and the guard's head test refuses it -- correctly, because that is a crop through the skull, not a
            # close-up. At 1.70 the head is inside with headroom and the feet are what leaves the frame.
            eye_y, look_y = 1.52, 1.70
        if __import__("os").environ.get("F2DBG"):
            print("beat %-8s class=%s frac=%.2f d=%.2f" % (bb["name"], "CLOSE" if bb["name"] in CLOSE else ("LOW" if bb["name"] in LOW else "-"), frac, d))
        bb["cam"] = (ax_ + _m.sin(az) * d, eye_y, az_ + _m.cos(az) * d)   # 1.28, from 1.55: at 1.55 on a 1.9 m subject the
            # lens sat above his chest and put the horizon high, which filled the bottom 40% of every portrait frame with empty
            # pavement. Lowering the eye drops the horizon and trades that dead foreground for buildings behind him.
        bb["look"] = (ax_, look_y, az_)

    # INSERTS: THE THING THE LINE IS ABOUT, ON ITS OWN. tools/coverage.c reports every run that no shot leaves the
    # street, and the story's turning point is a car with a name tag on it -- described in the dialogue, seen only as a
    # red shape behind a man's shoulder. An insert is a shot with no obstruction ask: it names its own eye and its own
    # aim, and WANT is cleared so framing_cam leaves the camera where the writer put it, which is the same path the
    # authored-camera shots already use. The caption keeps playing over it, because the line is what the shot is for.
    INSERTS = {
        # THE DOOR. The film is about a door and the set had none -- "THE BASEMENT" played over an empty room, because
        # every shot aimed at the lead. Now the geometry has a door on the back wall (film_sets.c) and these three
        # inserts photograph the thing each line names: the door on "one door in the hall", the top of the door with
        # its frame on "the fourth floor", and the counter on "into my kitchen".
        "rule":  ((-1.43, 1.10, -1.05), (-1.43, 1.02, -5.98)),
        "v1":    ((-1.43, 1.45, -2.05), (-1.43, 1.34, -5.98)),
        # THE DOOR AGAIN, FROM THE SIDE, on "it opened into my kitchen". The counter was built and
        # photographed three times and never read as a kitchen: a light top face in the same key as the floor merges
        # with it, so the objects appeared to stand on the floor. A door reads instantly at any angle, and the line is
        # about the door opening, so the shot is the door -- off-centre, closer, so it is not the same frame twice.
        "back":  ((-0.10, 1.28, -3.10), (-1.60, 1.06, -5.98)),
    }
    beats = W.align_beats(BEATS, words)

    # THE INSERTS ARE APPLIED TO THE ALIGNED BEATS, NOT TO BEATS. align_beats returns its own dicts, so staging
    # written onto BEATS before the call is thrown away -- and the two new inserts (street, pavement) came back
    # with the actor standing in them while the car insert looked clean only because its lens points away from
    # the stand. Same body, moved after the copy.
    if os.environ.get("F2DBG"):
        print("names:", [b["name"] for b in beats])
    def _insert_for(nm):
        # align_beats SPLITS a long line into two shots and suffixes the second one ("back" -> "back2"), so an
        # exact-name match leaves half of an insert as an ordinary portrait -- which is exactly what the kitchen
        # line did: one half photographed the counter, the other half photographed a wall.
        # EXACT NAME ONLY. align_beats names a split beat "rule" then "rule2", so a prefix test makes BOTH halves of a
        # six-word line a cutaway -- three inserts became six door shots in a row, and the actor vanished from his own
        # film. One insert, then the line's second half returns to the face: cutaway, reaction.
        return INSERTS.get(nm)
    for bb in beats:
        _ins = _insert_for(bb["name"])
        if _ins is not None:
            cam_, look_ = _ins
            bb["cam"], bb["look"] = cam_, look_
            # THE CAST GOES SOMEWHERE ELSE, or the insert is a portrait. A beat with no mark of its own puts the actor
            # AT THE LOOK POINT -- which for this insert is the car's tag, so he stood inside the insert and measured
            # 1.048 of frame height in it. Pinned to the street mark instead: he is 4 m behind the lens, out of shot.
            # FAR IS NOT "ELSEWHERE", IT IS "NO MARK", and a beat with no mark puts the cast AT THE LOOK POINT -- so
            # pinning an insert to FAR still staged the actor inside his own insert, twice measured. He goes to a real
            # corner of the street instead: 12 m away and off the lens axis, so the frame is the prop and only the prop.
            AWAY = (-4.2, 0.0, 2.4)   # inside the room, behind the insert lens: a real mark, not "no mark"
            bb["a"] = (AWAY, 0.0)
            bb["b"] = (AWAY, 0.0)
            WANT[bb["name"]] = -1.0
            if os.environ.get("F2DBG"):
                print("insert", bb["name"], "cam", bb["cam"], "a", bb["a"], "stand_on", bb.get("stand_on"))   # negative: an insert, not a size class -- the C guard skips framing on it




    for i, b in enumerate(beats):
        b["start"] = 0.0 if i == 0 else b["t0"] - 0.18
        b["end"] = (beats[i + 1]["t0"] - 0.18) if i + 1 < len(beats) else (b["t1"] + 1.40)
    # monotone and long enough to cut to: a loosely-matched single word can end AFTER the next beat starts,
    # which produced a negative duration and a shot the film record rejected
    for i, b in enumerate(beats):
        if i > 0:
            b["start"] = max(b["start"], beats[i - 1]["start"] + 0.45)
        b["end"] = max(b["end"], b["start"] + 0.45)
    # THE HOLD LIMIT. A beat is one line of the voice, and a line can run five seconds; the film then holds one still
    # frame for five seconds, which is where a short stops being cut and becomes a pause for the viewer to leave on.
    # Measured with tools/pace.c: this film held 4.74 s, why 5.66, toon 5.83, film10 5.98, against a reference that
    # cuts 5 s into four shots. So a beat past 3 s is CUT AT ITS OWN MIDPOINT into two shots: same line, same place,
    # second half 0.78 of the distance -- a push-in on the same axis, which is the cheapest cut that reads as a cut
    # and does not need a new camera. The second half gets its own class in WANT so the framing gate still compares
    # the ask it emitted with the size the frame got.
    # (ON SHOT SPAN, NOT VOICE SPAN: the first version cut where t1 - t0 passed 3 s, and the shot is end - start --
    #  the gap to the next line belongs to this shot, so a 2.0 s line can still be a 4.0 s hold. One cut out of 23.)
    # 2.0 IS THE SHIPPED VALUE, measured against the references: at 3.0 the film was 29 shots mean 2.059 median 2.020,
    # and "In this town there is only one rule" cuts at mean 1.03 / median 0.92 with nothing past 2.27 s. At 2.0 this
    # film is 41 shots, mean 1.457, median 1.410, longest 2.370. WU_HOLD overrides it for an experiment.
    HOLD = float(os.environ.get("WU_HOLD", "2.0"))
    PUSH = 0.78
    cut_beats = []
    for b in beats:
        span = b["end"] - b["start"]
        if span <= HOLD:
            cut_beats.append(b)
            continue
        mid = b["start"] + span * 0.5
        ws = b["text"].split()
        half = max(1, len(ws) // 2)
        a = dict(b)
        a["end"] = mid
        a["t1"] = min(b["t1"], mid)
        a["text"] = " ".join(ws[:half])
        c = dict(b)
        c["start"] = mid
        c["t0"] = max(b["t0"], mid)
        c["text"] = " ".join(ws[half:])
        c["wi"] = b["wi"] + half
        c["wn"] = max(0, b["wn"] - half)
        lx, ly, lz = b["look"]
        # A CUT, NOT AN ORBIT. Swinging 28 degrees round the subject at the same radius made two consecutive shots of
        # the same character with the camera sliding around him -- on screen that is a pan across a person performed
        # twice, and the note that came back was "jarring, hurts my eyes". The second half now changes SIZE on the same
        # eye line: a cut in or a cut out, the same subject at a different distance, which the eye reads as a cut. The
        # class is close to the reciprocal of the distance, so the distance follows from the two classes.
        dx, dz = b["cam"][0] - lx, b["cam"][2] - lz
        d = math.hypot(dx, dz) or 1.0
        w0 = WANT.get(b["name"], 0.0)
        if w0 > 0.0:
            # A RUNG IS 40 PERCENT, NOT 20. Pushing 22 percent made the second half the same shot a little nearer --
            # two frames of one man at one size with the camera nudged, which is the note that came back. Each pair now
            # changes the class by at least a third of the larger class.
            if w0 <= 0.45:
                wt = 0.72          # wide -> close medium
            elif w0 >= 0.80:
                wt = 0.45          # close -> medium
            elif w0 > 0.55:
                wt = 0.34          # medium -> wide
            else:
                wt = 0.88          # medium-wide -> close
            nd = max(2.05, d * (w0 / wt))
            k = nd / d
            c["cam"] = (lx + dx * k, b["cam"][1], lz + dz * k)
            c["name"] = b["name"] + "#2"
            WANT[c["name"]] = wt
        else:
            # NO CLASS ASKED FOR means no ladder to walk, and skipping the move entirely left the second half as an
            # exact copy of the first -- same camera, same subject, a cut between two identical frames. Push in a
            # fifth of the radius, or pull back when there is not a fifth to give.
            nd = d * 0.62 if d * 0.62 >= 2.05 else d * 1.60
            k = nd / d
            c["cam"] = (lx + dx * k, b["cam"][1], lz + dz * k)
        cut_beats += [a, c]
    beats = cut_beats

    # A NUDGE IS NOT A CUT. Two shots can still land on the same size class after the ladder step and the split --
    # the split's second half steps the class and can collide with the next beat's -- and if the angle between them is
    # small the pair reads as the camera sliding around the same person, which is the "panning across him twice" note.
    # Any such pair gets its second shot turned 40 degrees around its own look point: the class stays (the ladder is
    # honest), the size stays, and the two frames become two sides of him instead of one nudge.
    def _cls(bb):
        w = WANT.get(bb["name"], 0.0)
        if w > 0:
            return w
        d = math.dist((bb["cam"][0], bb["cam"][2]), (bb["look"][0], bb["look"][2]))
        return 1.0 / max(d, 0.01)

    _nudge = 0
    for i in range(1, len(beats)):
        p_, c_ = beats[i - 1], beats[i]
        if WANT.get(c_["name"], 0.0) < 0 or WANT.get(p_["name"], 0.0) < 0:
            continue
        if abs(_cls(c_) - _cls(p_)) >= 0.10:
            continue
        lx2, lz2 = c_["look"][0], c_["look"][2]
        dx2, dz2 = c_["cam"][0] - lx2, c_["cam"][2] - lz2
        a2 = math.atan2(dx2, dz2)
        ap = math.atan2(p_["cam"][0] - lx2, p_["cam"][2] - lz2)
        da2 = abs(math.degrees(a2 - ap)) % 360.0
        if da2 > 180.0:
            da2 = 360.0 - da2
        if da2 >= 35.0:
            continue
        sgn = 1.0 if (_nudge % 2 == 0) else -1.0
        ang2 = math.radians(da2 + 40.0) * sgn
        ca2, sa2 = math.cos(ang2), math.sin(ang2)
        c_["cam"] = (lx2 + dx2 * ca2 - dz2 * sa2, c_["cam"][1], lz2 + dx2 * sa2 + dz2 * ca2)
        _nudge += 1
    if _nudge:
        print(f"staging: turned {_nudge} nudged pair(s) 40 deg to stop the camera sliding round the subject")

    total = beats[-1]["end"]

    caps = []
    for b in beats:
        auth = [w.strip(",.:;") for w in b["text"].split() if W.norm(w)]
        ws = words[b["wi"]: b["wi"] + b["wn"]]
        if len(ws) == len(auth):
            times = [(w["t0"], w["t1"]) for w in ws]
        else:
            span = max(0.05, b["t1"] - b["t0"])
            times = [(b["t0"] + span * i / len(auth), b["t0"] + span * (i + 1) / len(auth)) for i in range(len(auth))]
        # ONE WORD PER CARD, as the reference does. The old grouping joined up to three words, which is why every
        # card in the film is a phrase: a viewer reads the line instead of watching the cut, and a two-word card has
        # to be re-read when it changes. The reference (@brooklyn9_84, "Our Mountains Stood Up") sets a single word
        # per beat and lets the edit assemble the sentence -- `oldest` / `she` / `cloud` / `only` -- so the eye never
        # re-reads. One word, one card, cut on the word.
        # PHRASE CARDS, NOT WORD CARDS. One card per word was taken from the reference's one-word rule, and the
        # reference earns that rule because its lines are written in it: two adjectives and a noun, cut on the noun.
        # This script is written in sentences, so one word at a time plays as a ticker -- the user's words were "you
        # are writing these in a way that they don't make a lot of sense", and read off the sheet the sequence is
        # AT / 9:14 I / STOPPED / WALKING / THE / STREET / KEPT / GOING, which is a sentence nobody can assemble
        # without hearing it. A card now holds up to three words or twenty characters, and always breaks at the
        # source's own punctuation, so a clause stays a clause.
        # A CARD BREAKS BEFORE A FUNCTION WORD, NOT AT THREE WORDS. Fixed-length cards cut through the phrase:
        # THE STREET KEPT | GOING WITHOUT ME puts the verb on the wrong card and SELL A | DOG STAND splits a noun
        # from its determiner. The next word starting with THE/A/AN/IN/ON/OF/AND/BUT/SO/TO/IT/I/MY/THAT/WITH/AT is a
        # boundary the reader already hears, so the card ends before it once it holds two words; punctuation in the
        # source ends a card wherever it falls. Caps are a ceiling, not the rule.
        FUNC = {"THE", "A", "AN", "IN", "ON", "OF", "AND", "BUT", "SO", "TO", "IT", "I", "MY", "THAT", "WITH",
                "AT", "ME", "WE", "YOU", "HE", "SHE", "WAS", "IS"}
        MAXW, MAXC = 2, 13
        wl = list(zip(auth, times))
        cur = []
        for i, (w, t) in enumerate(wl):
            nxt = wl[i + 1][0].upper() if i + 1 < len(wl) else ""
            cur.append((w, t))
            txt = " ".join(x[0] for x in cur)
            hit_punct = bool(w) and w[-1] in ".,;:!?"
            fnc_break = len(cur) >= 2 and nxt in FUNC
            if hit_punct or fnc_break or len(cur) >= MAXW or len(txt) > MAXC:
                caps.append((txt.upper(), cur[0][1][0], cur[-1][1][1]))
                cur = []
        if cur:
            caps.append((" ".join(x[0] for x in cur).upper(), cur[0][1][0], cur[-1][1][1]))

    last = 0.0

    # A ONE-LETTER CARD IS A MARK, NOT A WORD. In this face "I" renders as a bar and "A" as a wedge: frame 1500 carries a
    # stray yellow tick at the bottom of the frame that is the caption "I" doing its job. The reference's one-word rule
    # still holds for words; a single letter joins its neighbour so it is read as part of something.
    merged = []
    for (txt, a, bb) in caps:
        if len(txt.strip()) <= 1 and merged:
            ptxt, pa, _ = merged[-1]
            merged[-1] = (ptxt + " " + txt.strip(), pa, bb)
        elif len(txt.strip()) <= 1 and not merged:
            carry = (txt, a, bb)
            merged.append(carry)
        else:
            if merged and len(merged[-1][0].strip()) <= 1:
                ptxt, pa, _ = merged[-1]
                merged[-1] = (ptxt + " " + txt.strip(), pa, bb)
            else:
                merged.append((txt, a, bb))
    caps[:] = merged

    # A CARD WITH NO CONTENT WORD IS NOT A CARD, IT IS A STUTTER. Breaking before a function word keeps phrases whole,
    # and it can also leave a card holding only function words -- the sheet showed "IS AN" alone on screen at 7.5 s,
    # under a close-up, with nothing in it to read. Any card whose words are ALL function words joins its neighbour:
    # the previous one if there is one, else the next.
    _F = {"THE", "A", "AN", "IN", "ON", "OF", "AND", "BUT", "SO", "TO", "IT", "I", "MY", "THAT", "WITH", "AT", "ME",
          "WE", "YOU", "HE", "SHE", "WAS", "IS", "ARE", "BE", "AS", "BY", "FOR", "NOT", "NO", "HIS", "HER", "THEY"}

    def _content(t):
        # A TIME IS NOT A CONTENT WORD. "AT 9:14" passed this test because 9:14 is not in the function set, so the
        # card stayed on screen alone over the hook: a stranded half-sentence in the one frame everyone sees. A token
        # with a digit in it does not carry a card on its own; it needs a word to belong to.
        for w in t.split():
            u = w.upper().strip(".,;:!?")
            if u and u not in _F and not any(c.isdigit() for c in u):
                return True
        return False

    _m2 = []
    for card in caps:
        if _m2 and not _content(card[0]):
            ptxt, pa, _ = _m2[-1]
            _m2[-1] = (ptxt + " " + card[0].strip(), pa, card[2])
            continue
        _m2.append(card)
    if len(_m2) > 1 and not _content(_m2[0][0]):
        t0, a0, b0 = _m2[0]
        t1, a1, b1 = _m2[1]
        _m2[0:2] = [(t0 + " " + t1, a0, b1)]
    caps[:] = _m2

    # A CARD MAY NOT END ON A CONNECTIVE. Seen on screen, not in a diff: shot 17 of the film carried "NOT COME SO I" and
    # shot 21 "IT DID NOT", both full width across the lower third, both mid-sentence. The two rules above made them --
    # the splitter correctly broke BEFORE the function word SO, then "SO I" was a card of nothing but function words, so
    # the merge joined it to the PREVIOUS card and hung a connective on the end of a finished phrase. Move the trailing
    # function words forward onto the next card instead, so every card ends on a word the sentence can end on, and a card
    # only keeps a trailing function word when it is the last one in the line.
    for _i in range(len(caps) - 1):
        txt, a, bb = caps[_i]
        ws = txt.split()
        moved = 0
        while len(ws) - moved >= 2 and ws[-1 - moved].strip(".,;:!?").upper() in _F:
            moved += 1
        if moved:
            keep = ws[:len(ws) - moved]
            ntxt, na, nbb = caps[_i + 1]
            caps[_i] = (" ".join(keep), a, bb)
            caps[_i + 1] = (" ".join(ws[len(ws) - moved:]) + " " + ntxt, a, nbb)


    for i, (txt, a, bb) in enumerate(caps):
        a = max(a, last)
        bb = max(bb, a + 0.45)   # 0.45 s minimum: the reference holds a word long enough to read it; at 0.18 s a card
                                 # was six frames and the film flickered words instead of cutting on them
        caps[i] = (txt, a, bb)

        last = bb

    # NO GAPS BETWEEN CARDS. Word timings come from the voice, so a card ends when its word ends and the next begins when
    # its own word does -- which left 0.1 to 0.3 s holes where the caption simply vanished. Frame 600 sits in one: "DOG"
    # ends at 19.88 and the next card starts at 20.00, so the word was on screen for 0.45 s and then the frame was empty
    # for the length of a breath. The references hold a word until the next one lands.
    for i in range(len(caps) - 1):
        if 0.0 <= caps[i + 1][1] - caps[i][2] < 1.10:   # 0.35 left an 0.80 s hole at frame 600, between a word and the
                                                        # next line of dialogue; a held word through a pause is what the
                                                        # references do, an empty screen for 24 frames is not
            caps[i] = (caps[i][0], caps[i][1], caps[i + 1][1])

    # A ONE-WORD CARD IS A SYLLABLE, NOT A LINE. Thirteen of this film's sixty-four cards were a single mid-sentence
    # word -- AGO, SAID, THERE, OPENED, BEHIND, CAME, PAY, YES, MORNING, ROOM, DOES -- which plays as a stutter on
    # screen even though every card is spelled correctly and the cards joined still equal the script, which is all
    # caption_gate was asking. Merge it forward unless the next card is already long, in which case it goes back.
    _merged = 0
    _i = 0
    while _i < len(caps) - 1 and len(caps) > 1:
        txt, a0, b0 = caps[_i]
        if len(txt.split()) == 1:
            ntxt, na, nb = caps[_i + 1]
            if len(ntxt.split()) <= 5:
                caps[_i] = (txt + " " + ntxt, a0, nb)
                del caps[_i + 1]
                _merged += 1
                continue
            if _i > 0:
                ptxt, pa, pb = caps[_i - 1]
                caps[_i - 1] = (ptxt + " " + txt, pa, b0)
                del caps[_i]
                _merged += 1
                continue
        _i += 1

    # ---- THE MOUTH ENVELOPES. -------------------------------------------------------------
    # TOON_ENV_N has been 0 in every film this tree has ever generated, so `env_at` returned 0.0 on every frame of every
    # shot and the animated mouth never opened once: the lipsync path was wired, compiled, and fed an empty table. The
    # word timings in `caps` come from the voice track itself, so the fix is to sample an envelope out of the same track
    # the captions are cut on -- one span per shot, one span sample per 1/60 s, silence between words.
    # THE MOUTH FOLLOWS THE VOICE, NOT THE SPELLING. The first envelope was synthesised from the caption text: 0.92
    # for every vowel, 0.14 for consonants, 0.05 for m/b/p, laid out across each caption's span and concatenated shot
    # by shot. Nothing in it knew the loudness of the track, and the per-shot concatenation dropped every pause between
    # beats, so the table drifted out of the film as it went. Measured with tools/audio_rms.c against the mix: mouth
    # versus voice correlation 0.031, 150 of 306 silent frames with an open mouth. This samples the voice track itself
    # at 60 Hz, over the whole film, indexed by absolute time.
    ENV_RATE = 60          # not RATE: that name is the audio sample rate in this file and shadowing it broke the ffmpeg call
    _hop = max(1, int(round(RATE / ENV_RATE)))
    _a = np.abs(np.asarray(x, dtype=np.float32))
    _nf = max(1, len(_a) // _hop)
    _rms = np.array([float(np.sqrt(np.mean(_a[k * _hop:(k + 1) * _hop] ** 2))) for k in range(_nf)])
    # A NOISE FLOOR, or the mouth breathes on room tone; then a square root, because a mouth follows syllables and RMS
    # is dominated by peaks. 0.02 is the level the silence between lines sits at in this mix.
    _fl = 0.02
    _pk = float(_rms.max()) or 1.0
    _e = np.clip((_rms - _fl) / max(1e-4, _pk - _fl), 0.0, 1.0) ** 0.65
    # two passes of a 3-tap: a mouth does not step between phonemes, it slides
    for _ in range(2):
        _o = _e.copy()
        _o[1:-1] = (_e[:-2] + 2.0 * _e[1:-1] + _e[2:]) * 0.25
        _e = _o
    env_floats = [round(float(v), 3) for v in _e]
    env_spans = [(0, len(env_floats))]
    env_talk = [1 if any(max(t0, b["start"]) < min(t1, b["end"]) - 0.01 for (_, t0, t1) in caps) else 0
                for b in beats]

    with open(os.path.join(HERE, "film4_script.h"), "w") as f:
        f.write("/* GENERATED by tools/film2_build.py — do not edit. */\n#ifndef FILM2_SCRIPT_H\n#define FILM2_SCRIPT_H\n\n")
        f.write(f"#define TOON_SHOT_N {len(beats)}\n#define TOON_W {W_}\n#define TOON_H {H_}\n#define TOON_ENV_RATE 60\n")
        f.write(f"#define TOON_TOTAL {total:.3f}f\n#define TOON_ENV_N {len(env_spans)}\n")
        # THE SENTENCE THE FILM IS SAYING, in one string, so a gate can rebuild it from the cards and compare. One
        # word per card, then fixed three-word cards, both shipped sequences that a viewer cannot assemble back into
        # this text without the voice; this is the text, and if the cards do not spell it, the cards are wrong.
        script_text = " ".join(b["text"] for b in BEATS).replace('"', "'")
        f.write('#define TOON_SCRIPT_TEXT "%s"\n' % script_text)
        # the shot table carries the class the script asked for (see WANT), and toon.c prints it only where the table
        # has one -- the other films' tables are older and do not, and toon.c is shared by all of them.
        f.write("#define TOON_SHOT_WANT 1\n\n")
        f.write("typedef struct {\n    int set;\n    float dur;\n    float cam[3], look[3];\n    float fov;\n"
                "    float ax, az, bx, bz, ayaw;\n    float cx, cz, byaw;\n"
                "    int pose_a, pose_b, talker;\n    int line;\n    float line_t0;\n    int night;\n"
                "    float light_strength, light_dist, expo;\n"
                "    const char *tag_a, *tag_b, *panel;\n    int fx;\n    int lamp, train_x10, train_two;\n"
                "    const char *tag_c;\n    float tagc[3];\n    float car_x;\n    int stand_on;\n    float want;\n} ToonShot;\n\n")
        f.write("typedef struct { int off, n; } ToonEnvSpan;\n")
        f.write("typedef struct { const char *text; float t0, t1; } ToonCaption;\n\n")
        f.write("static const ToonShot TOON_SHOT[%d] = {\n" % len(beats))
        for bi, b in enumerate(beats):
            a_, ayaw = b["a"]
            bb, byaw = b["b"]
            f.write('    { %d, %.3ff, {%.3ff,%.3ff,%.3ff}, {%.3ff,%.3ff,%.3ff}, %.1ff, '
                    '%.3ff,%.3ff, %.3ff,%.3ff, %.3ff, %.3ff,%.3ff, %.3ff, '
                    '%d, %d, %d, %d, 0.000f, 0, %.3ff, %.1ff, 0.660f, '
                    '"%s", "%s", "%s", %d, 0, 0, 0, "%s", {%.3ff,%.3ff,%.3ff}, %.3ff, %d, %.3ff },\n' % (
                        SETS.get(b.get("set") or "CITY", SETS["CITY"]), b["end"] - b["start"],
                        b["cam"][0], b["cam"][1], b["cam"][2], b["look"][0], b["look"][1], b["look"][2], FOV,
                        a_[0], a_[2], a_[0], a_[2], ayaw,
                        bb[0], bb[2], byaw,
                        POSES[b["pa"]], POSES[b["pb"]], env_talk[bi], bi,
                        0.85, 14.0,
                        b["tag_a"], b["tag_b"], b["panel"], b["fx"],
                        b["tag_c"] or "", *b["tagc"], b["car_x"], b["stand_on"], WANT.get(b["name"], 0.0)))
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[%d] = {\n" % len(env_spans))
        for (off, n) in env_spans:
            f.write("    { %d, %d },\n" % (off, n))
        f.write("};\n")
        f.write("static const float TOON_ENV[%d] = {\n" % max(1, len(env_floats)))
        for i in range(0, max(1, len(env_floats)), 12):
            f.write("    " + ", ".join("%.3ff" % v for v in env_floats[i:i + 12]) + ",\n")
        f.write("};\n\n")
        f.write("#define TOON_CAPTION_N %d\n" % len(caps))
        f.write("static const ToonCaption TOON_CAPTION[%d] = {\n" % len(caps))
        for text, t0, t1 in caps:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'"), max(0.0, t0), t1))
        f.write("};\n\n")
        # EVERY WORD'S OWN ONSET. The one-word setter was dividing each CARD by character count, which puts the word
        # on screen somewhere inside the card rather than on the word. The transcript already knows when each word is
        # said, so the table carries it and the renderer picks by time: the card is the fallback, the word is exact.
        _ws = []
        for w in words:
            wt = (w.get("w") or w.get("word") or w.get("text") or "").strip().upper()
            if not wt: continue
            a0 = float(w.get("t0", w.get("start", 0.0))); a1 = float(w.get("t1", w.get("end", a0 + 0.25)))
            if a0 >= total: continue
            _ws.append((wt, max(0.0, a0), min(total, a1)))
        f.write("#define TOON_WORD_N %d\n" % len(_ws))
        f.write("static const ToonCaption TOON_WORD[%d] = {\n" % max(1, len(_ws)))
        for text, t0, t1 in _ws:
            f.write('    { "%s", %.3ff, %.3ff },\n' % (text.replace('"', "'").replace("%", "%%"), t0, t1))
        if not _ws:
            f.write('    { "", 0.0f, 0.0f },\n')
        f.write("};\n\n#endif\n")

    # audio
    n = int((total + 0.4) * RATE)
    bus = np.zeros(n, dtype=np.float32)
    bus[: len(voice)] += voice[: n]
    tt = np.arange(n) / RATE
    rng = np.random.default_rng(21)

    def add(src, at):
        i0 = int(max(0.0, at) * RATE)
        ln = min(len(src), n - i0)
        if ln > 0:
            bus[i0:i0 + ln] += src[:ln]

    bed = np.convolve(rng.standard_normal(n).astype(np.float32), np.ones(700, dtype=np.float32) / 700.0, mode="same")
    bed = bed * (0.055 + 0.018 * np.sin(2 * np.pi * 0.06 * tt)).astype(np.float32)
    # THE DRONE IS NOT THE SOUND BED, and mixing the two was why the gaps still measured -40 dB after the noise
    # floor was gated. This four-note figure is a 1.5 s decaying tone every 1.6 s -- it never stops, so it filled
    # every written silence. It goes into its own array now and takes the same gate as the noise floor.
    mus = np.zeros(n, dtype=np.float32)
    for i in range(int(total / 1.6) + 1):
        f0 = [220.0, 261.63, 196.0, 174.61][i % 4]
        ln = int(1.5 * RATE); t = np.arange(ln) / RATE
        env = np.minimum(1.0, t * 8.0) * np.exp(-t * 1.7)
        _sig = (0.030 * env * (np.sin(2 * np.pi * f0 * t) + 0.3 * np.sin(4 * np.pi * f0 * t))).astype(np.float32)
        _i0 = int(max(0.0, i * 1.6) * RATE)
        _ln = min(len(_sig), n - _i0)
        if _ln > 0: mus[_i0:_i0 + _ln] += _sig[:_ln]

    for b in beats:
        nm = b["name"]
        if nm == "hook":
            add(W.sfx_tick(f=1800.0, amp=0.10), b["start"] + 0.1)
            add(W.sfx_rumble(dur=1.2, amp=0.09), b["start"])
        elif nm in ("pass", "rule", "grab"):
            add(W.sfx_rumble(dur=1.0, amp=0.06), b["start"])
        elif nm == "delete" or nm == "back":
            add(W.sfx_clank(amp=0.10, f=760.0), b["start"] + 0.2)
        elif nm in ("v1", "v2", "v3"):
            add(W.sfx_tick(f=2200.0, amp=0.07), b["start"] + 0.08)
        elif nm == "pave":
            add(W.sfx_rumble(dur=1.4, amp=0.07), b["start"])
        elif nm == "noticed" or nm == "edited":
            add(W.sfx_clank(amp=0.13, f=520.0), b["start"] + 0.15)
        elif nm == "gone" or nm == "me":
            add(W.sfx_crash(dur=0.5, amp=0.16), b["start"] + 0.1)
        elif nm == "came" or nm == "cartag":
            add(W.sfx_rumble(dur=1.3, amp=0.11), b["start"] - 0.1)
        elif nm == "sodo":
            add(W.sfx_crash(dur=1.1, amp=0.26), b["start"])
        if b["fx"]:
            add(W.sfx_clank(amp=0.09, f=420.0), b["start"])

    vmask = np.abs(voice[: n]) if len(voice) >= n else np.pad(np.abs(voice), (0, n - len(voice)))
    duck = np.clip(1.0 - 1.5 * np.convolve(vmask, np.ones(1200, dtype=np.float32) / 1200.0, mode="same"), 0.40, 1.0)
    # TRUE SILENCE IN THE GAPS, not a bed turned down. The reference's spaces between lines measure rms 0.0000 --
    # digital zero -- and our mix was leaving the lowpassed noise drone running at about -40 dB under them, so the
    # rhythm was authored in the voice track and then filled back in by the mix. The gate opens on a 20 ms ramp
    # before speech and closes 60 ms after it (the same envelope the mouth uses), so the bed sits UNDER the line
    # and simply is not there between lines. No click: the ramp is on the gain, not a hard multiply.
    env = np.convolve(vmask, np.ones(360, dtype=np.float32) / 360.0, mode="same")
    gate = np.clip((env - 0.004) / 0.010, 0.0, 1.0)
    ramp = int(0.020 * RATE)
    gate = np.convolve(gate, np.ones(ramp, dtype=np.float32) / ramp, mode="same")
    mix = bus * 0.94 + (bed * duck + mus) * gate
    mix = np.tanh(mix * 1.1) * 0.94
    W.write_wav(f"{TMP}/mix_final.wav", mix)
    print(f"mix peak {np.abs(mix).max():.3f} rms {np.sqrt((mix**2).mean()):.3f}")
    print(f"total {total:.2f}s, {int(total*FPS+0.5)} frames, {len(caps)} captions")


if __name__ == "__main__":
    main()
