#!/usr/bin/env python3
"""build_film — films/<name>.json in, tools/<name>_script.h out.

Stage 2 of docs/research/REWORK.md, and the thing that ends the five-builders era: a film is data, the header is a
cache derived from it, and nothing in the header is hand-written.

What it produces:
  tools/<name>_script.h   the shot table, the caption table, the word table and the envelope, in the format toon.c
                          already reads (so the renderer needs no new code)
  /tmp/<name>/voice.wav   the real narration: every line synthesised at the register's measured rate, trimmed of
                          edge_tts's padding, laid out with only the gaps the script asked for
  /tmp/<name>/build.json  the manifest a QA stage reads: every shot, every word, the measured rate

Rates are measured, not chosen (docs/research/REGISTERS.md): sparse -20% -> 2.76 w/s, dense +65% -> 4.33 w/s.

usage: build_film.py films/nine.json [--words] [--voice en-US-GuyNeural]
"""
import os as _os, pathlib as _pl
BOX = _pl.Path(__file__).resolve().parents[1]
SCRATCH = _pl.Path(_os.environ.get("TMPDIR", "/tmp"))
TOOLCHAIN = _pl.Path(_os.environ.get("WU_TOOLCHAIN", str(BOX.parent.parent / "shitpost-box")))
import asyncio
import json
import re
import math
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RATES = {"sparse": "-20%", "dense": "+65%"}
TRIM = ("silenceremove=start_periods=1:start_threshold=-45dB:start_silence=0.01,areverse,"
        "silenceremove=start_periods=1:start_threshold=-45dB:start_silence=0.01,areverse")

# SIX CAMERAS ON AN ARC OF ONE RADIUS. The first version put them at six distances and asked the renderer to honour a
# `want` height fraction; the renderer's framing guard ignores that when the actor is already fully visible, so shot 22
# came back with the top of his head cut off while shot 1 was a clean medium. A fixed radius makes every shot the same
# size by construction -- 1.92 m of actor at 3.1 m through a 40 degree lens -- and the variety comes from the ANGLE
# round the actor instead of from the distance.
ACTOR = (0.15, 1.26, 0.15)
RADIUS = 3.10
ANG = (6.0, -14.0, 22.0, -30.0, 34.0, -6.0)      # degrees, measured from straight on


def cam_for(k):
    a = math.radians(ANG[k % len(ANG)])
    return ((ACTOR[0] + RADIUS * math.sin(a), 1.30, ACTOR[2] + RADIUS * math.cos(a)), 0.72)


INSERTS = {   # object -> (eye, look); an insert is a shot of the thing the line is about
    "door":   ((-0.10, 1.28, -3.10), (-1.60, 1.06, -5.98)),
    "street": ((-0.10, 1.28, -3.10), (-1.60, 1.06, -5.98)),
}


def dur(path):
    out = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", path],
                         capture_output=True, text=True).stdout.strip()
    return float(out or 0)


def say(text, path, rate, voice):
    """Speak a line AND return its word boundaries.

    edge_tts emits a WordBoundary event per word with an offset in 100 ns units, which is the same clock as the audio
    file and needs no transcription pass. Before this, word times came from whisper (minutes a film) or from dividing a
    line by its character count (wrong, and it put every cut in the wrong place: measured median 0.470 s from any word
    onset, against the lane's 0.120 s)."""
    import edge_tts

    async def go():
        words = []
        c = edge_tts.Communicate(text, voice, rate=rate)
        with open(path, "wb") as fh:
            async for chunk in c.stream():
                if chunk["type"] == "audio":
                    fh.write(chunk["data"])
                elif chunk["type"] == "WordBoundary":
                    words.append((chunk["text"],
                                  chunk["offset"] / 1e7,
                                  (chunk["offset"] + chunk["duration"]) / 1e7))
        return words
    return asyncio.run(go())


