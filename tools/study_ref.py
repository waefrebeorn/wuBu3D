#!/usr/bin/env python3
"""Deep read of a reference video: shot lengths, palette, caption geometry, in-shot motion.

Streaming. This decoded the whole clip into one array before doing anything:
    ffmpeg | capture_output=True   then   np.frombuffer(raw).reshape(n, H, W, 3)
130 s at 30 fps x 180 x 320 x 3 is 674 MB in the pipe buffer *and* 674 MB as the array; the OOM reaper killed it with
exit 137 and an empty stderr, and that empty stderr is how nineteen references came to be stored as films with no cuts.
Frames are now read one at a time, consecutive-frame differences accumulate as they arrive, and 24 frames are retained by
reservoir sampling for the colour and caption work. Peak memory: one frame plus the reservoir (~4 MB).

fps defaults to 30, the calibrated rate — at 2 fps a cut shorter than 0.5 s is invisible and every shot length comes back
as a multiple of 0.5 s. See docs/CARTOON_CRAFT.md for the anchor the threshold was checked against.

usage: study_ref.py <video> [fps]
"""
import json
import random
import subprocess
import sys

import numpy as np

W, H = 180, 320
THRESH = 12.0
SAMPLE = 24


def frames(path, fps):
    """Yield frames one at a time; the ffmpeg producer is killed when the consumer stops."""
    cmd = ['ffmpeg', '-v', 'error', '-i', path,
           '-vf', 'fps=%g,scale=%d:%d' % (fps, W, H),
           '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    size = W * H * 3
    try:
        while True:
            buf = p.stdout.read(size)
            if len(buf) < size:
                break
            yield np.frombuffer(buf, dtype=np.uint8).reshape(H, W, 3)
    finally:
        try:
            p.stdout.close()
        finally:
            p.kill()
            p.wait()


def cut_list(d, fps, thresh=THRESH):
    """Cuts from the consecutive-frame difference series, with the near-duplicate merge.

    Threshold 12.0, not 18.0: 18 was chosen for 2 fps sampling and undercounts at 30 fps by about 2x. The anchor is a
    hand count — 30 frames at 2 fps over the first 15 s of jizelle_patriot's short show 10 distinct setups = 1.5 s mean
    shot, and threshold 12 at 30 fps reproduces it (1.56 s)."""
    idx = [i + 1 for i in range(len(d)) if d[i] > thresh]
    keep = []
    for i in idx:
        if keep and i - keep[-1] < max(2, fps * 0.35):
            if d[i - 1] > d[keep[-1] - 1]:
                keep[-1] = i
        else:
            keep.append(i)
    return keep


def palette(frame, k=5):
    px = frame.reshape(-1, 3).astype(np.float32)
    rng = np.random.RandomState(0)
    if len(px) > 5000:
        px = px[rng.choice(len(px), 5000, replace=False)]
    c = px[rng.choice(len(px), k, replace=False)]
    lab = np.zeros(len(px), dtype=int)
    for _ in range(10):
        d = ((px[:, None, :] - c[None, :, :]) ** 2).sum(axis=2)
        lab = d.argmin(axis=1)
        for j in range(k):
            m = lab == j
            if m.any():
                c[j] = px[m].mean(axis=0)
    counts = np.bincount(lab, minlength=k) / len(px)
    return [(tuple(int(v) for v in c[j]), float(counts[j])) for j in np.argsort(-counts)]


def caption_band(frame):
    """Caption = the only near-white text band in the lower 40% of the frame."""
    y0 = int(H * 0.60)
    g = frame[y0:].mean(axis=2)
    bright = g > 205
    rows = bright.sum(axis=1)
    if rows.max() < 5:
        return None
    band = np.where(rows > max(2, rows.max() * 0.30))[0]
    if len(band) < 2:
        return None
    top, bot = int(band.min()), int(band.max())
    ys, xs = np.where(bright[top:bot + 1])
    if len(xs) < 15:
        return None
    return {'top': round((y0 + top) / H, 3), 'bottom': round((y0 + bot) / H, 3),
            'h': round((bot - top) / H, 3), 'w': round((xs.max() - xs.min()) / W, 3)}


def main():
    path = sys.argv[1]
    fps = float(sys.argv[2]) if len(sys.argv) > 2 else 30.0
    rng = random.Random(7)
    res, diffs, prev, n = [], [], None, 0
    for fr in frames(path, fps):
        if prev is not None:
            diffs.append(float(np.abs(fr.astype(np.int16) - prev.astype(np.int16)).mean()))
        prev = fr
        if len(res) < SAMPLE:
            res.append(fr)
        else:
            j = rng.randrange(n + 1)
            if j < SAMPLE:
                res[j] = fr
        n += 1
    if n == 0:
        print(json.dumps({'error': 'no frames decoded'}))
        return 1

    cuts = cut_list(diffs, fps)
    bounds = [0] + cuts + [n]
    lens = [(bounds[i + 1] - bounds[i]) / fps for i in range(len(bounds) - 1)]
    out = {'frames': n, 'fps': fps, 'cuts': len(cuts),
           'mean_s': round(float(np.mean(lens)), 2), 'median_s': round(float(np.median(lens)), 2),
           'min_s': round(float(min(lens)), 2), 'max_s': round(float(max(lens)), 2),
           'shot_s': [round(v, 2) for v in lens]}

    agg = {}
    for fr in res:
        for rgb, wgt in palette(fr)[:4]:
            key = tuple(v // 32 for v in rgb)
            cur = agg.setdefault(key, [0.0, rgb])
            cur[0] += wgt
    tot = sum(v[0] for v in agg.values()) or 1.0
    out['palette'] = [{'rgb': [int(v) for v in v[1]], 'share': round(v[0] / tot, 3)}
                      for v in sorted(agg.values(), key=lambda x: -x[0])[:8]]

    sat, lum = [], []
    for fr in res:
        f = fr.astype(np.float32)
        mx, mn = f.max(axis=2), f.min(axis=2)
        sat.append(float(((mx - mn) / np.maximum(mx, 1.0)).mean()))
        lum.append(float(f.mean()))
    out['saturation'] = round(float(np.mean(sat)), 3)
    out['luma'] = round(float(np.mean(lum)), 1)
    out['luma_min'] = round(float(np.min(lum)), 1)
    out['luma_max'] = round(float(np.max(lum)), 1)

    caps = [c for c in (caption_band(fr) for fr in res) if c]
    if caps:
        out['caption'] = {k: round(float(np.mean([c[k] for c in caps])), 3)
                          for k in ('top', 'bottom', 'h', 'w')}
        out['caption']['samples'] = len(caps)

    inside = [diffs[i - 1] for i in range(1, len(diffs)) if i not in cuts]
    out['motion_inside_shot'] = round(float(np.mean(inside)), 2) if inside else 0.0
    print(json.dumps(out, indent=1))
    return 0


if __name__ == '__main__':
    sys.exit(main())
