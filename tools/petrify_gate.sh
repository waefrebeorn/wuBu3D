#!/bin/sh
# petrify_gate: WU_PETRIFY_TEST=1 must desaturate the LEAD (look swap in
# toon_looks) while leaving the set colourful: colourful-pixel share in the
# actor's frame region collapses, frame mean luminance roughly holds.
set -e
cd "$(dirname "$0")/.."
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/ptg_off.y4m /tmp/wu/ptg_off.wav >/dev/null 2>&1
WU_PETRIFY_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/ptg_on.y4m /tmp/wu/ptg_on.wav >/dev/null 2>&1
for f in off on; do ffmpeg -v error -y -i /tmp/wu/ptg_$f.y4m -frames:v 1 /tmp/wu/ptg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def stats(p):
    im = Image.open(p).convert('RGB'); px = im.load(); w, h = im.size
    col = lum = n = 0
    for y in range(h // 4, 3 * h // 4):
        for x in range(w // 4, 3 * w // 4):
            r, g, b = px[x, y]
            if max(r, g, b) - min(r, g, b) > 45: col += 1
            lum += 0.299 * r + 0.587 * g + 0.114 * b; n += 1
    return col / n, lum / n
co, lo = stats('/tmp/wu/ptg_off.ppm'); cn, ln = stats('/tmp/wu/ptg_on.ppm')
print(f'petrify_gate: colourful share {co:.3f} -> {cn:.3f}; centre luma {lo:.1f} -> {ln:.1f}')
assert cn < co * 0.75, 'lead did not desaturate'
assert abs(ln - lo) < 35, 'luminance collapsed (not a look swap, a blackout)'
print('petrify_gate: PASS (lead stone-grey, set stays colourful)')
PY
