#!/bin/sh
# det_gate — a frame is a pure function of (film, frame number).
#
# Item 27: `wubu`'s CastLook was filled field by field and never passed through cast_look_default, so `mood` and
# `pattern` were whatever the stack held. frame 720 of ./toon rendered two pictures from one binary, differing in a
# 24-px strip (x 6..29, y 235..521, 373 luma px of 518,400), and Valgrind named the read: build_face and mk_torso
# consuming a CastLook created in main. It is the same defect whether the garbage happens to be stable on this
# machine or not, so the gate does not rely on the stack differing between runs:
#
#   * the SAME sources are built twice, with toon.c's automatics initialised to zero and to 0xAA-pattern. If the
#     picture depends on an uninitialised automatic in the host, these two builds disagree, deterministically.
#     (Measured pre-fix: 37d7e982... vs 902877f0... on frame 720.)
#   * and one binary is rendered six times on one frame, which catches garbage that is not a stack local at all.
#
# A gate that skips when the compiler lacks the flag would be the dormant-unit mistake again, so it fails loudly.
set -e
OUT=${TMPDIR:-/tmp}/det_gate
mkdir -p "$OUT"
fail=0

if ! printf 'int main(void){return 0;}\n' | gcc -std=c11 -ftrivial-auto-var-init=zero -x c -fsyntax-only - 2>/dev/null; then
    echo "  ERROR: this gcc does not support -ftrivial-auto-var-init (needs gcc 12+) — the gate cannot run"
    exit 1
fi

echo "  builds:  toon_auto_zero and toon_auto_pat are the same sources; only toon.c's automatic init differs"
for f in 300 720 1200; do
    ./toon_auto_zero "$OUT/z$f.y4m" /dev/null --from=$f --to=$f > "$OUT/z$f.log" 2>&1 || { echo "  ERROR: zero build failed on frame $f"; fail=1; continue; }
    ./toon_auto_pat  "$OUT/p$f.y4m" /dev/null --from=$f --to=$f > "$OUT/p$f.log" 2>&1 || { echo "  ERROR: pattern build failed on frame $f"; fail=1; continue; }
    hz=$(md5sum "$OUT/z$f.y4m" | cut -d' ' -f1)
    hp=$(md5sum "$OUT/p$f.y4m" | cut -d' ' -f1)
    if [ "$hz" = "$hp" ]; then
        echo "  frame $f: zero $hz == pattern $hp"
    else
        echo "  ERROR: frame $f: zero $hz != pattern $hp — the picture depends on uninitialised automatic state"
        fail=1
    fi
done

# Same binary, same frame, six times. Post-fix the stack never enters the picture; pre-fix this was 15/15 distinct
# pairs over 8 runs of frame 720, and the count is printed so a reader can see the sample size.
seen=""
for i in 1 2 3 4 5 6; do
    ./toon "$OUT/r$i.y4m" /dev/null --from=720 --to=720 > "$OUT/r$i.log" 2>&1
    h=$(md5sum "$OUT/r$i.y4m" | cut -d' ' -f1)
    case " $seen " in *" $h "*) ;; *) seen="$seen $h";; esac
done
n=$(echo $seen | wc -w)
echo "  repeat:  frame 720 rendered 6 times -> $n distinct hash(es):$seen"
[ "$n" -eq 1 ] || { echo "  ERROR: one binary, one frame, $n different pictures"; fail=1; }

if [ "$fail" -ne 0 ]; then echo "det_gate: FAIL"; exit 1; fi
echo "det_gate: PASS (3 frames identical between zero- and pattern-initialised builds of the same sources,"
echo "           frame 720 identical across 6 renders of one binary)"
