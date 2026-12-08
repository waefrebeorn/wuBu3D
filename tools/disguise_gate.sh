#!/bin/sh
# disguise_gate: WU_DISGUISE_TEST=1 must put the lead in the elderly-woman
# disguise (white bob + pink dress look-swap, GAPS BB): pink-dominant share
# in the actor region rises sharply vs control.
set -e
cd "$(dirname "$0")/.."
timeout 120 ./film2 --w 270 --h 480 --from=14 --to=14 /tmp/wu/dsg_off.y4m /tmp/wu/dsg_off.wav >/dev/null 2>&1
WU_DISGUISE_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=14 --to=14 /tmp/wu/dsg_on.y4m /tmp/wu/dsg_on.wav >/dev/null 2>&1
for f in off on; do ffmpeg -v error -y -i /tmp/wu/dsg_$f.y4m -frames:v 1 /tmp/wu/dsg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def pink_share(path):
    im = Image.open(path).convert('RGB'); px = im.load(); w, h = im.size
    n = tot = 0
    for y in range(h // 4, 3 * h // 4):
        for x in range(w // 4, 3 * w // 4):
            r, g, b = px[x, y]
            if r > 150 and r > g + 30 and r > b + 10: n += 1
            tot += 1
    return n / tot
co = pink_share('/tmp/wu/dsg_off.ppm'); cn = pink_share('/tmp/wu/dsg_on.ppm')
print(f'disguise_gate: pink share {co:.3f} -> {cn:.3f}')
assert cn > co + 0.15, 'disguise did not pink the lead'
print('disguise_gate: PASS (lead in pink dress disguise)')
PY
