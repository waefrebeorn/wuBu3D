#!/bin/sh
# tet_film_gate: the F17 volumetric body (src/wu_tet) staged in the film pipeline as an
# env-gated prop (WU_TET_TEST in toon_props.c, the cloth-banner pattern) must:
#   (1) FALL and SETTLE -- the body drops ~1m and comes to rest with miny -> 0 and its
#       volume PRESERVED through the impact (no collapse, no explosion);
#   (2) NOT TUNNEL -- miny never meaningfully below the ground (0);
#   (3) be PRESENT -- a WU_TET_TEST on vs off render of a settled frame differs by a
#       compact blob (the cube), not the whole frame;
#   (4) be DETERMINISTIC -- the same frame rendered twice (each process catches the body
#       up from t=0) is byte-identical.
# Controls are inherent: the off frame, the trajectory bands, and the md5 equality.
set -e
cd "$(dirname "$0")/.."
mkdir -p /tmp/wu
# Physics trajectory: render 0-90 with the prop, capture the per-frame state.
# WU_HOLD=1: this gate counts per-FRAME state rows and settle runs in frames; on the default twos
# cadence held frames reuse the previous drawing (prop staging included), halving the rows.
WU_HOLD=1 WU_TET_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=0 --to=90 /tmp/wu/tetf.y4m /tmp/wu/tetf.wav 2>/tmp/wu/tetf.err >/dev/null
# Presence + determinism at a settled frame (70), small res for speed.
WU_TET_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=70 --to=70 /tmp/wu/tet_on70.y4m /tmp/wu/tet_on70.wav >/dev/null 2>&1
WU_TET_TEST=1 timeout 120 ./film2 --w 270 --h 480 --from=70 --to=70 /tmp/wu/tet_on70b.y4m /tmp/wu/tet_on70b.wav >/dev/null 2>&1
timeout 120 ./film2 --w 270 --h 480 --from=70 --to=70 /tmp/wu/tet_off70.y4m /tmp/wu/tet_off70.wav >/dev/null 2>&1
for f in tetf tet_on70 tet_on70b tet_off70; do ffmpeg -v error -y -i /tmp/wu/$f.y4m -frames:v 1 /tmp/wu/$f.ppm; done
python3 - <<'PY'
import re, sys
sys.path.insert(0, '/opt/data/shitpost-box/pylibs')
from PIL import Image
# --- trajectory: falls, settles (sustained), no tunneling, volume preserved everywhere ---
log = open('/tmp/wu/tetf.err').read()
rows = [tuple(float(x) for x in m) for m in re.findall(
    r"TETSTATE t=([\d.]+) miny=([-\d.]+) vol=([\d.]+) qn=(\d+)", log)]
assert len(rows) > 50, f"too few state rows ({len(rows)})"
miny = [r[1] for r in rows]; vol = [r[2] for r in rows]; qn = [r[3] for r in rows]
rest = vol[0]
# longest run of consecutive settled frames (miny < 0.1)
best = run = 0
for m in miny:
    run = run + 1 if m < 0.1 else 0
    best = max(best, run)
print(f"tet_film_gate: rows={len(rows)} drop_max={max(miny):.3f} min_miny={min(miny):.4f} "
      f"best_settle_run={best}f vol=[{min(vol):.4f},{max(vol):.4f}] rest={rest:.4f} quads={qn[0]}")
assert max(miny) > 0.5, "body never dropped (no visible fall)"
assert best > 20, f"body did not settle (best sustained settle run {best}f)"
assert min(miny) > -0.01, f"body tunneled below ground (miny {min(miny)})"
assert min(vol) > 0.9 * rest and max(vol) < 1.05 * rest, \
    f"volume collapsed/bloated on impact [{min(vol):.4f},{max(vol):.4f}] vs rest {rest:.4f}"
assert qn[0] > 0, "no mesh quads"
# --- presence: on vs off differs by a compact blob (the cube) at a settled frame ---
on = Image.open('/tmp/wu/tet_on70.ppm').convert('RGB').load()
off = Image.open('/tmp/wu/tet_off70.ppm').convert('RGB').load()
w, h = Image.open('/tmp/wu/tet_on70.ppm').size
diff = [(x, y) for y in range(h) for x in range(w) if on[x, y] != off[x, y]]
present = len(diff)
xs = [p[0] for p in diff]
span = (max(xs) - min(xs)) if xs else 0
print(f"tet_film_gate: present_px={present} bbox_x_span={span}/{w}")
assert present > 800, f"prop barely drew ({present} px)"
assert span < w * 0.5, f"diff is not a compact object (span {span}/{w})"
PY
cmp -s /tmp/wu/tet_on70.y4m /tmp/wu/tet_on70b.y4m && echo "tet_film_gate: deterministic (twin render identical)" || { echo "tet_film_gate: FAIL twin differs"; exit 1; }
echo "tet_film_gate: PASS (falls, settles, no tunneling, volume kept, present, deterministic)"
