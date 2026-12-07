#!/bin/sh
# blocking_gate — the three devices from the One Piece blocking study (docs/research/BLOCKING.md):
# Dutch roll tilts the frame, flash writes a white punctuation frame at a shot head, and the
# foreground occluder slab covers the frame edge. Each measured against the plain render.
set -eu
cd "$(dirname "$0")/.."
timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/bl_base.y4m >/dev/null 2>&1
WU_ROLL_TEST=25 timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/bl_roll.y4m >/dev/null 2>&1
WU_FG_TEST=1 timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/bl_fg.y4m >/dev/null 2>&1
WU_FLASH_TEST=1 timeout 300 ./why --w 270 --h 480 --from=93 --to=93 /tmp/wu/bl_flash.y4m >/dev/null 2>&1
for n in base roll fg flash; do ffmpeg -v error -y -i /tmp/wu/bl_$n.y4m -frames:v 1 /tmp/wu/bl_$n.ppm; done
python3 - <<'EOF'
import sys
def load(p):
    d = open(p, 'rb').read()
    parts = d.split(b'\n', 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]
W, H, BASE = load('/tmp/wu/bl_base.ppm')
_, _, ROLL = load('/tmp/wu/bl_roll.ppm')
_, _, FG = load('/tmp/wu/bl_fg.ppm')
_, _, FL = load('/tmp/wu/bl_flash.ppm')
def diffpx(X, Y):
    n = 0
    for i in range(0, len(X), 3):
        if abs(X[i] - Y[i]) + abs(X[i+1] - Y[i+1]) + abs(X[i+2] - Y[i+2]) > 45:
            n += 1
    return n
roll_d = diffpx(ROLL, BASE)
fg_d = diffpx(FG, BASE)
flash_mean = sum(FL) / len(FL)
fails = 0
print(f"blocking roll diff {roll_d}px (want > 1500)")
print(f"blocking fg diff {fg_d}px (want > 8000)")
print(f"blocking flash mean {flash_mean:.1f} (want > 250)")
if roll_d <= 1500: fails += 1
if fg_d <= 8000: fails += 1
if flash_mean <= 250: fails += 1
print(f"blocking_gate: {'FAIL' if fails else 'PASS'} ({fails} failures)")
sys.exit(1 if fails else 0)
EOF
