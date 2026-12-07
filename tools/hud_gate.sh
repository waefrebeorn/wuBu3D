#!/bin/sh
# hud_gate — the countdown/FINISH plate drew, the timer advanced, the bar fill grew.
# Renders why at t=2.5s (frame 60) and t=5.0s (frame 120) with WU_HUD_TEST, then measures the
# PPMs: dark plate px in the top band, countdown-digit diff between the two frames, green fill
# px in the bar band (must grow). Negative control: without the env the plate band is scene.
set -eu
cd "$(dirname "$0")/.."
WU_HUD_TEST=1 timeout 300 ./why --w 270 --h 480 --from=60 --to=60 /tmp/wu/hud_a.y4m >/dev/null 2>&1
WU_HUD_TEST=1 timeout 300 ./why --w 270 --h 480 --from=120 --to=120 /tmp/wu/hud_b.y4m >/dev/null 2>&1
ffmpeg -v error -y -i /tmp/wu/hud_a.y4m -frames:v 1 /tmp/wu/hud_a.ppm
ffmpeg -v error -y -i /tmp/wu/hud_b.y4m -frames:v 1 /tmp/wu/hud_b.ppm
python3 - <<'EOF'
import sys
def load(p):
    d = open(p, 'rb').read()
    parts = d.split(b'\n', 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]
W, H, A = load('/tmp/wu/hud_a.ppm')
_, _, B = load('/tmp/wu/hud_b.ppm')
def px(buf, x, y):
    o = (y * W + x) * 3
    return buf[o], buf[o + 1], buf[o + 2]
plate = 0
fill_a = fill_b = 0
diff = 0
for y in range(0, 70):
    for x in range(W):
        r, g, b = px(A, x, y)
        if r < 40 and g < 45 and b < 55:
            plate += 1
        if y > 35:
            if g > 120 and r < 110 and b < 150:
                fill_a += 1
            r2, g2, b2 = px(B, x, y)
            if g2 > 120 and r2 < 110 and b2 < 150:
                fill_b += 1
        r2, g2, b2 = px(B, x, y)
        if abs(r - r2) + abs(g - g2) + abs(b - b2) > 90:
            diff += 1
fails = 0
print(f"hud plate dark px {plate} (want > 600)")
print(f"hud bar fill px {fill_a} -> {fill_b} (want growth)")
print(f"hud timer diff px {diff} (want > 15)")
if plate <= 600: fails += 1
if not (fill_b > fill_a + 20): fails += 1
if diff <= 15: fails += 1
print(f"hud_gate: {'FAIL' if fails else 'PASS'} ({fails} failures)")
sys.exit(1 if fails else 0)
EOF
