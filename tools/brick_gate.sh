#!/bin/sh
# brick_gate: WU_BRICK_TEST=1 must turn the LEAD brick-warm (look swap in
# toon_looks, GAPS BC touch-brick): warm-dominant pixel share in the actor's
# frame region rises sharply, frame mean luminance roughly holds.
set -e
cd "$(dirname "$0")/.."
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/brg_off.y4m /tmp/wu/brg_off.wav >/dev/null 2>&1
WU_BRICK_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/brg_on.y4m /tmp/wu/brg_on.wav >/dev/null 2>&1
for f in off on; do ffmpeg -v error -y -i /tmp/wu/brg_$f.y4m -frames:v 1 /tmp/wu/brg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def stats(p):
    im = Image.open(p).convert('RGB'); px = im.load(); w, h = im.size
    warm = lum = n = 0
    for y in range(h // 4, 3 * h // 4):
        for x in range(w // 4, 3 * w // 4):
            r, g, b = px[x, y]
            if r > g + 25 and r > b + 45: warm += 1
            lum += 0.299 * r + 0.587 * g + 0.114 * b; n += 1
    return warm / n, lum / n
co, lo = stats('/tmp/wu/brg_off.ppm'); cn, ln = stats('/tmp/wu/brg_on.ppm')
print(f'brick_gate: warm-dominant share {co:.3f} -> {cn:.3f}; centre luma {lo:.1f} -> {ln:.1f}')
assert cn > co + 0.15, 'lead did not brick-warm'
assert abs(ln - lo) < 40, 'luminance collapsed (not a look swap, a blackout)'
print('brick_gate: PASS (lead fired-clay warm, set unchanged)')
PY
