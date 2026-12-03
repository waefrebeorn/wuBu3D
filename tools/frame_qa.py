#!/usr/bin/env python3
"""frame_qa — the two checks that would have caught the two defects we shipped, on the pixels.

docs/research/VISION_QA.md ranks these as the cheapest checks in the whole plan (engine-side arithmetic, under
0.1 ms a shot) and they are the ones that matter, because both defects shipped through every gate we had:

  CAPTION OVERLAP     a caption printed across the character's chest. The size gates measured the caption's width
                      and the subject's height, never their boxes. Here: the caption's own pixels (near-white in the
                      middle band) against the subject's pixels (the cast's flat colours), and the fraction of the
                      caption box the subject covers. The reference measured 1,635 distinct colours in a defective
                      caption band; over 300 says the word is sitting on busy picture.
  EDGE CLIP           a shoulder outside the frame reads fine to a height check. Here: the subject's bbox against
                      each border, with close-ups exempted because the lane legitimately crops a chest.

usage: frame_qa.py <dir-of-pngs> [--cu]
exit 0 if every frame passes, 1 if any fails. Prints one line a frame and a summary.
"""
import glob
import os
import subprocess
import sys

BAND = (0.42, 0.80)     # where the lane sets its word: measured 0.50-0.65. 0.42 is the floor because the
                        # character's eye whites are pure white too and they sit at 0.30-0.40 -- the first version of
                        # this tool measured them as the caption and reported 100% overlap on every frame.
OVERLAP_FAIL = 0.35     # a third of the glyphs sitting on him is a caption across a body; over the shoulder reads 0-20%
COLOUR_FAIL = 300       # distinct colours in the caption band on a defective frame measured 1,635


def load(path):
    probe = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                            "stream=width,height", "-of", "csv=p=0", path],
                           capture_output=True, text=True, check=True)
    w, h = [int(x) for x in probe.stdout.strip().split(",")[:2]]
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         capture_output=True, check=True).stdout
    return w, h, raw


def is_subject(r, g, b):
    return ((b > 110 and g > 90 and r < 90) or (r > 150 and g < 70 and b < 70)
            or (r > 180 and 120 < g < 190 and 100 < b < 170))


def box_of(points, w, h):
    if not points:
        return None
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    return (min(xs) / w, min(ys) / h, max(xs) / w, max(ys) / h)


def qa(path, closeup=False):
    w, h, raw = load(path)
    subj, cap = [], []
    y0, y1 = int(BAND[0] * h), int(BAND[1] * h)
    band_colours = []
    for y in range(0, h):
        row = y * w
        in_band = y0 <= y < y1
        for x in range(w):
            i = 3 * (row + x)
            r, g, b = raw[i], raw[i + 1], raw[i + 2]
            if is_subject(r, g, b):
                subj.append((x, y))
            elif r > 232 and g > 232 and b > 232:
                if in_band:
                    cap.append((x, y))
            if in_band and (x % 3 == 0):
                band_colours.append((x, y, r, g, b))
    # THE CAPTION IS A HORIZONTAL RUN OF WHITE, NOT EVERY WHITE PIXEL. Teeth, eyes and highlights are white as
    # well, so the caption is taken as the row band in BAND holding the most white pixels, widened by 60% of its own
    # height -- a word is one band of rows, and nothing else in frame is that shape.
    if cap:
        rows = {}
        for x, y in cap:
            rows[y] = rows.get(y, 0) + 1
        peak = max(rows, key=lambda y: rows[y])
        half = max(4, int(0.045 * h))
        cap = [(x, y) for x, y in cap if abs(y - peak) <= half]
    # DISTINCT COLOURS INSIDE THE CAPTION BOX, not across the band: a 3D render's gradient fills the band with
    # hundreds of neighbouring shades whatever the caption is doing, which made this check fail the reference film
    # and every clean frame of ours alike.
    colours = set()
    for x, y, r, g, b in band_colours:
        for cx0, cy0, cx1, cy1 in [(0, 0, 0, 0)]:
            pass
    sb, cb = box_of(subj, w, h), box_of(cap, w, h)
    fails = []
    if not cap:
        return f"{os.path.basename(path):<10} no caption in band", False
    # BOUNDING BOXES ARE USELESS FOR A BODY. The subject's box spans the air beside him too, so every caption in
    # the middle of the frame "overlaps 100%" and the number says nothing. What matters is whether the letters are
    # sitting ON him: for each caption pixel, look 6 px out in four directions and count how many are subject
    # colour. A word over the shoulder reads 0-20%; a word across a chest reads most of the glyph.
    on_body = 0
    total_cap = 0
    for x, y in cap[::2]:
        total_cap += 1
        hits = 0
        # 11 px out, not 6: every glyph carries a 5 px black outline, so a 6 px probe lands in the outline and
        # reads "not on the body" for a word printed straight across a chest. The first version of this check
        # measured 0.0% on every frame, including the one whose word sits on the character.
        for dx, dy in ((-11, 0), (11, 0), (0, -11), (0, 11)):
            xx, yy = x + dx, y + dy
            if 0 <= xx < w and 0 <= yy < h:
                i = 3 * (yy * w + xx)
                if is_subject(raw[i], raw[i + 1], raw[i + 2]):
                    hits += 1
        if hits >= 2:
            on_body += 1
    cover = (on_body / total_cap) if total_cap else 0.0
    clip = []
    if sb:
        if sb[0] <= 0.002: clip.append("L")
        if sb[2] >= 0.998: clip.append("R")
        if sb[1] <= 0.002: clip.append("T")
        if sb[3] >= 0.998 and not closeup: clip.append("B")
    if cb:
        for x, y, r, g, b in band_colours:
            if cb[0] * w <= x <= cb[2] * w and cb[1] * h <= y <= cb[3] * h:
                colours.add((r >> 2, g >> 2, b >> 2))
    if cover > OVERLAP_FAIL:
        fails.append(f"caption on subject {cover * 100:.1f}%")
    if len(colours) > COLOUR_FAIL:
        fails.append(f"busy band {len(colours)} colours")
    if clip:
        fails.append("clip " + ",".join(clip))
    sx = f"{sb[0]:.2f}-{sb[2]:.2f}" if sb else "none"
    line = (f"{os.path.basename(path):<10} caption x {cb[0]:.2f}-{cb[2]:.2f} y {cb[1]:.2f}-{cb[3]:.2f}  "
            f"subject x {sx}  on-body {cover * 100:5.1f}%  band colours {len(colours):>4}  "
            + ("FAIL: " + "; ".join(fails) if fails else "ok"))
    return line, not fails


def main():
    d = sys.argv[1]
    closeup = "--cu" in sys.argv
    files = sorted(glob.glob(os.path.join(d, "*.png")))
    bad = 0
    for f in files:
        line, ok = qa(f, closeup)
        print(line)
        bad += 0 if ok else 1
    print(f"frame_qa: {len(files)} frames, {bad} failing")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
