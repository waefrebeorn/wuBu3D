#!/bin/sh
# tet_gate: the F17 volumetric body probe must settle with volume held --
# stderr vol ratio in [0.9, 1.1], height near rest, boundary quads present.
set -eu
cd "$(dirname "$0")/.."
LOG=$(make -s tet_probe >/dev/null 2>&1; timeout 120 ./tet_probe /tmp/wu/tet_probe.ppm 2>&1 >/dev/null)
echo "$LOG"
python3 - "$LOG" <<'PYEOF'
import re, sys
log = sys.argv[1]
m = re.search(r"vol ratio ([\d.]+) height ([\d.]+)", log)
q = re.search(r"(\d+) boundary quads", log)
if not m or not q:
    print("tet_gate: FAIL probe output unparsed"); sys.exit(1)
vr, h, nq = float(m.group(1)), float(m.group(2)), int(q.group(1))
print(f"tet_gate: vol={vr} height={h} quads={nq}")
assert 0.9 <= vr <= 1.1, "volume ratio out of band"
assert 1.1 <= h <= 1.5, "settled height out of band (rest 1.35)"
assert nq > 0, "no boundary quads"
print("tet_gate: PASS")
PYEOF
