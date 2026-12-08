#!/bin/sh
# cloth_gate: the wu_cloth banner (WU_CLOTH_TEST staging in toon_props) must (1) draw --
# env on vs off differs by thousands of pixels, (2) SWAY -- the banner pixels move
# between t=2s and t=6s at the same shot, and (3) be DETERMINISTIC -- the same frame
# rendered twice (each process catches the cloth up from t=0) is byte-identical.
# Negative controls are inherent: env-off frame vs on frame, and the md5 equality.
set -e
cd "$(dirname "$0")/.."
WU_CLOTH_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/clg_on60.y4m /tmp/wu/clg_on60.wav >/dev/null 2>&1
WU_CLOTH_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/clg_on60b.y4m /tmp/wu/clg_on60b.wav >/dev/null 2>&1
WU_CLOTH_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=180 --to=180 /tmp/wu/clg_on180.y4m /tmp/wu/clg_on180.wav >/dev/null 2>&1
timeout 120 ./film2 --w 270 --h 480 --from=60 --to=60 /tmp/wu/clg_off60.y4m /tmp/wu/clg_off60.wav >/dev/null 2>&1
for f in on60 on180 off60; do ffmpeg -v error -y -i /tmp/wu/clg_$f.y4m -frames:v 1 /tmp/wu/clg_$f.ppm; done
python3 - <<'PY'
import sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
def px(p): return Image.open(p).convert('RGB').load(), Image.open(p).size
on60, (w, h) = px('/tmp/wu/clg_on60.ppm')
on180, _ = px('/tmp/wu/clg_on180.ppm')
off60, _ = px('/tmp/wu/clg_off60.ppm')
present = sway = 0
for y in range(h):
    for x in range(w):
        if on60[x, y] != off60[x, y]: present += 1
        if on60[x, y] != on180[x, y]: sway += 1
print(f'cloth_gate: present={present} sway_px={sway}')
assert present > 3000, f'banner barely drew ({present} px)'
assert sway > 3000, f'banner did not sway ({sway} px moved)'
PY
cmp -s /tmp/wu/clg_on60.y4m /tmp/wu/clg_on60b.y4m && echo "cloth_gate: deterministic (twin render identical)" || { echo "cloth_gate: FAIL twin render differs"; exit 1; }
echo "cloth_gate: PASS (banner draws, sways, deterministic)"
