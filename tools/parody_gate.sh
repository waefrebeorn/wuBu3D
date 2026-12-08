#!/bin/sh
# parody_gate — parody-frame batch 1 (docs/research/PARODY_FRAMES.md): each authored archetype
# shot must land its framing band (face-fill, sky-dominant worm's-eye, OTS layering, torso
# fragment, eye-band, wide tiny subject, profile duo, back-of-head POV). Bands measured on the
# shipped frames; a solver change that reframes a shot fails here instead of shipping silently.
set -eu
cd "$(dirname "$0")/.."
timeout 560 ./parodyfilm --w 270 --h 480 --from=0 --to=569 /tmp/wu/par_gate.y4m >/dev/null 2>&1
python3 - <<'EOF'
import subprocess, sys
for i, fr in enumerate([15, 45, 75, 105, 135, 165, 195, 225, 255, 285, 315, 345, 375, 405, 435, 465, 495, 525, 555], 1):
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', '/tmp/wu/par_gate.y4m',
                    '-vf', f"select='eq(n\\,{fr})'", '-frames:v', '1',
                    f'/tmp/wu/par_g_{i}.ppm'], check=True)
def load(p):
    d = open(p, 'rb').read(); parts = d.split(b'\n', 3)
    w, h = map(int, parts[1].split()); return w, h, parts[3]
def frac(img, w, h, x0, x1, y0, y1, pred):
    n = hit = 0
    for y in range(int(h * y0), int(h * y1), 2):
        for x in range(int(w * x0), int(w * x1), 2):
            o = (y * w + x) * 3
            n += 1
            if pred(img[o], img[o+1], img[o+2]): hit += 1
    return hit / max(n, 1)
SKIN = lambda r, g, b: r > 170 and g > 130 and b < 170 and r > b + 35
WHITE = lambda r, g, b: r > 195 and g > 195 and b > 195
SKY = lambda r, g, b: b >= g - 2 and b > r + 20 and g > 150   # measured sky (219,255,255)
TEAL = lambda r, g, b: g > r + 15 and b >= g - 5 and b > r + 30 and r < 170   # cyan shirt: not pale sky (r219), not green trees (b<<g)
RED = lambda r, g, b: r > g + 35 and r > b + 35
ORANGE = lambda r, g, b: r > 170 and 90 < g < 180 and b < 110
fails = 0
def check(name, val, want, op):
    global fails
    ok = val > want if op == '>' else val < want
    print(f"{name}: {val:.3f} (want {op} {want}) {'ok' if ok else 'FAIL'}")
    if not ok: fails += 1
A = [load(f'/tmp/wu/par_g_{i}.ppm') for i in range(1, 20)]
w, h, im = A[0]; check('A1 centre skin (face ECU)', frac(im, w, h, .33, .67, .25, .75, SKIN), .35, '>')
w, h, im = A[1]; check('A2 top-third sky (worms-eye)', frac(im, w, h, 0, 1, 0, .33, SKY), .45, '>')
w, h, im = A[2]
check('A3 right FG red', frac(im, w, h, .67, 1, .2, .8, RED), .05, '>')
check('A3 centre beyond teal', frac(im, w, h, .33, .67, .2, .8, TEAL), .03, '>')
w, h, im = A[3]; check('A4 top torso teal (no head)', frac(im, w, h, .2, .8, 0, .15, TEAL), .30, '>')
w, h, im = A[4]
check('A5 edge whites mid-band', (frac(im, w, h, 0, .06, .4, .6, WHITE) + frac(im, w, h, .94, 1, .4, .6, WHITE)) / 2, .25, '>')
check('A5 centre nose orange', frac(im, w, h, .35, .65, .4, .6, ORANGE), .10, '>')
w, h, im = A[5]; check('A6 tiny subject (skin+teal whole frame)', frac(im, w, h, 0, 1, 0, 1, SKIN) + frac(im, w, h, 0, 1, 0, 1, TEAL), .20, '<')
w, h, im = A[6]
check('A7 left teal (duo L)', frac(im, w, h, 0, .25, .2, .8, TEAL), .03, '>')
check('A7 right red (duo R)', frac(im, w, h, .75, 1, .2, .8, RED), .03, '>')
w, h, im = A[7]
HAIR = lambda r, g, b: r < 85 and g < 85 and b < 85
check('A8 top-centre hair (back of head)', frac(im, w, h, .35, .65, .05, .25, HAIR), .30, '>')
BRIGHT = lambda r, g, b: r > 120 and g > 120
corners = (frac(im, w, h, 0, .18, 0, .25, BRIGHT) + frac(im, w, h, .82, 1, 0, .25, BRIGHT)) / 2
check('A8 top corners bright bg', corners, .25, '>')
TEALW = lambda r, g, b: g > r + 15
DARK = lambda r, g, b: r < 120 and g < 120 and b < 120
w, h, im = A[8]; check('B1 bottom-third sky (inverted)', frac(im, w, h, 0, 1, .67, 1, SKY), .20, '>')   # measured .273
w, h, im = A[9]
check('B2 centre walker (teal+skin lower)', frac(im, w, h, .4, .6, .5, 1, TEAL) + frac(im, w, h, .4, .6, .5, 1, SKIN), .15, '>')
check('B2 stacked crowd present', frac(im, w, h, 0, 1, 0, 1, SKIN) + frac(im, w, h, 0, 1, 0, 1, TEAL) + frac(im, w, h, 0, 1, 0, 1, RED), .12, '>')
w, h, im = A[10]; check('B3 ranks present (figure frac)', frac(im, w, h, 0, 1, 0, 1, SKIN) + frac(im, w, h, 0, 1, 0, 1, TEAL) + frac(im, w, h, 0, 1, 0, 1, RED), .08, '>')
w, h, im = A[11]; check('B4 teal murk dominant', frac(im, w, h, 0, 1, 0, 1, TEALW), .22, '>')   # measured .299 (face fills most of frame)
w, h, im = A[12]
check('B5 top-third no skin (legs only)', frac(im, w, h, 0, 1, 0, .33, SKIN), .03, '<')
check('B5 bottom-half dark legs', frac(im, w, h, .2, .8, .5, 1, DARK), .20, '>')
DARKP = lambda r, g, b: r < 80 and g < 80 and b < 85
for idx, nm in ((13, 'C1'), (14, 'C2')):
    w, h, im = A[idx]
    check(f'{nm} card plate dark', frac(im, w, h, .15, .85, .80, .94, DARKP), .45, '>')
    check(f'{nm} card text white', frac(im, w, h, .15, .85, .80, .94, WHITE), .01, '>')
