#!/bin/sh
# planar_gate: the route-C reflection probe must show the red box mirrored in
# the floor with strength on, and a clean floor with strength 0 (control).
# docs/research/PLANAR_REFLECTION.md.
set -u
cd "$(dirname "$0")/.." || exit 1
BIN=${PLANAR_PROBE:-./planar_probe}
[ -x "$BIN" ] || { echo "planar_gate: $BIN not built"; exit 1; }
WU_PLANAR_STRENGTH=0.85 timeout 120 "$BIN" /tmp/wu/planar_g_on.ppm 2>/tmp/wu/planar_g_on.log || exit 1
WU_PLANAR_STRENGTH=0 timeout 120 "$BIN" /tmp/wu/planar_g_off.ppm 2>/tmp/wu/planar_g_off.log || exit 1
python3 - /tmp/wu/planar_g_on.ppm /tmp/wu/planar_g_off.ppm <<'PY'
import sys

def load(path):
    with open(path, 'rb') as f:
        assert f.readline().strip() == b'P6'
        w, h = map(int, f.readline().split())
        assert int(f.readline()) == 255
        return w, h, f.read()

def red_below(path):
    w, h, px = load(path)
    n = 0
    # below the box base (~60% height): only the reflection can be red there
    for y in range(int(h * 0.63), h):
        for x in range(w // 4, 3 * w // 4):
            i = (y * w + x) * 3
            r, g, b = px[i], px[i + 1], px[i + 2]
            if r > 110 and r > g + 35 and r > b + 25:
                n += 1
    return n

on = red_below(sys.argv[1])
off = red_below(sys.argv[2])
print(f"planar_gate: reflection red px on={on} off={off}")
ok = on > 800 and off < 50
print("planar_gate: PASS" if ok else "planar_gate: FAIL")
sys.exit(0 if ok else 1)
PY
