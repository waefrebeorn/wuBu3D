#!/bin/sh
# subject_gate: the body the reframe solver protects must be the body the frame's verdict names.
#
# THE DEFECT (item 31). The reframe solver took ONE Actor -- the lead, A -- and scored every shot on his visibility
# for its whole length. The verdict (toon_vis_report) takes the LARGER body whose mask fits the drawn depth, and on a
# two-shot those are frequently different people. Measured on the published binary, three samples per shot:
#
#   why   shot 3   solver "subject 0.93" (A)   frames name B 1.00, B 1.00, A 0.94
#   why   shot 4   solver "subject 0.93" (A)   frames name B 1.00, B 1.00, A 0.94
#   toon  shot 14  solver "subject 0.00" (A)   frames name B 1.00, B 1.00, B 1.00
#
# The last row is the one that cannot be argued with: the search printed ZERO for a shot whose every measured frame
# read 1.00, because the character it was staring at is not the character in the frame. And the camera paid for it --
# `why` shot 3 and 4 were orbited 25 and 50 degrees to rescue a body the gate was not grading.
#
# WHAT THIS GATE ASSERTS. For every shot of every film, at the sample the solver scored WORST (the autofix line now
# prints which body and which u), the frame at that progress must name the same actor, with the same visibility within
# tolerance. The pair is (autofix line, vis line at the nearest planned frame):
#
#   autofix shot 7: chose 25 deg, subject 0.97 visible (actor A at u 0.00, ...)
#   vis frame 671 shot 7 actor A: 0.97 visible (55065/56904) ...
#
# A gate cannot check that the solver's idea of the cast is the loop's, but it can check that the two instruments
# agree about the frame, which is what fails when they do not.
#
# THE CONTROL. WU_RF_BODYA=1 restores item 30's solver inside the same binary (measure A, ignore B). It must FAIL this
# gate -- a shot whose verdict names B then reads A, or reads 0.00 for a shot that shows somebody.
#
# usage: sh tools/subject_gate.sh [samples-per-shot]        (default 3: first, middle and last frame of every shot)
set -u
PER=${1:-3}
TOL=${WU_SUBJECT_TOL:-0.05}
FILMS=${WU_VIS_FILMS:-"film2 why toon film10"}
# PER-RUN SCRATCH, for the same reason vis_gate has it: two sessions on one box must not write each other's file.
SG=${TMPDIR:-/tmp}/sg.$$
mkdir -p "$SG"
trap 'rm -rf "$SG"' EXIT
fail=0
# THE STAGED NEGATIVE CONTROL (WORKQUEUE item 5). The real reels no longer contain a shot whose two bodies differ by
# more than the 0.05 tolerance, so WU_RF_BODYA=1 stopped making this gate fail and `make subjectctl` passed when it
# must fail. The binary's own synthetic pair (A small, B large) runs through the same WU_RF_BODYA veto and
# toon_vis_pick the solver uses; under the control switch it picks A, this line fails the gate, and under the normal
# solver it picks B and the gate goes on to the films. Independent of what any reel happens to stage.
BIN0=${FILMS%% *}
st=$(WU_RF_SELFTEST=1 ./"$BIN0" 2>&1 | sed -n 's/^subject_selftest: //p')
echo "  self-test ($BIN0, WU_RF_BODYA=${WU_RF_BODYA:-0}): ${st:-no output}"
case "$st" in
    "pick B (want B)") ;;
    *) echo "  FAIL: staged subject self-test did not pick B (got '${st:-none}')"; exit 1 ;;
