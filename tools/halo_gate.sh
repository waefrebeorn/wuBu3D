#!/bin/sh
# halo_gate: the gold halo torus (WU_HALO_TEST staging in toon_props) must DRAW --
# env on vs off differs in the head-top band, with the new pixels gold-coloured.
set -e
cd "$(dirname "$0")/.."
WU_HALO_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/hlg_on.y4m /tmp/wu/hlg_on.wav >/dev/null 2>&1
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/hlg_off.y4m /tmp/wu/hlg_off.wav >/dev/null 2>&1
for f in on off; do ffmpeg -v error -y -i /tmp/wu/hlg_$f.y4m -frames:v 1 /tmp/wu/hlg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
a = Image.open('/tmp/wu/hlg_on.ppm').convert('RGB'); b = Image.open('/tmp/wu/hlg_off.ppm').convert('RGB')
pa, pb = a.load(), b.load(); w, h = a.size
diff = gold = 0
for y in range(h):
    for x in range(w):
        if pa[x, y] != pb[x, y]:
            diff += 1
            r, g, bl = pa[x, y]
            if r > 170 and g > 110 and bl < 150: gold += 1
print(f'halo_gate: diff={diff} gold={gold}')
assert diff > 200, f'halo barely drew ({diff} px)'
assert gold > 100, f'halo pixels are not gold ({gold})'
print('halo_gate: PASS (gold halo draws over the head)')
PY
