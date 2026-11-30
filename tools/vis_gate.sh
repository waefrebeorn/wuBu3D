#!/bin/sh
# vis_gate: no shot may hide its subject.
#
# The one QA signal in this build validated against frames a human looked at: 0.98 on a legible medium shot, 0.25 on a
# head-over-a-wall frame, 0.01 on the shot that shipped as scenery with a rumour of a person in it. Healthy shots measure
# 0.85-0.98 and their hidden pixels are almost entirely below the midline (the ground at the feet); failures measure 0.01-0.28.
# The threshold is 0.75, and it moved because the measurement got honest: the silhouette used to be rasterised UNROTATED
# (m4_trs(place, 0, 1)), so an actor facing any other way was measured as a different body and healthy frames scored
# 0.57-0.65. With yaw applied the fleet samples 0.89-1.00 across four films and twelve shots, so 0.75 sits in the gap
# below the healthy minimum and far above the real failures (0.01-0.28). A floor inherited from the unrotated build would
# pass a shot where a third of the subject is hidden.
#
# Reframing is ON by default, so this gate tests the film as it actually renders. WU_NO_AUTOFIX=1 shows what it would score
# without the reframe -- useful when asking whether a shot got better or just moved.
#
# usage: sh tools/vis_gate.sh [samples-per-film]
#
# TWO VERDICTS THE GATE USED TO IGNORE (item 28). "SUBJECT NOT IN FRAME" was a WARN -- the gate skipped the frame and
# reported PASS, so a film could hide its subject in six of its fifteen shots and still score 1.0 on the nine that had
# one. And a reading of seen/total at 518400/518400 was accepted as "1.00 visible" although the renderer's own comment
# says a cast covering every pixel is a degenerate mesh, not a body -- in that case it is the camera standing inside
# the character. So: a frame that stages cast and shows none is a FAIL, a reading that covers >=95% of the frame is a
# FAIL, and only "NO CAST STAGED" -- the renderer's own statement that the shot has no pose to show -- is skipped. A
# film that yields no real reading at all also fails; "nothing measured" is not "nothing wrong".
set -u
N=${1:-6}
FLOOR=0.75
COVER=95
fail=0
worst=1.0
for bin in film2 why toon film10; do
    [ -x "./$bin" ] || continue
    hdr=$(./$bin /tmp/vg.y4m /tmp/vg.wav --from=0 --to=0 2>&1)
    total=$(printf '%s' "$hdr" | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    dim=$(printf '%s' "$hdr" | sed -n 's/.*frames at \([0-9]\{1,\}\)x\([0-9]\{1,\}\).*/\1 \2/p' | head -1)
    [ -n "${total:-}" ] || { echo "$bin: no frame count"; fail=1; continue; }
    [ -n "${dim:-}" ] || { echo "$bin: no frame size"; fail=1; continue; }
    area=$(( ${dim%% *} * ${dim##* } ))
    i=0
    measured=0
    staged_empty=0
    while [ "$i" -lt "$N" ]; do
        f=$(( (i * total / N) + total / (2 * N) ))
        line=$(WU_VIS=1 ./$bin /tmp/vg.y4m /tmp/vg.wav --from=$f --to=$f 2>&1 | grep -m1 '^vis')
        # The line carries an optional " actor A:" between the shot and the number, and the first version of this
        # parser did not allow it -- so it matched nothing, $vis was always empty, and the gate reported
        # "worst sampled frame 1.0 visible" (the variable's initialiser) without ever measuring a frame. Item 28.
        vis=$(printf '%s' "$line" | sed -n -E 's/^vis frame [0-9]+ shot [0-9]+( actor [AB])?: ([0-9.]+) visible.*/\2/p')
        if [ -z "$vis" ]; then
            case "$line" in
                *"NO CAST STAGED"*) staged_empty=$(( staged_empty + 1 )) ;;
                *"SUBJECT NOT IN FRAME"*)
                    echo "  FAIL $bin frame $f: the shot stages cast and shows none: $line"
                    fail=1 ;;
                *"MASK IS NOT THE DRAWN BODY"*)
                    # A mask rasterised from a pose the frame does not contain measures scenery, not a subject.
                    # The renderer refuses it (toon_vis.c); a gate that accepted it would trust a phantom.
                    echo "  FAIL $bin frame $f: $line"
                    fail=1 ;;
                *"MASK IS NOT THE DRAWN BODY"*)
                    # A mask rasterised from a pose the frame does not contain measures scenery, not a subject.
                    # The renderer refuses it (toon_vis.c); a gate that accepted it would be trusting a phantom.
                    echo "  FAIL $bin frame $f: $line"
                    fail=1 ;;
                *) echo "  FAIL $bin frame $f: no visibility line ($line)"
                   fail=1 ;;
            esac
            i=$(( i + 1 )); continue
        fi
        # MASK FIT (item 29): the fraction of the mask's unoccluded pixels that land on the depth buffer's own
        # surface. 1.00 means the silhouette measured is the body the lens drew; 0.61 was a body turned by 24
        # degrees that no frame contained. A line without the field was produced by an instrument that never
        # checked, so it is a FAIL rather than an assumption of 1.0.
        fit=$(printf '%s' "$line" | sed -n -E 's/.*mask fit ([0-9.]+).*/\1/p')
        if [ -z "${fit:-}" ]; then
            echo "  FAIL $bin frame $f: no mask-fit field -- the number was not checked against the drawn body"
            fail=1
        elif awk -v v="$fit" -v fl="0.90" 'BEGIN{exit !(v<fl)}'; then
            echo "  FAIL $bin frame $f: the silhouette measured is not the body drawn (mask fit $fit)"
            fail=1
        fi
        # MASK FIT (item 29): the fraction of the mask's unoccluded pixels that land on the depth buffer's own surface.
        # 1.00 means the silhouette measured is the body the lens drew; 0.61 was a body turned 24 degrees that no frame
        # contained. A line without the field came from an instrument that never checked, so it fails rather than
        # being read as 1.0.
        fit=$(printf '%s' "$line" | sed -n -E 's/.*mask fit ([0-9.]+).*/\1/p')
        if [ -z "${fit:-}" ]; then
            echo "  FAIL $bin frame $f: no mask-fit field -- the number was not checked against the drawn body"
            fail=1
        elif awk -v v="$fit" -v fl="0.90" 'BEGIN{exit !(v<fl)}'; then
            echo "  FAIL $bin frame $f: the silhouette measured is not the body drawn (mask fit $fit)"
            fail=1
        fi
        seen=$(printf '%s' "$line" | sed -n -E 's/.*visible \(([0-9]+)\/([0-9]+)\).*/\1/p')
        # seen is the cast's own pixel count and $of is its total; the FRAME is $area. A cast of 518400 px on a
        # 540x960 frame is the whole picture, which is the camera standing inside the character, not a close-up.
        if [ -n "${seen:-}" ] && [ "$area" -gt 0 ]; then
            if awk -v a="$seen" -v b="$area" -v p="$COVER" 'BEGIN{exit !(a * 100 >= b * p)}'; then
                echo "  FAIL $bin frame $f: cast covers $seen/$area px ($COVER%+ of the frame) -- the camera is inside the body"
                fail=1
            fi
        fi
        measured=$(( measured + 1 ))
        awk -v v="$vis" -v fl="$FLOOR" 'BEGIN{exit !(v<fl)}' && {
            echo "  FAIL $bin frame $f: subject only ${vis} visible"
            fail=1
        }
        worst=$(awk -v a="$vis" -v b="$worst" 'BEGIN{print (a<b)?a:b}')
        i=$(( i + 1 ))
    done
    echo "  $bin: $measured measured, $staged_empty shot(s) with no cast staged"
    [ "$measured" -gt 0 ] || { echo "  FAIL $bin: $N samples and not one measured a subject"; fail=1; }
done
if [ "$fail" = 0 ]; then
    echo "vis_gate: PASS (worst sampled frame ${worst} visible, floor ${FLOOR}; reframing on)"
else
    echo "vis_gate: FAIL (worst sampled frame ${worst} visible)"
fi
exit $fail
