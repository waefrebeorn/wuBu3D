#!/usr/bin/env python3
"""dof_measure.py — what the focus pass moved, measured on the frames themselves.

Reads a baseline Y4M frame and one or two focused renders of the same frame, and prints the numbers
`make dof_gate` checks. Luma only: the pass blurs all three channels through the same ladder, and luma is
where a defocused edge lives.

The interesting column is not "how many pixels changed" — a CoC of 0.01 moves a byte somewhere — it is
WHERE they changed. The frame is split into a top band and a bottom band, and the pass is asked to move
one much more than the other and then to SWAP that preference when the focus plane moves across the
room. That is a statement about depth that needs no depth buffer to print, which is the only kind a
gate can make about a picture it did not render itself.

    dof_measure.py base.y4m near.y4m far.y4m
    base=px:0
    near=px:48213,max:41,top:0.72,bottom:31.55,ratio:43.8
    far=px:...  ...
"""
import sys

def load(path):
    with open(path, 'rb') as f:
        head = f.readline().decode('ascii', 'replace').split()
        if not head or head[0] != 'YUV4MPEG2':
            sys.exit("dof_measure: %s is not a Y4M stream" % path)
        w = h = None
        for tok in head[1:]:
            if tok.startswith('W'): w = int(tok[1:])
            elif tok.startswith('H'): h = int(tok[1:])
        if not w or not h:
            sys.exit("dof_measure: %s has no frame size" % path)
        tag = f.readline()
        if not tag.startswith(b'FRAME'):
            sys.exit("dof_measure: %s has no frame" % path)
        y = f.read(w * h)
        if len(y) != w * h:
            sys.exit("dof_measure: %s is truncated" % path)
        return w, h, y

def band_mean(a, b, w, h, y0, y1):
    tot = 0
    for yy in range(y0, y1):
        row = yy * w
        for xx in range(w):
            d = a[row + xx] - b[row + xx]
            tot += d if d >= 0 else -d
    return tot / float((y1 - y0) * w)

def main():
    if len(sys.argv) < 4 or len(sys.argv) > 5:
        sys.exit("usage: dof_measure.py base.y4m near.y4m far.y4m [near|far]")
    w, h, base = load(sys.argv[1])
    out = ["base=px:0"]
    for name, path in (("near", sys.argv[2]), ("far", sys.argv[3])):
        w2, h2, img = load(path)
        if (w2, h2) != (w, h):
            sys.exit("dof_measure: %s is %dx%d, the baseline is %dx%d" % (path, w2, h2, w, h))
        px = 0
        mx = 0
        for i in range(w * h):
            d = base[i] - img[i]
            if d:
                px += 1
                if d < 0: d = -d
                if d > mx: mx = d
        top = band_mean(base, img, w, h, 0, h // 2)
        bot = band_mean(base, img, w, h, h // 2, h)
        ratio = (top / bot) if bot > 1e-9 else (999.0 if top > 0 else 0.0)
        row = "%s=px:%d,max:%d,top:%.2f,bottom:%.2f,ratio:%.1f" % (name, px, mx, top, bot, ratio)
        if len(sys.argv) == 5 and sys.argv[4] == name:
            print(row)          # one row on request: the gate prints `near` or `far` without a pipe to head
        elif len(sys.argv) == 4:
            print(row)
    if len(sys.argv) == 4:
        print("size=%dx%d" % (w, h))

main()
