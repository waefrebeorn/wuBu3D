#!/usr/bin/env python3
"""subject_x — where the subject actually is in a rendered frame, measured from the pixels.

Stage 4 of the rework, first check. TOON_PROBE reports the subject's x from the shot's marks and the camera, and
it disagreed with the eye: it said 0.59 while the character's head sat near the right edge. Both could be true if
the probe measures the pre-motion camera, so this measures the picture instead -- ground truth, no camera maths.

Usage:  subject_x.py frame.png [--grown]      (grows a mini QA atlas: x, bbox, edge clipping, headroom)
Exit 0 if inside the safe band, 1 if not, so it can be a gate.

Method: decode to rgb24 with ffmpeg, classify the subject by the film's own cast colours (blue shirt, red hat,
skin), take the centroid and bbox of those pixels, ignore everything else. It is a colour classifier, not a
vision model: it works because our cast wears fixed flat colours, and it will not work on a photographic frame --
which is exactly why the CLIP check exists as well.
"""
import subprocess
import sys

W = H = 0


def rgb(path):
    global W, H
    probe = subprocess.run(
        ["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height",
         "-of", "csv=p=0", path], capture_output=True, text=True, check=True)
    W, H = [int(x) for x in probe.stdout.strip().split(",")[:2]]
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         capture_output=True, check=True).stdout
    return raw


def is_subject(r, g, b):
    # blue shirt  (teal-cyan, saturated)
    if b > 110 and g > 90 and r < 90:
        return True
    # red beanie
    if r > 150 and g < 70 and b < 70:
        return True
    # skin
    if r > 180 and 120 < g < 190 and 100 < b < 170:
        return True
    return False


def main():
    if len(sys.argv) < 2:
        print("usage: subject_x.py frame.png", file=sys.stderr)
        return 2
    path = sys.argv[1]
    raw = rgb(path)
    n = W * H
    xs, ys, count = 0, 0, 0
    minx, maxx, miny, maxy = W, -1, H, -1
    for i in range(n):
        r, g, b = raw[3 * i], raw[3 * i + 1], raw[3 * i + 2]
        if is_subject(r, g, b):
            x, y = i % W, i // W
            xs += x
            ys += y
            count += 1
            if x < minx: minx = x
            if x > maxx: maxx = x
            if y < miny: miny = y
            if y > maxy: maxy = y
    if not count:
        print(f"{path}: no subject pixels found (colour classifier missed -- this frame has no cast in it)")
        return 1
    cx, cy = xs / count / W, ys / count / H
    left, right = minx / W, 1.0 - (maxx / W)
    top, bottom = miny / H, 1.0 - (maxy / H)
    clip = []
    if minx <= 1: clip.append("left")
    if maxx >= W - 2: clip.append("right")
    if miny <= 1: clip.append("top")
    if maxy >= H - 2: clip.append("bottom")
    print(f"{path}: subject {count} px  centre x {cx:.2f} y {cy:.2f}  bbox x {left:.2f}-{1 - right:.2f} "
          f"y {top:.2f}-{1 - bottom:.2f}  headroom {top:.2f}  margins L{left:.2f} R{right:.2f}"
          + (f"  CLIPPED: {','.join(clip)}" if clip else ""))
    ok = (0.30 <= cx <= 0.70) and not clip
    print("PASS" if ok else "FAIL (off-centre or clipped)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
