#!/usr/bin/env python3
"""qa_gate: score a rendered frame the way a viewer would reject it.

Three failures this engine has shipped, all invisible to any existing test:

  * a character on flat indigo, camera 37 m outside the set          -> WORLD-LESS
  * a wall filling two thirds of the frame, the actor's head peeking over it -> WALL
  * the world present but nothing legible in frame

This measures the frame itself, so it works for every film without the film knowing it exists:

  flat      fraction of the frame in the single most common exact colour. A wall in your face is one big flat region;
            a legible cartoon frame rarely has more than a third in one colour.
  edges     fraction of pixels on a strong luminance edge (world detail). An empty frame has almost none.
  verdict   ok / WALL / EMPTY

usage: qa_gate.py <video-or-y4m> [frames-to-sample]
"""
import subprocess
import sys

import numpy as np

W, H = 540, 960
SIZE = W * H * 3


def frames(path, limit):
    p = subprocess.Popen(['ffmpeg', '-v', 'error', '-i', path, '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        n = 0
        while n < limit:
            buf = p.stdout.read(SIZE)
            if len(buf) < SIZE:
                break
            yield np.frombuffer(buf, np.uint8).reshape(H, W, 3)
            n += 1
    finally:
        p.stdout.close()
        p.kill()


def score(fr):
    flat = fr.reshape(-1, 3)
    # QUANTISED, WITH TOLERANCE. An exact-colour histogram scored a frame that is two thirds wall at 0.04 flat, because a
    # lit wall is a gradient: no two pixels share a byte triple. Quantise to 5 bits, take the modal cell, then count every
    # pixel within 12 levels of that cell -- "one big region of nearly the same colour" is what a wall in your face is.
    q = (flat >> 3).astype(np.int16)
    key = (q[:, 0].astype(np.uint32) << 10) | (q[:, 1].astype(np.uint32) << 5) | q[:, 2].astype(np.uint32)
    vals, counts = np.unique(key, return_counts=True)
    modal = vals[counts.argmax()]
    mc = np.array([(modal >> 10) & 31, (modal >> 5) & 31, modal & 31], dtype=np.int16) << 3
    d = np.abs(flat.astype(np.int16) - mc).max(axis=1)
    top = float((d <= 12).mean())
    g = fr.mean(axis=2).astype(np.int16)
    ex = np.abs(np.diff(g, axis=1)).mean() + np.abs(np.diff(g, axis=0)).mean()
    return top, float(ex)


def main():
    path = sys.argv[1]
    limit = int(sys.argv[2]) if len(sys.argv) > 2 else 12
    rows = []
    for i, fr in enumerate(frames(path, limit)):
        top, ex = score(fr)
        # CALIBRATED ON FOUR KNOWN FRAMES. Two voids (a frame of two flat planes, and a character on flat indigo) measure
        # modal 0.47 and 0.76; two legible frames measure 0.20 and 0.13. 0.40 separates them with room either side, and it
        # is modal SHARE, not edge energy, that does the work: edge energy called the two-flat-planes frame 2.64 against a
        # legible frame's 5.21 -- close enough that a threshold there would be a coin toss.
        verdict = 'VOID' if top > 0.40 else ('FLAT' if ex < 1.5 else 'ok')
        rows.append((i, top, ex, verdict))
    bad = [r for r in rows if r[3] != 'ok']
    for i, top, ex, v in rows:
        print('f%-4d flat %.2f  edges %5.2f  %s' % (i, top, ex, v))
    print('%s: %d/%d frames ok, %d flagged' % (path.split('/')[-1], len(rows) - len(bad), len(rows), len(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
