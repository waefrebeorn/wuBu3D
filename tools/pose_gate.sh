#!/bin/sh
# pose_gate: the visibility number must come from the body the lens actually drew.
#
# THE DEFECT (item 29). cast_visibility rasterises the cast into a scratch frame and reads the scene's depth where
# that silhouette lands. It did so with m4_trs(place, 0.0f, 1.0f) -- yaw zero -- while the host drew the same body at
# sh->ayaw / sh->byaw. On ./toon's rail shot 14 (yaw 0.42) the mask at yaw 0 covered 9511 px of which 5801 sat on the
# drawn body, and the gate was told "0.67 visible, 3152 hidden" for a pose no frame contained. The same frame measured
# from the drawn body is 14260/14260 = 1.00. The second half of the same fault: the block ran after actor A was drawn
# and before B was, so B was compared against a depth buffer with no B in it and every B reading was 1.00 with 0 hidden
# -- an instrument returning its own assumption.
#
# WHAT THIS GATE CHECKS, in the binary, with no reference image:
#   1. the true pose measures, and its mask fit (mask pixels that land on the drawn body's depth) is >= 0.90;
#   2. the pre-item-29 datum -- WU_CAST_YAW0=1, mask at yaw 0 -- does NOT measure: it must print MASK IS NOT THE DRAWN
#      BODY. That is the negative control. Revert the yaw argument and this gate fails, because the control becomes
#      indistinguishable from the measurement again, which is exactly the state the defect was in;
#   3. the instrument can still see an occluder: at least one sampled frame must report hidden > 0, or "everything is
#      visible" is a property of the probe rather than of the films.
#
# usage: sh tools/pose_gate.sh [samples-per-film]
set -u
N=${1:-6}
FLOOR=0.90
fail=0
measured=0
rejected=0
occluded=0

for bin in toon film2 why film10; do
    [ -x "./$bin" ] || continue
    total=$(./$bin /tmp/pg.y4m /tmp/pg.wav --from=0 --to=0 2>&1 | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    [ -n "${total:-}" ] || { echo "  FAIL $bin: no frame count"; fail=1; continue; }
    # Sample on a finer grid until N frames actually measured: an insert shot (want < 0) has no subject in frame
    # BY DESIGN, and a fixed-fraction sample can land on one (film2 shot 14: SUBJECT NOT IN FRAME at every frame
    # of the shot -- the camera is aimed at the street, the man is cropped at the edge). Skips are counted and
    # reported here, never silent; the fit floor, the yaw-0 control and the occluder requirement are unchanged.
    skipped=0; film_measured=0; ctl_done=0; j=0
    while [ "$j" -lt $((4 * N)) ]; do
        f=$(( (j * total / (4 * N)) + total / (8 * N) ))
        line=$(WU_VIS=1 ./$bin /tmp/pg.y4m /tmp/pg.wav --from=$f --to=$f 2>&1 | grep -m1 '^vis frame')
        case "$line" in
            *"MASK IS NOT THE DRAWN BODY"*)
                echo "  FAIL $bin frame $f: the true pose was rejected: $line"; fail=1 ;;
            *"SUBJECT NOT IN FRAME"*)
                skipped=$(( skipped + 1 )) ;;
            *visible*)
                fit=$(printf '%s' "$line" | sed -n -E 's/.*mask fit ([0-9.]+).*/\1/p')
                hid=$(printf '%s' "$line" | sed -n -E 's/.*hidden ([0-9]+),.*/\1/p')
                if [ -z "${fit:-}" ]; then
                    echo "  FAIL $bin frame $f: measured with no mask fit: $line"; fail=1
                elif awk -v v="$fit" -v fl="$FLOOR" 'BEGIN{exit !(v<fl)}'; then
                    echo "  FAIL $bin frame $f: mask fit $fit below $FLOOR: $line"; fail=1
                fi
                [ "${hid:-0}" -gt 0 ] && occluded=$(( occluded + 1 ))
                measured=$(( measured + 1 )); film_measured=$(( film_measured + 1 )) ;;
            *) echo "  FAIL $bin frame $f: no measurement ($line)"; fail=1 ;;
        esac
        # THE CONTROL: the same frame, mask forced to yaw 0, which is what the probe did before this item. One frame per
        # film is enough to prove the datum is live, and the control doubles this gate's render cost. Run it on the
        # film's first MEASURED frame (an insert has no body to force).
        if [ "$film_measured" -ge 1 ] && [ "$ctl_done" = 0 ]; then
            ctl_done=1
            ctl=$(WU_CAST_YAW0=1 WU_VIS=1 ./$bin /tmp/pg.y4m /tmp/pg.wav --from=$f --to=$f 2>&1 | grep -m1 '^vis frame')
            case "$ctl" in
                *"MASK IS NOT THE DRAWN BODY"*) rejected=$(( rejected + 1 )) ;;
            esac
        fi
        j=$(( j + 1 ))
    done
    echo "  $bin: $film_measured measured, $skipped insert/no-subject samples skipped"
done

[ "$measured" -gt 0 ] || { echo "  FAIL pose_gate: nothing measured"; fail=1; }
[ "$rejected" -gt 0 ] || {
    echo "  FAIL pose_gate: forcing the mask to yaw 0 changed nothing on any sampled frame"
    echo "        -- the yaw is not in the measurement, so the number describes a pose nobody rendered"
    fail=1; }
[ "$occluded" -gt 0 ] || {
    echo "  FAIL pose_gate: no sampled frame reports a hidden pixel -- the probe cannot see an occluder"
    fail=1; }

if [ "$fail" = 0 ]; then
    echo "pose_gate: PASS ($measured measured, $rejected of 4 yaw-0 controls rejected as phantoms, $occluded frames with real occlusion, fit floor $FLOOR)"
else
    echo "pose_gate: FAIL"
fi
exit $fail
