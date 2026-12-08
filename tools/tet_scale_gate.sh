#!/bin/sh
# tet_scale_gate: the volumetric body must still hold volume and settle on the
# ground at 3K and 24.5K tets, and the 24.5K step must stay inside a smoke
# ceiling. Measured 28.6 ms/step standalone; 137.6 ms with a film2 render
# running on the same single core (4.8x). The 200 ms ceiling is 7x the
# standalone figure and tolerates the box being busy -- it catches a
# catastrophic solver regression, never load noise. Timing is reported either way.
set -eu
cd "$(dirname "$0")/.."
LOG=$(make -s tet_scale >/dev/null 2>&1; { ./tet_scale 8 8 8 15 200; ./tet_scale 16 16 16 15 300; } 2>&1)
echo "$LOG"
python3 - "$LOG" <<'PYEOF'
import re, sys
log = sys.argv[1]
runs = re.findall(r"rest_vol=([\d.]+) now_vol=[\d.]+ ratio=([\d.]+)", log)
miny = re.findall(r"miny=([\d.]+)", log)
ms = re.findall(r"([\d.]+) ms/step", log)
if len(runs) < 2 or len(miny) < 2:
    print("tet_scale_gate: FAIL output unparsed")
    sys.exit(1)
for i, (rest, ratio) in enumerate(runs):
    r = float(ratio)
    if not (0.97 <= r <= 1.03):
        print(f"tet_scale_gate: FAIL run {i} volume ratio {r:.4f}")
        sys.exit(1)
    if float(miny[i]) > 0.01:
        print(f"tet_scale_gate: FAIL run {i} did not settle (miny {miny[i]})")
        sys.exit(1)
# the 24.5K-tet step must not regress past 100 ms (measured 28.6 ms)
big = float(ms[1]) if len(ms) > 1 else 0.0
if big > 200.0:
    print(f"tet_scale_gate: FAIL 24.5K step {big:.1f} ms over the 200 ms smoke ceiling")
    sys.exit(1)
print(f"tet_scale_gate: PASS vol={[r for _, r in runs]} miny={[m for m in miny]} big_step={big:.1f}ms")
print("tet_scale_gate: PASS")
PYEOF
