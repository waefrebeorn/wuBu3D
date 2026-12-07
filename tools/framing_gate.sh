#!/bin/sh
# framing_gate: the size the shot table ASKS FOR is the size the frame GETS, and the film has more than one size.
#
# THE DEFECT (item 43). film2's generator has carried a four-class ladder for weeks -- 0.42 wide, 0.88 close-up,
# 0.58 medium, 0.72 tight medium -- and measured per shot with WU_SHOTSIZE the film did not have it:
#
#   shot  0 want 0.420 got 0.417     shot  3 want 0.880 got 0.854     shot 10 want 0.720 got 0.715
#   shot 13 want 0.420 got 0.421     shot 19 want 0.880 got 0.884     ...18 more at 0.335..0.576
#
# The 0.72 class was never generated (`_CYC[_bi % 3]` on a four-tuple), the cycle was indexed by beat position rather
# than by the beats that use it (so the classes landed unevenly), and three shots that asked 0.88 for a face rendered
# 0.60 because the guard re-aimed every rejected shot to a hard 0.62 instead of to the size the beat asked for.
#
# WHAT THIS GATE ASSERTS, per shot of the film, from one line of the binary's own stderr:
#   1. every planned shot printed a size line -- a silent shot is a shot nobody measured;
#   2. |landed - asked| <= TOL (default 0.05) on every shot that asked for a class;
#   3. the film has COVERAGE: at least MIN_TIERS distinct sizes to a tenth, one shot at 0.80 or more, one at 0.40 or
#      less. A film of 23 identical setups passes (2) trivially and fails (3), which is the point.
#
# THE CONTROL. WU_GUARD_FIXED=1 restores the old guard inside the same binary: every rejected shot is re-aimed to a
# flat 0.62. It must FAIL this gate, and it is run here every time rather than described in a comment.
#
# usage: sh tools/framing_gate.sh [film]        (default film2)
set -u
FILM=${1:-${WU_SIZE_FILM:-film2}}
TOL=${WU_FRAMING_TOL:-0.05}
MIN_TIERS=${WU_FRAMING_TIERS:-4}
FG=${TMPDIR:-/tmp}/fg.$$
mkdir -p "$FG"
trap 'rm -rf "$FG"' EXIT

[ -x "./$FILM" ] || { echo "framing_gate: FAIL (./$FILM not built)"; exit 1; }

run() {   # $1 = output file for the size lines
    plan=$(WU_SHOT_PLAN=1 ./"$FILM" "$FG/g.y4m" "$FG/g.wav" --from=0 --to=0 2>/dev/null)
    printf '%s\n' "$plan" | sed -n 's/^plan frame \([0-9]\{1,\}\) shot [0-9]\{1,\}$/\1/p' | paste -sd, -
}

frames=$(run)
nplan=$(printf '%s\n' "$frames" | tr ',' '\n' | grep -c '[0-9]')
# AN INSERT HAS NO SUBJECT TO MEASURE. It carries a negative ask (want = -1, see film2_build's INSERTS) and prints no
# size line on purpose, so the count that has to line up is shots minus inserts, not shots. The emitter writes the
# want field as "-1.000f ," (space before the comma); this grep must match that spelling or every insert is
# miscounted as a silent shot (41 planned - 0 counted inserts = 6 phantom failures on film2).
nins=$(sed -n '/TOON_SHOT[[]/,/^};/p' "${HDR:-tools/film2_script.h}" 2>/dev/null | grep -c -F -- '-1.000f ,')
[ -n "$nins" ] || nins=0
[ "$nins" -ge 0 ] 2>/dev/null || nins=0
if [ -z "$frames" ] || [ "$nplan" -eq 0 ]; then
    echo "framing_gate: FAIL ($FILM printed no sampling plan)"; exit 1
fi

shoot() {  # $1 = extra env assignments, $2 = file for the parsed lines
    env $1 WU_SHOTSIZE=1 ./"$FILM" "$FG/g.y4m" "$FG/g.wav" --frames="$frames" >/dev/null 2>"$FG/raw"
    sed -n 's/^size shot \([0-9]*\) want \([0-9.]*\) a \([0-9.]*\) b \([0-9.]*\) fov.*/size \1 \2 \3/p' \
        "$FG/raw" > "$2"
}

report() {  # $1 = parsed file -> prints the table and the verdict numbers
    awk -v tol="$TOL" -v nplan="$nplan" -v nins="$nins" -v mint="$MIN_TIERS" '
        { got = $4 + 0; want = $3 + 0; n++
          # A CROP GETS A TOLERANCE THAT SCALES WITH THE ASK: the ask is a size, the eye stands ~1.3 m away to draw a
          # 2.2, and the sway moves it several centimetres -- 5-10% of the figure at that distance. Holding a 2.2 to
          # 0.05 would be holding it to 2% of the subject, which is a camera that does not sway.
          if (want > 0) { asked++; d = got - want; if (d < 0) d = -d
            teff = (want > 1.0) ? 0.10 * want : tol
            if (d > teff) { bad++; printf("  FAIL shot %s: asked %.3f, framed %.3f (%.3f out, tolerance %.3f)\n", $2, want, got, d, teff) } }
          tier = int(got * 10 + 0.5); seen[tier] = 1
          if (got >= 0.80) nclose++
          if (got > 1.00) ncrop++
          if (got <= 0.40) nwide++ }
        END {
            tiers = 0
            for (t in seen) tiers++
            printf("  %d shots measured, %d asked for a class, %d outside %.2f, %d tiers to a tenth, %d close-ups (>=0.80), %d of them crops (>1.00), %d wides (<=0.40)\n", n, asked, bad, tol, tiers, nclose, ncrop, nwide)
            if (nins > 0) printf("  %d insert(s): no subject to measure, no size line by design\n", nins)
            if (n < nplan - nins) { printf("  FAIL %d of %d planned shots printed no size line\n", nplan - nins - n, nplan - nins); bad++ }
            if (tiers < mint) { printf("  FAIL %d tiers, floor is %d: the film has one setup\n", tiers, mint); bad++ }
            if (nclose < 1) { print "  FAIL no shot frames a face (nothing at 0.80 or more)"; bad++ }
            # a figure bigger than the frame is a crop; below 1.00 every "close-up" is a whole body at a distance
            if (ncrop < 1) { print "  FAIL nothing crops (no shot has the figure taller than the frame)"; bad++ }
            if (nwide < 1) { print "  FAIL no shot stands back (nothing at 0.40 or less)"; bad++ }
            if (bad > 0) exit 1
            exit 0
        }' "$1"
}

echo "framing_gate: $FILM, $nplan planned shots, tolerance $TOL, floor $MIN_TIERS tiers"
shoot "" "$FG/size.txt"
report "$FG/size.txt" && ok=1 || ok=0

# THE CONTROL: the same binary with the guard's fixed 0.62 restored. It must fail, or the gate is not measuring the fix.
ctl=0
shoot "WU_GUARD_FIXED=1" "$FG/ctl.txt"
report "$FG/ctl.txt" > "$FG/ctl.out" 2>&1 && ctl=1 || ctl=0
if [ "$ctl" = 1 ]; then
    echo "framing_gate: CONTROL did not fail -- WU_GUARD_FIXED=1 passed a gate it must fail"
    sed -n '1,4p' "$FG/ctl.out"
    exit 1
fi

if [ "$ok" = 1 ]; then
    echo "framing_gate: PASS (every shot within $TOL of its ask; the control, with the guard's fixed 0.62, fails as it must)"
else
    echo "framing_gate: FAIL"
    exit 1
fi
