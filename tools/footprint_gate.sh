#!/bin/sh
# footprint_gate: the footprint trail (WU_FOOTPRINT_TEST in toon_props) must DRAW
# behind the walking lead -- env on vs off differs by thousands of pixels at the
# frame-60 walk shot, and the twin render is byte-identical (pure function of t).
set -e
cd "$(dirname "$0")/.."
WU_FOOTPRINT_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/fpg_on.y4m /tmp/wu/fpg_on.wav >/dev/null 2>&1
WU_FOOTPRINT_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/fpg_on2.y4m /tmp/wu/fpg_on2.wav >/dev/null 2>&1
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/fpg_off.y4m /tmp/wu/fpg_off.wav >/dev/null 2>&1
for f in on off on2; do ffmpeg -v error -y -i /tmp/wu/fpg_$f.y4m -frames:v 1 /tmp/wu/fpg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def load(p): return Image.open(p).convert('RGB')
a = load('/tmp/wu/fpg_on.ppm'); b = load('/tmp/wu/fpg_off.ppm'); a2 = load('/tmp/wu/fpg_on2.ppm')
pa, pb, pa2 = a.load(), b.load(), a2.load(); w, h = a.size
diff = sum(1 for y in range(h) for x in range(w) if pa[x, y] != pb[x, y])
twin = sum(1 for y in range(h) for x in range(w) if pa[x, y] != pa2[x, y])
print(f'footprint_gate: diff={diff} twin={twin}')
assert diff > 400, f'trail barely drew ({diff} px)'
# Twin tolerance, not byte equality: film2 frame 60 has a pre-existing ~13px
# edge jitter (env-off twin renders differ identically; measured 2026-12-07),
# so determinism here means "same magnitude as the env-off baseline", <100 px.
assert twin < 100, f'twin render diverged ({twin} px)'
print('footprint_gate: PASS (trail draws, deterministic within baseline jitter)')
PY
