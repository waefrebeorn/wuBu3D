#!/usr/bin/env python3
"""voice_check — speak a film.json with real TTS and measure what the script will actually be.

The timing model in compile_film.py is arithmetic; this is the audio. It synthesises every line at the register's
measured rate, lays the written gaps in, and reports the film's real duration, real words per second, and the real
gap distribution -- so a script can be rejected before a renderer is ever involved.

Rates are measured, not chosen (docs/research/REGISTERS.md):
  sparse  -20%  edge_tts -> 2.76 words/s (film4 measured 2.76 in the container)
  dense   +80%  edge_tts -> 4.41 words/s (the lane measures 4.33-4.39; +60% gives 3.95 and is too slow, +100% is 4.81)

usage: voice_check.py films/nine.json [--out /tmp/nine_voice.wav]
"""
import asyncio
import json
import subprocess
import sys
import os

VOICE = os.environ.get("WU_VOICE", "en-US-GuyNeural")
RATES = {"sparse": "-20%", "dense": "+65%"}


async def _say(text, path, rate):
    import edge_tts
    await edge_tts.Communicate(text, VOICE, rate=rate).save(path)


# TTS PADS EVERY LINE WITH DEAD AIR, AND THE LANE DOES NOT. Measured on this box: a 9-word line synthesised at +80%
# reads 2.28 s of audio, but 0.3-0.5 s of that is trailing silence per line -- across 24 lines that is 8 s of padding,
# which is the whole difference between our 3.51 words/s and the lane's 4.33. The reference's gaps (0.3-0.7 s) are the
# only gaps it has, so ours should be too: each line is trimmed head and tail at -45 dB before the layout.
TRIM = "silenceremove=start_periods=1:start_threshold=-45dB:start_silence=0.01,areverse,silenceremove=start_periods=1:start_threshold=-45dB:start_silence=0.01,areverse"


def trim(src, dst):
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", src, "-af", TRIM, "-ar", "24000", "-ac", "1", dst],
                   check=True)
    return dur(dst)


def dur(path):
    return float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration",
                                 "-of", "csv=p=0", path], capture_output=True, text=True).stdout.strip() or 0)


def main():
    film_path = sys.argv[1]
    film = json.load(open(film_path))
    reg = film.get("register", "sparse")
    rate = os.environ.get("WU_TTS_RATE", RATES.get(reg, "-20%"))
    beats = film["beats"]
    tmp = "/tmp/voice_check"
    os.makedirs(tmp, exist_ok=True)
    parts, t = [], 0.0
    total_words = 0
    for i, b in enumerate(beats):
        mp3 = f"{tmp}/l{i:02d}.mp3"
        wav = f"{tmp}/l{i:02d}.wav"
        asyncio.run(_say(b["line"], mp3, rate))
        d = trim(mp3, wav)
        parts.append(wav)
        total_words += len(b["line"].split())
        t += d + float(b.get("gap", 0.0))
        print(f"  line {i + 1:>2}: {d:5.2f}s + {float(b.get('gap', 0)):.2f} gap   {b['line']}")
    out = "/tmp/voice_check.wav" if "--out" not in sys.argv else sys.argv[sys.argv.index("--out") + 1]
    # concat with exact silence between lines
    lst = f"{tmp}/list.txt"
    with open(lst, "w") as fh:
        for i, (b, mp3) in enumerate(zip(beats, parts)):
            fh.write(f"file '{mp3}'\n")
            g = float(b.get("gap", 0.0))
            if g > 0:
                sil = f"{tmp}/g{i:02d}.wav"
                subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i",
                                f"anullsrc=r=24000:cl=mono", "-t", f"{g:.3f}", sil], check=True)
                fh.write(f"file '{sil}'\n")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", lst,
                    "-ar", "24000", "-ac", "1", out], check=True)
    d = dur(out)
    print(f"{film.get('title')} [{reg} @ {rate}]: {len(beats)} lines, {total_words} words, "
          f"real duration {d:.2f} s, {total_words / d:.2f} words/s -> {out}")
    target = film.get("target_seconds")
    if target:
        print(f"  target {target:.0f}s, error {abs(d - target):.2f}s")
    return 0


if __name__ == "__main__":
    sys.exit(main())