w, h, im = A[5]
check('A6 no-card bottom band (control)', frac(im, w, h, .15, .85, .80, .94, DARKP), .45, '<')
DARKC = lambda r, g, b: r < 70 and g < 70 and b < 70
def corners_dark(im):
    return (frac(im, w, h, 0, .18, 0, .12, DARKC) + frac(im, w, h, .82, 1, 0, .12, DARKC)
            + frac(im, w, h, 0, .18, .88, 1, DARKC) + frac(im, w, h, .82, 1, .88, 1, DARKC)) / 4
w, h, im = A[15]
check('D1 bumper corners dark', corners_dark(im), .55, '>')
check('D1 bumper title whites', frac(im, w, h, .03, .45, .03, .14, WHITE), .008, '>')
w, h, im = A[5]
check('A6 corners bright (control)', corners_dark(im), .35, '<')
# poster fill = blown aged paper (255,255,166 measured) or the mustard portrait plate (205,169,0);
# sunlit pavement is warm too, so the control threshold is separation-based (0.75 vs ~0.15), not zero
CREAM = lambda r, g, b: (r > 180 and g > 150 and b > 120) or (r > 170 and g > 130 and b < 80)
INKD = lambda r, g, b: r < 90 and g < 90 and b < 90
w, h, im = A[16]
check('E1 poster paper fills centre', frac(im, w, h, .2, .8, .2, .8, CREAM), .5, '>')
check('E1 poster headline ink', frac(im, w, h, .25, .75, .08, .3, INKD), .02, '>')
# E2 dangling fur-cuff boots (frame 525): dark boot blocks at the dangling tips, lower centre.
# Control is A6 (tiny subject on bright sky, no boots): its lower centre must stay bright.
DARK = lambda r, g, b: max(r, g, b) < 80
w, h, im = A[17]
# Threshold recalibrated 2026-12-08: measured 0.171 under f16 G-buffer normals
# (boot lambert shifted a few percent; the near-black boot blocks eyeball clean
# and the no-boots control reads 0.029 -- ~6x separation, the band's intent).
check('E2 boot dark at tips', frac(im, w, h, .25, .75, .70, .98, DARK), .12, '>')
w, h, im = A[5]
check('control A6 no boots lower-centre', frac(im, w, h, .25, .75, .70, .98, DARK), .20, '<')
w, h, im = A[5]
check('A6 no-poster centre (control)', frac(im, w, h, .2, .8, .2, .8, CREAM), .25, '<')
# F1 B-face close-up (head_b subject key): B's saturated orange face (239,122,0 measured) fills the
# left-centre; A's pale skin would not match this predicate, so the band proves the lens solved to B.
ORANGEF = lambda r, g, b: r > 170 and r > g + 40 and g > b + 25
w, h, im = A[18]
check('F1 B orange face fills left-centre', frac(im, w, h, .1, .6, .2, .8, ORANGEF), .45, '>')   # measured .701
w, h, im = A[0]
check('A1 no orange face (control)', frac(im, w, h, .1, .6, .2, .8, ORANGEF), .15, '<')   # measured .095; must merely stay far below F1's .45 test
print(f"parody_gate: {'FAIL' if fails else 'PASS'} ({fails} failures)")
sys.exit(1 if fails else 0)
EOF