esac
films=0
shots=0
checks=0
badshots=0
worst=0.0
tie=0
for bin in $FILMS; do
    [ -x "./$bin" ] || { echo "  FAIL $bin: not built"; fail=1; continue; }
    : > $SG/norm.txt
    plan=$(WU_SHOT_PLAN=$PER ./$bin $SG/g.y4m $SG/g.wav --from=0 --to=0 2>/dev/null)
    frames=$(printf '%s\n' "$plan" | sed -n 's/^plan frame \([0-9]\{1,\}\) shot [0-9]\{1,\}$/\1/p' | paste -sd, -)
    nplan=$(printf '%s\n' "$plan" | sed -n 's/^plan frame \([0-9]\{1,\}\) shot \([0-9]\{1,\}\)$/plan \2 \1/p' | wc -l)
    if [ -z "${frames:-}" ] || [ "$nplan" -eq 0 ]; then
        echo "  FAIL $bin: the binary printed no sampling plan (WU_SHOT_PLAN=$PER)"; fail=1; continue
    fi
    printf '%s\n' "$plan" | sed -n 's/^plan frame \([0-9]\{1,\}\) shot \([0-9]\{1,\}\)$/plan \2 \1/p' >> $SG/norm.txt

    # The same pass vis_gate renders, shared rather than repeated (tools/vis_pass.sh, keyed by the binary's content).
    note=$(sh tools/vis_pass.sh "$bin" "$frames" "$SG/raw.txt") || {
        echo "  FAIL $bin: the measurement pass did not render every planned frame"; fail=1; continue; }
    echo "  $note"
    sed -n 's/^vis frame \([0-9]\{1,\}\) shot \([0-9]\{1,\}\) actor \([AB]\): \([0-9.]*\) visible.*/vis \2 \1 \3 \4/p' \
        $SG/raw.txt >> $SG/norm.txt
    # SUBJECT NOT IN FRAME is a reading too (value 0, no named actor): without it the pairing below reports
    # "no visibility reading at frame N" for a frame the verdict DID measure -- as nobody. The solver's
    # unmeasurable sample (0.00) and the frame's NOT IN FRAME then agree, which is the correct verdict.
    sed -n 's/^vis frame \([0-9]\{1,\}\) shot \([0-9]\{1,\}\): SUBJECT NOT IN FRAME/vis \2 \1 X 0/p' \
        $SG/raw.txt >> $SG/norm.txt
    sed -n 's/^autofix shot \([0-9]\{1,\}\): chose \([0-9-]*\) deg, subject \([0-9.]*\) visible (actor \([AB]\) at u \([0-9.]*\),.*/auto \1 \3 \4 \5 \2/p' \
        $SG/raw.txt >> $SG/norm.txt
    # A two-shot keeps its document framing and the solver is skipped by design (toon_camera.c): parse the
    # skip so the pairing below does not report those shots as "solver named none".
    sed -n 's/^reframe: shot \([0-9]\{1,\}\) is a two-shot.*/skip \1/p' $SG/raw.txt >> $SG/norm.txt
    # a solver that prints nothing is a shot it refused; those are counted against the film below
    grep -q '^autofix' $SG/raw.txt || echo "  note $bin: no autofix line at all (WU_NO_AUTOFIX?)"

    out=$(awk -v bin="$bin" -v tol="$TOL" -v per="$PER" '
        $1 == "plan" { s = $2; np[s]++; pf[s, np[s]] = $3; next }
        $1 == "auto" { az[$2] = $6; av[$2] = $3; aw[$2] = $4; au[$2] = $5; nauto++; next }
        $1 == "vis"  { vw[$2, $3] = $4; vv[$2, $3] = $5; seen[$2] = 1; if ($4 != "X") real[$2] = 1; next }
        $1 == "skip" { skipped[$2] = 1; next }
        END {
            bad = 0; checked = 0; worst = 0.0; near = 0
            for (s in seen) {
                if (!(s in av)) {
                    if (skipped[s]) continue   # two-shot: document framing kept, solver skipped by design
                    if (real[s]) { printf("  FAIL %s shot %s: the frames name a body and the solver named none\n", bin, s); bad++ }
                    continue
                }
                # the sample the solver scored worst, mapped to the planned frame nearest that progress
                best = 1; bd = 9
                for (i = 1; i <= np[s]; ++i) {
                    nu = (np[s] > 1) ? (i - 1) / (np[s] - 1) : 0
                    d = nu - au[s]; if (d < 0) d = -d
                    if (d < bd) { bd = d; best = i }
                }
                fr = pf[s, best]
                if (!((s, fr) in vw)) {
                    printf("  FAIL %s shot %s: no visibility reading at frame %d, the sample the solver scored\n",
                           bin, s, fr); bad++; continue
                }
                checked++
                gap = vv[s, fr] - av[s]; if (gap < 0) gap = -gap
                if (gap > worst) worst = gap
                # A NAME MISMATCH IS ONLY A DISAGREEMENT WHEN THE NUMBERS DIFFER. Two bodies within `tol` of each other at
                # the same frame have no "the" subject -- the generated table stages them 1.1 m apart at the same distance,
                # and truck and sway decide which mask is a few hundred pixels larger at any given frame. The gate exists
                # to catch the solver protecting a body the frame does NOT see, which is a gap, not a label; the label is
                # reported and the number is what fails it.
                if (vw[s, fr] != aw[s]) {
                    if (gap > tol) {
                        printf("  FAIL %s shot %s: the solver protected actor %s (%.2f) and the frame names actor %s (%.2f), %0.3f apart\n",
                               bin, s, aw[s], av[s], vw[s, fr], vv[s, fr], gap); bad++
                    } else {
                        near++
                    }
                } else if (gap > tol) {
                    printf("  FAIL %s shot %s: solver %.2f and the frame %.2f are further apart than %.2f on the same body\n",
                           bin, s, av[s], vv[s, fr], tol); bad++
                }
            }
            for (s in av) if (!(s in seen)) {
                printf("  FAIL %s shot %s: the solver decided and no frame of the shot was measured\n", bin, s); bad++
            }
            printf("  %s: %d shots, %d checked, %d disagree, %d near-tie, worst |solver - frame| %.3f\n", bin, length(seen), checked, bad, near, worst)
            printf("SG %d %d %d %.3f %d\n", bad, length(seen), checked, worst, near)
        }' $SG/norm.txt)

    printf '%s\n' "$out" | grep -v '^SG '
    sg=$(printf '%s\n' "$out" | grep '^SG ')
    set -- $sg
    [ "${1:-x}" = SG ] || { echo "  FAIL $bin: the verdict pass produced nothing"; fail=1; continue; }
    [ "$2" -eq 0 ] || fail=1
    badshots=$(( badshots + $2 ))
    shots=$(( shots + $3 ))
    checks=$(( checks + $4 ))
    films=$(( films + 1 ))
    worst=$(awk -v a="$worst" -v b="$5" 'BEGIN{print (b>a)?b:a}')
    tie=$(( tie + ${6:-0} ))
done

if [ "$fail" = 0 ]; then
    echo "subject_gate: PASS ($shots shots in $films films, $checks samples, the solver and the frame name the same body everywhere or within $TOL ($tie near-tie), worst gap $worst)"
else
    echo "subject_gate: FAIL ($badshots shot(s) disagree; worst gap $worst)"
fi
exit $fail
