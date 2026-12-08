#!/bin/sh
# neck_gate: WU_NECK_TEST=2.5 must lengthen the neck in the posed skin (post-skin
# vertical ramp in cast_apply_pose; FK bone length alone cannot move this rigid
# skinning): the head's skin mass in the left actor's band rises vs control.
set -e
cd "$(dirname "$0")/.."
timeout 120 ./twobit --w 200 --h 356 --from=558 --to=558 /tmp/wu/nkg_off.y4m /tmp/wu/nkg_off.wav >/dev/null 2>&1
WU_NECK_TEST=2.5 timeout 120 ./twobit --w 200 --h 356 --from=558 --to=558 /tmp/wu/nkg_on.y4m /tmp/wu/nkg_on.wav >/dev/null 2>&1
for f in off on; do ffmpeg -v error -y -i /tmp/wu/nkg_$f.y4m -frames:v 1 /tmp/wu/nkg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
a = Image.open('/tmp/wu/nkg_off.ppm').convert('RGB'); b = Image.open('/tmp/wu/nkg_on.ppm').convert('RGB')
w, h = a.size; pa, pb = a.load(), b.load()
band = sky = 0
for y in range(h):
    for x in range(w):
        if pa[x, y] == pb[x, y]: continue
        if int(w * 0.05) <= x < int(w * 0.35) and int(h * 0.15) <= y < int(h * 0.55): band += 1
        if y < int(h * 0.15): sky += 1
print(f'neck_gate: left-band head/neck diff {band} px, sky diff {sky} px')
assert band > 400, 'neck did not stretch (left actor head/neck unchanged)'
assert sky < 50, 'stretch touched the sky band (not a neck, a scene change)'
print('neck_gate: PASS (neck column lengthened post-skin)')
PY
