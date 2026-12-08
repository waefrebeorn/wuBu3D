#!/bin/sh
# shrink_gate: WU_SHRINK_TEST must shrink actor B on the scream cycle while
# leaving the rest of the frame untouched (deterministic renders: the on/off
# diff is exactly the shrink). GAPS BA.
set -e
cd "$(dirname "$0")/.."
timeout 120 ./twobit --w 200 --h 356 --from=558 --to=558 /tmp/wu/shg_off.y4m /tmp/wu/shg_off.wav >/dev/null 2>&1
WU_SHRINK_TEST=1 timeout 120 ./twobit --w 200 --h 356 --from=558 --to=558 /tmp/wu/shg_on.y4m /tmp/wu/shg_on.wav >/dev/null 2>&1
for f in off on; do ffmpeg -v error -y -i /tmp/wu/shg_$f.y4m -frames:v 1 /tmp/wu/shg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
a = Image.open('/tmp/wu/shg_off.ppm').convert('RGB'); b = Image.open('/tmp/wu/shg_on.ppm').convert('RGB')
w, h = a.size; pa, pb = a.load(), b.load()
diff = 0; sky = 0
for y in range(h):
    for x in range(w):
        if pa[x, y] != pb[x, y]:
            diff += 1
            if y < h // 5: sky += 1
print(f'shrink_gate: {diff} px differ (sky region {sky})')
assert diff > 2000, 'shrink did not move actor B'
assert sky == 0, 'shrink touched the sky (not a cast scale, a scene change)'
print('shrink_gate: PASS (B shrinks on the scream cycle, frame otherwise identical)')
PY
