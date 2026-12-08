#!/bin/sh
# rust_gate: WU_RUST_TEST must turn the lead brown (toon_looks rust palette):
# centre-region mean (R-G) rises sharply (rust brown) while the set stays put.
set -e
cd "$(dirname "$0")/.."
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/rug_off.y4m /tmp/wu/rug_off.wav >/dev/null 2>&1
WU_RUST_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/rug_on.y4m /tmp/wu/rug_on.wav >/dev/null 2>&1
for f in off on; do ffmpeg -v error -y -i /tmp/wu/rug_$f.y4m -frames:v 1 /tmp/wu/rug_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def stats(p):
    im = Image.open(p).convert('RGB'); px = im.load(); w, h = im.size
    rg = n = 0
    for y in range(h // 4, 3 * h // 4):
        for x in range(w // 4, 3 * w // 4):
            r, g, b = px[x, y]; rg += r - g; n += 1
    return rg / n
o, n_ = stats('/tmp/wu/rug_off.ppm'), stats('/tmp/wu/rug_on.ppm')
print(f'rust_gate: centre mean R-G {o:.1f} -> {n_:.1f}')
assert n_ > o + 12, 'lead did not turn rust-brown'
print('rust_gate: PASS (lead rust-brown)')
PY
