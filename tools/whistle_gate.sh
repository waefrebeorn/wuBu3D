#!/bin/sh
# whistle_gate: expanding sound rings at the mouth (WU_WHISTLE_TEST) must DRAW --
# env on vs off differs at the frame-60 facing shot; twin within baseline jitter.
set -e
cd "$(dirname "$0")/.."
WU_WHISTLE_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/whg_on.y4m /tmp/wu/whg_on.wav >/dev/null 2>&1
WU_WHISTLE_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/whg_on2.y4m /tmp/wu/whg_on2.wav >/dev/null 2>&1
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/whg_off.y4m /tmp/wu/whg_off.wav >/dev/null 2>&1
for f in on off on2; do ffmpeg -v error -y -i /tmp/wu/whg_$f.y4m -frames:v 1 /tmp/wu/whg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def load(p): return Image.open(p).convert('RGB')
a, b, a2 = load('/tmp/wu/whg_on.ppm'), load('/tmp/wu/whg_off.ppm'), load('/tmp/wu/whg_on2.ppm')
pa, pb, pa2 = a.load(), b.load(), a2.load(); w, h = a.size
diff = sum(1 for y in range(h) for x in range(w) if pa[x, y] != pb[x, y])
twin = sum(1 for y in range(h) for x in range(w) if pa[x, y] != pa2[x, y])
print(f'whistle_gate: diff={diff} twin={twin}')
assert diff > 300, f'rings barely drew ({diff} px)'
assert twin < 100, f'twin diverged ({twin} px)'
print('whistle_gate: PASS (sound rings draw at the mouth)')
PY
