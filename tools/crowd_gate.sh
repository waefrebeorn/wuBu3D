#!/bin/sh
# crowd_gate — massing at scale: figures project in frame at N=96 (ranks) and the queue mode
# draws at N=120; crowd pixels vs a no-crowd control; identical repeat render (seeded hash
# placement is deterministic). Render passes multiply massing cost, so this stays at 270x480.
set -eu
cd "$(dirname "$0")/.."
WU_CROWD_N=96 WU_CROWD_DEBUG=1 timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/cg_a.y4m 2>/tmp/wu/cg_a.log >/dev/null
WU_CROWD_N=96 timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/cg_b.y4m >/dev/null 2>&1
WU_CROWD_N=120 WU_CROWD_AXIS=s WU_CROWD_DEBUG=1 timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/cg_q.y4m 2>/tmp/wu/cg_q.log >/dev/null
timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/cg_none.y4m >/dev/null 2>&1
for n in a b q none; do ffmpeg -v error -y -i /tmp/wu/cg_$n.y4m -frames:v 1 /tmp/wu/cg_$n.ppm; done
python3 - <<'EOF'
import re, sys
def load(p):
    d = open(p, 'rb').read()
    parts = d.split(b'\n', 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]
W, H, A = load('/tmp/wu/cg_a.ppm')
_, _, B = load('/tmp/wu/cg_b.ppm')
_, _, Q = load('/tmp/wu/cg_q.ppm')
_, _, N = load('/tmp/wu/cg_none.ppm')
def diffpx(X, Y):
    n = 0
    for i in range(0, len(X), 3):
        if abs(X[i] - Y[i]) + abs(X[i+1] - Y[i+1]) + abs(X[i+2] - Y[i+2]) > 60:
            n += 1
    return n
def maxin(pat, path):
    txt = open(path).read()
    vals = [int(m) for m in re.findall(pat, txt)]
    return max(vals) if vals else 0
ranks_in = maxin(r'crowd_massing: (\d+) of 96', '/tmp/wu/cg_a.log')
queue_in = maxin(r'crowd_massing: (\d+) of 120', '/tmp/wu/cg_q.log')
cov_ranks = diffpx(A, N)
cov_queue = diffpx(Q, N)
det = diffpx(A, B)
fails = 0
print(f"crowd ranks in-frame {ranks_in}/96 (want >= 40)")
print(f"crowd queue in-frame {queue_in}/120 (want >= 25)")
print(f"crowd coverage ranks {cov_ranks}px queue {cov_queue}px (want > 2500 each)")
print(f"crowd determinism diff {det}px (want 0)")
if ranks_in < 40: fails += 1
if queue_in < 25: fails += 1
if cov_ranks <= 2500 or cov_queue <= 2500: fails += 1
if det != 0: fails += 1
print(f"crowd_gate: {'FAIL' if fails else 'PASS'} ({fails} failures)")
sys.exit(1 if fails else 0)
EOF