def main():
    film_path = sys.argv[1]
    film = json.load(open(film_path))
    name = os.path.splitext(os.path.basename(film_path))[0]
    reg = film.get("register", "sparse")
    rate = os.environ.get("WU_TTS_RATE", RATES.get(reg, "-20%"))
    voice = os.environ.get("WU_VOICE", "en-US-GuyNeural")
    work = f"/tmp/{name}"
    os.makedirs(work, exist_ok=True)

    beats = film["beats"]
    lines, t = [], 0.0
    for i, b in enumerate(beats):
        mp3, wav = f"{work}/l{i:02d}.mp3", f"{work}/l{i:02d}.wav"
        wb = []
        if not os.path.exists(wav):
            wb = say(b["line"], mp3, rate, voice)
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", mp3, "-af", TRIM, "-ar", "24000", "-ac", "1", wav],
                           check=True)
            json.dump(wb, open(f"{work}/l{i:02d}.words.json", "w"))
        d = dur(wav)
        if not wb and os.path.exists(f"{work}/l{i:02d}.words.json"):
            wb = json.load(open(f"{work}/l{i:02d}.words.json"))
        # the trim at the head shifts every boundary; the shift is the difference between the raw mp3 and the trimmed
        # wav duration only if the tail was the trimmed part, so the head shift is measured directly with silencedetect
        head = 0.0
        sd = subprocess.run(["ffmpeg", "-v", "error", "-i", mp3, "-af", "silencedetect=n=-45dB:d=0.05", "-f", "null", "-"],
                            capture_output=True, text=True).stderr
        m = re.search(r"silence_end: ([0-9.]+)", sd)
        if m and float(m.group(1)) < 0.8:
            head = float(m.group(1))
        words = [(w[0].upper(), max(0.0, w[1] - head), max(0.0, w[2] - head)) for w in wb]
        lines.append({"i": i, "text": b["line"], "wav": wav, "t0": t, "dur": d,
                      "gap": float(b.get("gap", 0.0)), "object": b.get("object"), "words": words})
        t += d + float(b.get("gap", 0.0))
    total = t

    # the voice track: lines and only the gaps the script asked for
    lst = f"{work}/list.txt"
    with open(lst, "w") as fh:
        for ln in lines:
            fh.write(f"file '{ln['wav']}'\n")
            if ln["gap"] > 0:
                sil = f"{work}/g{ln['i']:02d}.wav"
                subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "anullsrc=r=24000:cl=mono",
                                "-t", f"{ln['gap']:.3f}", sil], check=True)
                fh.write(f"file '{sil}'\n")
    voice_wav = f"{work}/voice.wav"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", lst, "-ar", "24000",
                    "-ac", "1", voice_wav], check=True)
    measured = dur(voice_wav)

    # THE BED IS SIX LAYERS NOW, from docs/research/BED_MUSIC.md via tools/bed_synth.py: a detuned sub, a swept drone,
    # a 60 bpm lub-dub, inharmonic ticks, a riser that peaks on the cut and a pink air layer. The one-drone version
    # fixed the measured defect it was written for (zero true silence) and had no shape at all.
    bed = f"{work}/bed.wav"
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "bed_synth.py"), f"{measured:.3f}", bed],
                   check=True, env={**os.environ, "PYTHONPATH": str(TOOLCHAIN / "pylibs")})
    mix_final = f"{work}/mix_final.wav"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", voice_wav, "-i", bed, "-filter_complex",
                    "[1:a]volume=0.30[b];[0:a][b]amix=inputs=2:duration=first:dropout_transition=0:normalize=0," 
                    # THE MIX IS NORMALISED HERE TOO. With the voice no longer halved by amix the mix measured -16.6
                    # LUFS and the master could not lift it: its gain is capped by the true-peak ceiling, so a mix 2 dB
                    # quiet comes back 2 dB quiet. Aiming the mix at the delivery target means the master only polishes.
                    "loudnorm=I=-14.7:LRA=3.0:TP=-2.0,alimiter=limit=-1.8dB:level=disabled[m]", "-map", "[m]", "-ar", "24000", "-ac", "1",
                    mix_final], check=True)
    words_total = sum(len(ln["text"].split()) for ln in lines)

    # word times from the transcript, when asked: the caption table must agree with the audio, not with arithmetic
    word_rows = []
    for ln in lines:
        for w, a, b in (ln.get("words") or []):
            word_rows.append((w, ln["t0"] + a, ln["t0"] + b))
    # edge_tts DOES NOT ALWAYS EMIT WORD BOUNDARIES. On this build every line's boundary list came back empty, so the
    # whole-line fallback silently produced a 24-entry "word" table and put every cut back where it started. If the
    # engine gives no boundaries, transcribe the finished voice track once and cache it: one pass a film, and the
    # boundary is then the real one rather than arithmetic.
    if not word_rows:
        cache = f"{work}/words.json"
        if os.path.exists(cache):
            word_rows = [tuple(x) for x in json.load(open(cache))]
        else:
            from faster_whisper import WhisperModel
            m = WhisperModel("base.en", device="cpu", compute_type="int8")
            segs, _ = m.transcribe(voice_wav, word_timestamps=True, language="en", vad_filter=False, beam_size=1)
            for sg in segs:
                for w in (sg.words or []):
                    word_rows.append((w.word.strip().upper(), round(w.start, 3), round(w.end, 3)))
            json.dump([list(x) for x in word_rows], open(cache, "w"))
    # give each line its own words, so the cut can land on one
    for ln in lines:
        if not ln.get("words"):
            ln["words"] = [(w, a - ln["t0"], b - ln["t0"]) for (w, a, b) in word_rows
                           if ln["t0"] - 0.02 <= a < ln["t0"] + ln["dur"] + ln.get("gap", 0.0)]
    if "--words" in sys.argv and not word_rows:
        from faster_whisper import WhisperModel
        m = WhisperModel("base.en", device="cpu", compute_type="int8")
        segs, _ = m.transcribe(voice_wav, word_timestamps=True, language="en", vad_filter=False, beam_size=1)
        for s in segs:
            for w in (s.words or []):
                word_rows.append((w.word.strip().upper(), w.start, w.end))
    cap_rows = [(ln["text"].upper(), ln["t0"], ln["t0"] + ln["dur"]) for ln in lines]

    # shots: one portrait per line, plus an insert inside the gap of a beat that names an object
    # TWO SHOTS A LINE, because the lane cuts every 1.27-1.41 s and one shot a line measured 2.38 s a shot. A line
    # split down the middle is the cheapest honest way to reach the lane's rate without inventing new pictures: the
    # second half takes the next camera in the list, so every line has a cut inside it.
    shots = []
    for ln in lines:
        # THE CUT GOES ON A WORD. Half a line by duration put the median cut 0.470 s from any word onset, twice the
        # lane's 0.170 s and four times its median against word onsets; the split now lands on the onset of the word
        # nearest the middle of the line.
        ws = ln.get("words") or []
        split = ln["dur"] * 0.5
        if ws:
            mid = ln["dur"] * 0.5
            split = min((w[1] for w in ws), key=lambda t: abs(t - mid))
        for k in range(2):
            (ex, ey, ez), want = cam_for(ln["i"] * 2 + k)
            dur_k = split if k == 0 else (ln["dur"] - split)
            shots.append({"set": 0, "dur": dur_k, "eye": (ex, ey, ez), "look": (0.15, 1.30, 0.15), "want": want,
                          "line": ln["i"], "t0": ln["t0"] + (0.0 if k == 0 else split), "kind": "portrait"})
        if ln["object"] and ln["gap"] >= 0.8:
            eye, look = INSERTS.get(ln["object"], INSERTS["door"])
            ins_d = min(1.2, ln["gap"] - 0.2)
            shots.append({"set": 0, "dur": ins_d, "eye": eye, "look": look, "want": -1.0,
                          "line": ln["i"], "t0": ln["t0"] + ln["dur"] + 0.1, "kind": "insert"})
    # shots must sum to the film: give the remainder to the last shot
    covered = sum(s["dur"] for s in shots)
    shots[-1]["dur"] += max(0.0, total - covered)

    # envelope: the voice's own RMS at 60 Hz, so the mouth moves with the audio instead of on a clock
    env_n = max(60, int(math.ceil(measured * 60)))
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", voice_wav, "-ac", "1", "-ar", "6000",
                          "-f", "s16le", "-"], capture_output=True, check=True).stdout
    samples = [int.from_bytes(raw[i:i + 2], "little", signed=True) for i in range(0, len(raw) - 1, 2)]
    env = []
    for k in range(env_n):
        chunk = samples[k * 100:(k + 1) * 100]
        rms = math.sqrt(sum(s * s for s in chunk) / len(chunk)) / 32768.0 if chunk else 0.0
        env.append(min(0.72, rms * 3.4))

    hdr = os.path.join(ROOT, "tools", f"{name}_script.h")
    with open(hdr, "w") as f:
        f.write(f"/* GENERATED by tools/build_film.py from {os.path.basename(film_path)} — do not edit. */\n")
        f.write(f"#ifndef {name.upper()}_SCRIPT_H\n#define {name.upper()}_SCRIPT_H\n\n")
        f.write(f"#define TOON_SHOT_N {len(shots)}\n#define TOON_W {film.get('width', 540)}\n#define TOON_H {film.get('height', 960)}\n")
        f.write(f"#define TOON_ENV_RATE 60\n#define TOON_TOTAL {measured:.3f}f\n#define TOON_ENV_N 1\n")
        f.write(f"#define TOON_SCRIPT_TEXT \"{film['beats'][0]['line']}\"\n#define TOON_SHOT_WANT 1\n\n")
        f.write("""typedef struct {
    int set;
    float dur;
    float cam[3], look[3];
    float fov;
    float ax, az, bx, bz, ayaw;
    float cx, cz, byaw;
    int pose_a, pose_b, talker;
    int line;
    float line_t0;
    int night;
    float light_strength, light_dist, expo;
    const char *tag_a, *tag_b, *panel;
    int fx;
    int lamp, train_x10, train_two;
    const char *tag_c;
    float tagc[3];
    float car_x;
    int stand_on;
    float want;
    float byaw1;    /* B in-shot turn end yaw (radians); 0 = hold byaw. LAST field */\n    float whiteline;\n    float bx2, bz2;
} ToonShot;

typedef struct { int off, n; } ToonEnvSpan;
typedef struct { const char *text; float t0, t1; } ToonCaption;

""")
        f.write(f"static const ToonShot TOON_SHOT[{len(shots)}] = {{\n")
        for s in shots:
            ax, az = 0.15, 0.15
            if s["kind"] == "insert":
                ax, az = -4.2, 2.4           # the cast stands out of the insert's way
            f.write(f"    {{ {s['set']}, {s['dur']:.3f}f, {{{s['eye'][0]:.3f}f,{s['eye'][1]:.3f}f,{s['eye'][2]:.3f}f}}, "
                    f"{{{s['look'][0]:.3f}f,{s['look'][1]:.3f}f,{s['look'][2]:.3f}f}}, 40.0f, "
                    f"{ax:.3f}f,{az:.3f}f, {ax:.3f}f,{az:.3f}f, 0.050f, 40.000f,40.000f, 0.000f, 0, 0, 1, "
                    f"{s['line']}, 0.000f, 0, 0.850f, 14.0f, 0.660f, \"\", \"\", \"\", 0, 0, 0, 0, \"\", "
                    f"{{0.000f,0.000f,0.000f}}, -999.000f, 1, {s['want']:.3f}f }},\n")
        f.write("};\n\n")
        f.write("static const ToonEnvSpan TOON_ENV_SPAN[1] = {\n    { 0, %d },\n};\n" % env_n)
        f.write(f"static const float TOON_ENV[{env_n}] = {{\n")
        for i in range(0, env_n, 12):
            f.write("    " + ", ".join(f"{v:.3f}f" for v in env[i:i + 12]) + ",\n")
        f.write("};\n\n")
        f.write(f"#define TOON_CAPTION_N {len(cap_rows)}\n#define TOON_WORD_N {len(word_rows) if word_rows else len(lines)}\n\n")
        f.write(f"static const ToonCaption TOON_CAPTION[{len(cap_rows)}] = {{\n")
        for txt, a, b in cap_rows:
            f.write(f'    {{ "{txt}", {a:.3f}f, {b:.3f}f }},\n')
        f.write("};\n\n")
        src = word_rows if word_rows else [(ln["text"].upper(), ln["t0"], ln["t0"] + ln["dur"]) for ln in lines]
        f.write(f"static const ToonCaption TOON_WORD[{len(src)}] = {{\n")
        for txt, a, b in src:
            f.write(f'    {{ "{txt}", {a:.3f}f, {b:.3f}f }},\n')
        f.write("};\n\n#endif\n")

    json.dump({"film": name, "register": reg, "rate": rate, "words": words_total,
               "duration": measured, "wps": words_total / measured if measured else 0,
               "shots": shots, "lines": [{k: v for k, v in ln.items() if k != "wav"} for ln in lines],
               "words_table": [{"w": w, "t0": a, "t1": b} for w, a, b in src]},
              open(f"{work}/build.json", "w"), indent=1)
    print(f"build_film: {name} [{reg} @ {rate}] {len(lines)} lines, {words_total} words, "
          f"{len(shots)} shots, {measured:.2f} s, {words_total / measured:.2f} w/s")
    print(f"  header tools/{name}_script.h   voice {voice_wav}   manifest {work}/build.json")


if __name__ == "__main__":
    main()
