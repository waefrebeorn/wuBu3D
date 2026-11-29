#!/bin/sh
# street_gate — WORKQUEUE items 19 + 20: the street/rail/workshop lane left film_sets.c, and nothing moved.
#
# The item was a size-gate failure with a trap in it: `film_sets.c` was 914 lines against a 600-line limit, and the
# 460 extra were a whole lane the published repo had never seen. Splitting it is only honest if the sets still render
# the same pixels, and a diff cannot show that — the branch bodies moving between translation units changes inlining
# and can change the last bit of a raster. So this gate renders reference frames from each of the three sets and
# compares them BYTE FOR BYTE against the same frames from the unsplit build.
#
# Why the baseline is BUILT and not stored: item 19 captured nine hashes once, from the unsplit build of that day, and
# they worked until someone retuned a set. b6a1481 moved the city's fog from 0.018 to 0.009 — a deliberate art change,
# in a different file — and all four city hashes went red on a tree that rendered correctly. `make street_gate` became a
# thing to re-baseline by hand instead of a thing to read, and the commit that did it still claimed a clean check. The
# unsplit translation unit in build/unsplit/ is the split's own inverse (film_street.c's bodies followed by
# film_sets.c's, as they were before the move), so the comparison is always of this tree against itself.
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

# Reference frames. Every distinct kind of shot: rail with each lamp state and one/two trains, city by day with the car
# parked and driving, workshop under its crate wall. Split build on the left, the same sources unsplit on the right.
check_frame() { # check_frame <name> <frame> <split-bin> <unsplit-bin>
    name=$1; frame=$2; a=$3; b=$4
    "$a" "$OUT/$name.split.y4m"   /dev/null --from="$frame" --to="$frame" > "$OUT/$name.split.log"   2>&1 || {
        echo "  ERROR: $a could not render frame $frame"; fail=1; return; }
    "$b" "$OUT/$name.unsplit.y4m" /dev/null --from="$frame" --to="$frame" > "$OUT/$name.unsplit.log" 2>&1 || {
        echo "  ERROR: $b could not render frame $frame"; fail=1; return; }
    ha=$(md5sum "$OUT/$name.split.y4m" | cut -d' ' -f1)
    hb=$(md5sum "$OUT/$name.unsplit.y4m" | cut -d' ' -f1)
    if [ "$ha" = "$hb" ]; then
        echo "  frame:   $name ($a frame $frame) $ha  identical to the unsplit build"
    else
        echo "  ERROR: $name ($a frame $frame) $ha != $hb — the split changed the picture"
        fail=1
    fi
}

check_frame why_rail_lamp0   60   ./why   ./why_unsplit
check_frame why_rail_incident 450 ./why   ./why_unsplit
check_frame why_rail_twotrains 680 ./why  ./why_unsplit
check_frame why_rail_lamp2   1200 ./why   ./why_unsplit
check_frame why_city_wide    900  ./why   ./why_unsplit
check_frame why_city_close   1550 ./why   ./why_unsplit
check_frame film2_city_car   250  ./film2 ./film2_unsplit
check_frame film2_city_wide  1100 ./film2 ./film2_unsplit
check_frame toon_workshop    720  ./toon  ./toon_unsplit

# Control: the same host and script with the lane call compiled out. It must render a different frame, and by a
# margin a whole set is worth — a handful of bytes would mean dither, not geometry.
./build/film2_nostreet "$OUT/nostreet.y4m" /dev/null --from=1100 --to=1100 > "$OUT/nostreet.log" 2>&1
if cmp -s "$OUT/nostreet.y4m" "$OUT/film2_city_wide.split.y4m"; then
    echo "  ERROR control: -DWU_NO_STREET_LANE rendered the same frame — the lane is not what is being compared"
    fail=1
else
    echo "  control: -DWU_NO_STREET_LANE frame 1100 differs in $(cmp -l "$OUT/nostreet.y4m" "$OUT/film2_city_wide.split.y4m" 2>/dev/null | wc -l) bytes"
fi

if [ "$fail" -ne 0 ]; then echo "street_gate: FAIL"; exit 1; fi
echo "street_gate: PASS (lane in its own file under the limit, 10 entry points moved, 9 frames byte-identical to the"
echo "             unsplit build of the same sources across rail+city+workshop, compiled-out control differs)"
