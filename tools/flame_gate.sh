#!/bin/sh
# flame_gate: the flame aura (WU_FLAME_TEST) must DRAW over the crown -- env on
# vs off differs strongly in the head band with warm (orange/yellow) pixels.
set -e
cd "$(dirname "$0")/.."
WU_FLAME_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/flg_on.y4m /tmp/wu/flg_on.wav >/dev/null 2>&1
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/flg_off.y4m /tmp/wu/flg_off.wav >/dev/null 2>&1
for f in on off; do ffmpeg -v error -y -i /tmp/wu/flg_$f.y4m -frames:v 1 /tmp/wu/flg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
a = Image.open('/tmp/wu/flg_on.ppm').convert('RGB'); b = Image.open('/tmp/wu/flg_off.ppm').convert('RGB')
pa, pb = a.load(), b.load(); w, h = a.size
diff = warm = 0
for y in range(h):
    for x in range(w):
        if pa[x, y] != pb[x, y]:
            diff += 1
            r, g, bl = pa[x, y]
            if r > 170 and g > 80 and r > bl + 60: warm += 1
print(f'flame_gate: diff={diff} warm={warm}')
assert diff > 800, f'aura barely drew ({diff} px)'
assert warm > 300, f'aura pixels are not warm ({warm})'
print('flame_gate: PASS (flame aura draws over the crown)')
PY
