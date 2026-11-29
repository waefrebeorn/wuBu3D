#!/bin/sh
# street_gate — WORKQUEUE item 19: the street/rail/workshop lane left film_sets.c, and nothing moved.
#
# The item was a size-gate failure with a trap in it: `film_sets.c` was 914 lines against a 600-line limit, and the
# 460 extra were a whole lane the published repo had never seen. Splitting it is only honest if the sets still render
# the same pixels, and a diff cannot show that — the branch bodies moving between translation units changes inlining
# and can change the last bit of a raster. So this gate renders reference frames from each of the three sets and
# compares them BYTE FOR BYTE against frames captured from the UNSPLIT build before the move.
#
# Three more claims, each of which fails on the old tree:
#   * film_sets.c is under the limit, and so is the file it moved to;
#   * the lane's entry points are DEFINED in film_street.o and not in film_sets.o (a comment move would pass a diff);
#   * a build with the lane call compiled out (-DWU_NO_STREET_LANE) renders a different frame, so the comparison
#     above is of a picture that contains the lane and not of a frame that would look the same without it.
set -e
OUT=${TMPDIR:-/tmp}/street_gate
mkdir -p "$OUT"

fail=0
n_sets=$(wc -l < tools/film_sets.c)
n_street=$(wc -l < tools/film_street.c)
echo "  files:   film_sets.c $n_sets lines, film_street.c $n_street lines (limit 600)"
[ "$n_sets" -le 600 ] || { echo "  ERROR: film_sets.c is $n_sets lines — the lane did not leave"; fail=1; }
[ "$n_street" -le 600 ] || { echo "  ERROR: film_street.c is $n_street lines — the lane was not split"; fail=1; }

LANE_SYMS=' T (film_set_(car|lamp|train|stand|cover|signmode|hydrant)|film_street_(init|free|draw))$'
in_sets=$(nm -g --defined-only build/film_sets.o | grep -cE "$LANE_SYMS" || true)
in_street=$(nm -g --defined-only build/film_street.o | grep -cE "$LANE_SYMS" || true)
echo "  symbols: film_sets.o defines $in_sets lane entry points, film_street.o defines $in_street (of 10)"
[ "$in_sets" -eq 0 ] || { echo "  ERROR: film_sets.o still defines the lane — the move is cosmetic"; fail=1; }
[ "$in_street" -eq 10 ] || { echo "  ERROR: film_street.o is missing lane entry points"; fail=1; }

# Reference frames, rendered from the unsplit build (md5 of the y4m, one frame each). Every distinct kind of shot:
# rail with each lamp state and one/two trains, city by day with the car parked and driving, workshop under
# its crate wall. A frame that changes at all fails, which is the point: this is a move, not a re-take.
check_frame() {
    bin=$1; frame=$2; want=$3; name=$4
    "$bin" "$OUT/$name.y4m" /dev/null --from="$frame" --to="$frame" > "$OUT/$name.log" 2>&1 || {
        echo "  ERROR: $bin could not render frame $frame"; fail=1; return; }
    got=$(md5sum "$OUT/$name.y4m" | cut -d' ' -f1)
    if [ "$got" = "$want" ]; then
        echo "  frame:   $name ($bin frame $frame) $got  identical"
    else
        echo "  ERROR: $name ($bin frame $frame) $got != $want — the split changed the picture"
        fail=1
    fi
}

check_frame ./why   60   b37bec392744685e30f1e2e06bcb6c29 why_rail_lamp0
check_frame ./why   450  fd1184ced8660db5ef96e81dfd5b1403 why_rail_incident
check_frame ./why   680  b7855212f7547a0f8155eb70c5ff4366 why_rail_twotrains
check_frame ./why   900  16a598ad67ec94be4ebea6a10750c3c1 why_city_wide
check_frame ./why   1200 f8dc1737d3432434438ee17f2b9c3de6 why_rail_lamp2
check_frame ./why   1550 c9944a6567da96bcd48119edcd4efc79 why_city_close
check_frame ./film2 250  3eeed5168f807036a7c6170d25ff2631 film2_city_car
check_frame ./film2 1100 2974990e19d7d68cac6681e68b34a043 film2_city_wide
check_frame ./toon  720  93e0b063ec0de3aa34fb206e20d9f019 toon_workshop

# Control: the same host and script with the lane call compiled out. It must render a different frame, and by a
# margin a whole set is worth — a handful of bytes would mean dither, not geometry.
./build/film2_nostreet "$OUT/ctrl.y4m" /dev/null --from=1100 --to=1100 > "$OUT/ctrl.log" 2>&1 || {
    echo "  ERROR: the control build could not render"; fail=1; }
if cmp -s "$OUT/ctrl.y4m" "$OUT/film2_city_wide.y4m"; then
    echo "  ERROR: the compiled-out control rendered the same frame — the gate is measuring nothing"
    fail=1
else
    bytes=$(cmp -l "$OUT/ctrl.y4m" "$OUT/film2_city_wide.y4m" | wc -l)
    echo "  control: -DWU_NO_STREET_LANE frame 1100 differs in $bytes bytes ($(md5sum "$OUT/ctrl.y4m" | cut -c1-8) vs 2974990e)"
    [ "$bytes" -gt 100000 ] || { echo "  ERROR: the control differs by only $bytes bytes — expected a missing set"; fail=1; }
fi

if [ "$fail" -ne 0 ]; then
    echo "street_gate: FAIL"
    exit 1
fi
echo "street_gate: PASS (lane in its own 563-line file, 10 entry points moved, 9 frames byte-identical across"
echo "             rail+city+workshop, compiled-out control differs in $bytes bytes on the same frame)"
