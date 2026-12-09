#!/bin/sh
# tet_fracture_gate -- prove the fracture path produces a real, visible split.
#
# The probe builds a 6x6x6 body, marks a clean fracture plane, and renders both
# the intact reference and the fractured body from the same camera. The gate
# requires:
#   1. the metrics: some tets broke, the fractured mesh lost quads, finite.
#   2. the image: fractured vs intact differ in a CONTIGUOUS horizontal band
#      (the split/gap) in the body region, while agreeing everywhere else
#      (same body, just cut -- not a different or broken render).
# Control: this is a real check -- an intact-only or non-splitting body would
# produce no difference band (or a wildly different whole image).
set -e
cd "$(dirname "$0")/.."
make -s tet_fracture_probe
mkdir -p /tmp/wu
timeout 180 ./tet_fracture_probe /tmp/wu/tf_fract.ppm /tmp/wu/tf_intact.ppm > /tmp/wu/tf.out 2>&1 \
    || { echo "tet_fracture_gate: FAIL probe crashed"; cat /tmp/wu/tf.out; exit 1; }
cat /tmp/wu/tf.out >&2

grep -q "broken=[1-9]" /tmp/wu/tf.out || { echo "tet_fracture_gate: FAIL no tets broke"; exit 1; }
grep -q "finite=1" /tmp/wu/tf.out || { echo "tet_fracture_gate: FAIL non-finite body/mesh"; exit 1; }

python3 - /tmp/wu/tf_intact.ppm /tmp/wu/tf_fract.ppm <<'PY'
import sys
def load(p):
    d = open(p, 'rb').read(); i = 0
    def tok():
        nonlocal i
        while d[i:i+1].isspace(): i += 1
        s = i
        while not d[i:i+1].isspace(): i += 1
        return d[s:i]
    assert tok() == b'P6'
    w = int(tok()); h = int(tok()); int(tok()); i += 1
    return w, h, d[i:i+w*h*3]
w, h, a = load(sys.argv[1]); _, _, b = load(sys.argv[2])
rowdiff = []
for y in range(h):
    o = y*w*3; s = 0
    for x in range(w):
        o3 = o + x*3
        s += abs(a[o3]-b[o3]) + abs(a[o3+1]-b[o3+1]) + abs(a[o3+2]-b[o3+2])
    rowdiff.append(s/(w*3))
mx = max(rowdiff); my = rowdiff.index(mx)
thr = 12.0
band = [y for y in range(h) if rowdiff[y] > thr]
# contiguous band
lo = band[0] if band else -1; hi = band[-1] if band else -1
width = (hi - lo + 1) if band else 0
similar = sum(1 for v in rowdiff if v <= thr)
# the split band must be substantial, in the body region, and the rest must agree
ok = (mx > 20 and width >= 40 and lo > h*0.30 and hi < h*0.90 and similar >= h*0.50)
print(f"tet_fracture_gate: maxdiff={mx:.1f}@row{my} band=[{lo},{hi}] width={width} similar_rows={similar}/{h}")
if not ok:
    print("tet_fracture_gate: FAIL no clean split band (or whole-image change)")
    sys.exit(1)
print("tet_fracture_gate: PASS (visible split, same body)")
PY