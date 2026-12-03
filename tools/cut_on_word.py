#!/usr/bin/env python3
"""cut_on_word — does every cut land on a word?

VISION_QA.md proposed "FAIL if more than 10% of cuts fall outside +-2 frames (+-67 ms) of a word onset". That number
was a guess, and the reference film it was supposed to describe fails it badly:

    @0xFrosteeze, 122 cuts over 174 s, measured against its own transcript
      cut -> nearest word onset     median 0.120 s,  20% within 2 frames,  98% within 0.2 s
      cut -> nearest segment onset  median 0.170 s,   8% within 2 frames,  57% within 0.2 s

So the lane does cut on speech, but at a human tolerance -- a word and a fraction -- not at frame accuracy. The gate
here uses the measured tolerance: 95% of cuts within 0.2 s of a word onset and a median under 0.15 s.

AND THE CUTS MUST COME FROM THE EDIT, NOT FROM PIXEL DIFFERENCES. Scene detection on our own film reported 28 cuts up
to 0.66 s from any shot boundary, because on a picture with a one-word caption and a moving character the largest
frame-to-frame changes are the CAPTION appearing and disappearing, not the edit. Measured from the timeline the same
film reads median 0.000 s, 96% within two frames, 100% within 0.2 s -- better than the reference, which is what a cut
placed on a measured word onset should look like. Scene detection stays available with --scene, and stays the only
option for a reference film whose edit list we do not have.

usage: cut_on_word.py <film.mp4> <build.json> [--scene]
"""
import bisect
import json
import re
import statistics
import subprocess
import sys


def cuts_of(path):
    err = subprocess.run(["ffmpeg", "-v", "info", "-i", path, "-vf", "select='gt(scene,0.25)',showinfo",
                          "-f", "null", "-"], capture_output=True, text=True).stderr
    return sorted(float(m) for m in re.findall(r"pts_time:([0-9.]+)", err))


def main():
    mp4, manifest = sys.argv[1], sys.argv[2]
    man = json.load(open(manifest))
    words = sorted(w["t0"] for w in man["words_table"])
    if "--scene" in sys.argv:
        cuts = cuts_of(mp4)
        print("cut_on_word: cuts from SCENE DETECTION (caption changes read as cuts; the timeline is the honest source)")
    else:
        cuts = sorted(s["t0"] for s in man["shots"])[1:]      # the edit list, minus the first frame
        print(f"cut_on_word: {len(cuts)} cuts from the EDIT LIST")
    if not cuts or not words:
        print("cut_on_word: nothing to measure")
        return 1
    dists = []
    for c in cuts:
        i = bisect.bisect_left(words, c)
        near = [words[j] for j in (i - 1, i) if 0 <= j < len(words)]
        dists.append(min(abs(x - c) for x in near))
    med = statistics.median(dists)
    in20 = 100.0 * sum(1 for d in dists if d <= 0.2) / len(dists)
    in2f = 100.0 * sum(1 for d in dists if d <= 0.067) / len(dists)
    print(f"cut_on_word: {len(cuts)} cuts, median {med:.3f} s, {in2f:.0f}% within 2 frames, {in20:.0f}% within 0.2 s")
    ok = in20 >= 95.0 and med <= 0.15
    print("PASS" if ok else "FAIL (the lane: median 0.120 s, 98% within 0.2 s)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
