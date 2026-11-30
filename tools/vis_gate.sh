#!/bin/sh
# vis_gate: no shot may hide its subject.
#
# The one QA signal in this build validated against frames a human looked at: 0.98 on a legible medium shot, 0.25 on a
# head-over-a-wall frame, 0.01 on the shot that shipped as scenery with a rumour of a person in it. Healthy shots measure
# 0.85-0.98 and their hidden pixels are almost entirely below the midline (the ground at the feet); failures measure 0.01-0.28.
# The threshold is 0.50: far below every healthy shot and far above every real failure, chosen to sit in the empty space
# between two clusters rather than at their edge.
#
# Reframing is ON by default, so this gate tests the film as it actually renders. WU_NO_AUTOFIX=1 shows what it would score
# without the reframe -- useful when asking whether a shot got better or just moved.
#
# usage: sh tools/vis_gate.sh [samples-per-film]
set -u
N=${1:-6}
FLOOR=0.50
fail=0
worst=1.0
for bin in film2 why toon film10; do
    [ -x "./$bin" ] || continue
    total=$(./$bin /tmp/vg.y4m /tmp/vg.wav --from=0 --to=0 2>&1 | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    [ -n "${total:-}" ] || { echo "$bin: no frame count"; fail=1; continue; }
    i=0
    while [ "$i" -lt "$N" ]; do
        f=$(( (i * total / N) + total / (2 * N) ))
        line=$(WU_VIS=1 ./$bin /tmp/vg.y4m /tmp/vg.wav --from=$f --to=$f 2>&1 | grep -m1 '^vis')
        vis=$(printf '%s' "$line" | sed -n 's/^vis frame [0-9]* shot [0-9]*: \([0-9.]*\) visible.*/\1/p')
        if [ -z "$vis" ]; then
            case "$line" in
                *"NOT IN FRAME"*) echo "  WARN $bin frame $f: no cast in frame (establishing shot, or nothing staged)" ;;
            esac
            i=$(( i + 1 )); continue
        fi
        awk -v v="$vis" -v fl="$FLOOR" 'BEGIN{exit !(v<fl)}' && {
            echo "  FAIL $bin frame $f: subject only ${vis} visible"
            fail=1
        }
        worst=$(awk -v a="$vis" -v b="$worst" 'BEGIN{print (a<b)?a:b}')
        i=$(( i + 1 ))
    done
done
if [ "$fail" = 0 ]; then
    echo "vis_gate: PASS (worst sampled frame ${worst} visible, floor ${FLOOR}; reframing on)"
else
    echo "vis_gate: FAIL (worst sampled frame ${worst} visible)"
fi
exit $fail
