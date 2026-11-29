#!/usr/bin/env python3
"""toon_script_check.py — invariants for every generated *_script.h, without rendering a frame.

Every bug this catches has already happened once:

  * a beat that mapped to the same transcript word as its neighbour gave two shots the same start, and the host
    rejected the film ("toon: shot 6 rejected") or collapsed twenty shots into 0.45 s stubs;
  * two captions sharing a window mean one is never seen;
  * a caption longer than the HUD can set runs off the plate;
  * shot durations that do not sum to TOON_TOTAL desynchronise captions from picture.

Run: tools/toon_script_check.py [file ...]      (default: every tools/*_script.h)
Exit 0 only if every file passes; prints one line per violation.
"""
import glob
import os
import re
import sys

MAX_CAPTION = 24          # the HUD plate fits this at 28 px type in 404 px before it clips
MIN_SHOT = 0.30           # a cut shorter than this reads as a dropped frame


def check(path):
    src = open(path).read()
    errs = []

    m = re.search(r"#define TOON_TOTAL ([\d.]+)f", src)
    if not m:
        return ["%s: no TOON_TOTAL" % path]
    total = float(m.group(1))

    shots = re.findall(r"^\s*\{ (\d+), ([\d.]+)f, \{", src, re.M)
    if not shots:
        return ["%s: no TOON_SHOT rows" % path]
    dur = [float(d) for _, d in shots]
    ssum = sum(dur)

    if abs(ssum - total) > 0.02:
        errs.append("%s: shot durations sum to %.2f but TOON_TOTAL is %.2f" % (path, ssum, total))
    for i, d in enumerate(dur):
        if d < MIN_SHOT:
            errs.append("%s: shot %d is %.2fs (< %.2f) — a cut that reads as a dropped frame"
                        % (path, i, d, MIN_SHOT))

    caps = re.findall(r'\{ "([^"]*)", ([\d.]+)f, ([\d.]+)f \}', src)
    if not caps:
        errs.append("%s: no captions" % path)
    last_end = -1.0
    for text, t0, t1 in caps:
        t0, t1 = float(t0), float(t1)
        if t1 <= t0:
            errs.append("%s: caption %r ends before it starts (%.2f..%.2f)" % (path, text, t0, t1))
        if t0 < last_end - 0.001:
            errs.append("%s: caption %r starts at %.2f, before the previous one ends at %.2f"
                        % (path, text, t0, last_end))
        if len(text) > MAX_CAPTION:
            errs.append("%s: caption %r is %d chars (max %d)" % (path, text, len(text), MAX_CAPTION))
        if t1 > total + 0.05:
            errs.append("%s: caption %r runs past the end of the film (%.2f > %.2f)" % (path, text, t1, total))
        last_end = max(last_end, t1)

    # the struct the host compiles against must carry every field the host reads
    fields = ["set", "dur", "cam", "look", "fov", "pose_a", "pose_b", "tag_a", "panel", "lamp", "car_x",
              "stand_on"]
    for f in fields:
        if f not in src:
            errs.append("%s: ToonShot is missing %r" % (path, f))
    return errs


def main(argv):
    paths = argv[1:] or sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                                      "*_script.h")))
    bad = 0
    for p in paths:
        errs = check(p)
        if errs:
            bad += 1
            for e in errs:
                print(e)
        else:
            print("ok  %s" % os.path.basename(p))
    print("%d/%d script headers clean" % (len(paths) - bad, len(paths)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
