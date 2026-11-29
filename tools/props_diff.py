#!/usr/bin/env python3
"""props_diff — count the pixels two single-frame Y4M stills disagree about, and by how much.

Used by street_gate for the props probe (WORKQUEUE item 22): the bus and the beacons are the two things the split
moved, and neither is in a published film yet, so the only honest check is "switch the prop and count". The luma
plane is enough: a body that is 0.92,0.68,0.10 in RGB moves luma by far more than the 16-level threshold, and
per-frame dither moves it by two.

Usage: props_diff.py a.y4m b.y4m [--threshold N]   -> prints "<strong> <any> <total>" and exits 0
"""
import sys

W, H = 540, 960


def frame(path):
    with open(path, "rb") as fh:
        b = fh.read()
    i = b.index(b"\n")                  # YUV4MPEG2 header
    i = b.index(b"\n", i + 1)           # first FRAME line
    return b[i + 1:]


def main(argv):
    thresh = 16
    if "--threshold" in argv:
        thresh = int(argv[argv.index("--threshold") + 1])
    a, b = frame(argv[1])[: W * H], frame(argv[2])[: W * H]
    n = W * H
    strong = sum(1 for k in range(n) if abs(a[k] - b[k]) > thresh)
    any_ = sum(1 for k in range(n) if a[k] != b[k])
    print(f"{strong} {any_} {n}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
