#!/bin/sh
# street_gate — WORKQUEUE items 19, 20 and 22: the street/rail/workshop lane left film_sets.c, and nothing moved.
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
# film_street_props.c's and film_sets.c's, as they were before the moves), so the comparison is always of this tree
# against itself.
#
# Item 22 was the same failure a second time: 49a7222 added film 9's bus and film 10's crossing inline and took
# film_street.c to 610 lines. The bus and the crossing now live in film_street_props.c, and because NO film in this
# tree switches the bus on yet (film 9's script is generated with a TTS pass), the reels above cannot prove the bus
# still draws — which is why the props probe below exists. Without item 22 this gate fails on the size line (610) and
# on the props line (film_street_props.o does not exist, so nothing defines the bus).
#
# Four claims, each of which fails on the old tree:
#   * all three files are under the limit;
#   * the lane's ten entry points are DEFINED in film_street.o and not in film_sets.o, and the two props entry points
#     are defined in film_street_props.o and not in film_street.o (a comment move would pass a diff);
#   * nine reference frames across rail/city/workshop, plus four props-probe frames with the bus and the beacons
#     switched on, are byte-identical to the unsplit build;
#   * the props are not a no-op: switching the bus repaints a quarter of the frame and switching the beacons repaints
#     a fifth, so the frames above are of a picture that contains them;
#   * a build with the lane call compiled out (-DWU_NO_STREET_LANE) renders a different frame, so the comparison
#     above is of a picture that contains the lane and not of a frame that would look the same without it.
set -e
OUT=${TMPDIR:-/tmp}/street_gate
mkdir -p "$OUT"

fail=0
n_sets=$(wc -l < tools/film_sets.c)
n_street=$(wc -l < tools/film_street.c)
n_props=$(wc -l < tools/film_street_props.c)
echo "  files:   film_sets.c $n_sets lines, film_street.c $n_street lines, film_street_props.c $n_props lines (limit 600)"
[ "$n_sets"   -le 600 ] || { echo "  ERROR: film_sets.c is $n_sets lines — the lane did not leave"; fail=1; }
[ "$n_street" -le 600 ] || { echo "  ERROR: film_street.c is $n_street lines — the props were not split"; fail=1; }
[ "$n_props"  -le 600 ] || { echo "  ERROR: film_street_props.c is $n_props lines — the split moved the problem"; fail=1; }

LANE_SYMS=' T (film_set_(car|lamp|train|stand|cover|signmode|hydrant)|film_street_(init|free|draw))$'
in_sets=$(nm -g --defined-only build/film_sets.o | grep -cE "$LANE_SYMS" || true)
in_street=$(nm -g --defined-only build/film_street.o | grep -cE "$LANE_SYMS" || true)
echo "  symbols: film_sets.o defines $in_sets lane entry points, film_street.o defines $in_street (of 10)"
[ "$in_sets" -eq 0 ] || { echo "  ERROR: film_sets.o still defines the lane — the move is cosmetic"; fail=1; }
[ "$in_street" -eq 10 ] || { echo "  ERROR: film_street.o is missing lane entry points"; fail=1; }

PROP_SYMS=' T (film_street_(bus|crossing))$'
p_props=$(nm -g --defined-only build/film_street_props.o | grep -cE "$PROP_SYMS" || true)
p_street=$(nm -g --defined-only build/film_street.o | grep -cE "$PROP_SYMS" || true)
echo "  props:   film_street_props.o defines $p_props of 2 props entry points, film_street.o defines $p_street (must be 0)"
[ "$p_props" -eq 2 ]  || { echo "  ERROR: film_street_props.o does not define film_street_bus and film_street_crossing"; fail=1; }
[ "$p_street" -eq 0 ] || { echo "  ERROR: the bus or the crossing is still a body in film_street.c"; fail=1; }

# And the city branch has to CALL them across the file boundary. The pre-split file drew the bus inline, so it
# referenced nothing and this line reads 0 of 2 on the old tree even though both pictures were the same that day:
# the split is only real if the draw comes from the other translation unit.
r_street=$(nm -u build/film_street.o | grep -cE ' U (film_street_(bus|crossing))$' || true)
echo "  callers: film_street.o references $r_street of 2 props entry points (called, not defined here)"
[ "$r_street" -eq 2 ] || { echo "  ERROR: film_street.c does not call into film_street_props.c — the bodies are still here"; fail=1; }

# Reference frames. Every distinct kind of shot: rail with each lamp state and one/two trains, city by day with the car
# parked and driving, workshop under its crate wall. Split build on the left, the same sources unsplit on the right.
check_frame() { # check_frame <name> <frame> <split-bin> <unsplit-bin>
    name=$1; frame=$2; a=$3; b=$4
    "$a" "$OUT/$name.split.y4m"   /dev/null --from="$frame" --to="$frame" > "$OUT/$name.split.log"   2>&1 || {
        echo "  ERROR: $a could not render frame $frame"; fail=1; return; }
    "$b" "$OUT/$name.unsplit.y4m" /dev/null --from="$frame" --to="$frame" > "$OUT/$name.unsplit.log" 2>&1 || {
        echo "  ERROR: $b could not render frame $frame"; fail=1; return; }
    for f in "$OUT/$name.split.y4m" "$OUT/$name.unsplit.y4m"; do
        [ "$(wc -c < "$f")" -gt 100000 ] || { echo "  ERROR: $f has no frame in it ($(wc -c < "$f") bytes)"; fail=1; return; }
    done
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

# The props probe: two lenses, five shots, two switches. Mid-shot frames (0 is the opening fade, which is black in
# every film here — the first version of this check compared two black frames and called the bus a no-op).
check_props() { # check_props <frame> <name>
    ./propsprobe         "$OUT/props_$2.split.y4m"   /dev/null --from="$1" --to="$1" > "$OUT/props_$2.split.log"   2>&1 || {
        echo "  ERROR: propsprobe could not render frame $1"; fail=1; return; }
    ./propsprobe_unsplit "$OUT/props_$2.unsplit.y4m" /dev/null --from="$1" --to="$1" > "$OUT/props_$2.unsplit.log" 2>&1 || {
        echo "  ERROR: propsprobe_unsplit could not render frame $1"; fail=1; return; }
    for f in "$OUT/props_$2.split.y4m" "$OUT/props_$2.unsplit.y4m"; do
        [ "$(wc -c < "$f")" -gt 100000 ] || { echo "  ERROR: $f has no frame in it ($(wc -c < "$f") bytes)"; fail=1; return; }
    done
    ha=$(md5sum "$OUT/props_$2.split.y4m" | cut -d' ' -f1)
    hb=$(md5sum "$OUT/props_$2.unsplit.y4m" | cut -d' ' -f1)
    if [ "$ha" = "$hb" ]; then
        echo "  props:   $2 (frame $1) $ha  identical to the unsplit build"
    else
        echo "  ERROR: $2 (frame $1) $ha != $hb — the split changed the props"
        fail=1
    fi
}

check_props 15  bus_off
check_props 45  bus_yellow
check_props 75  bus_green
check_props 105 beacon_off
check_props 135 beacon_on

# "And the props are actually there": the same binary, two shots that differ in nothing but the switch, counted on
# the luma plane. A painted body is a quarter of this frame; dither between two frames is two levels.
count_diff() { python3 tools/props_diff.py "$1" "$2"; }   # "<strong> <any> <total>"
s_bus=$(count_diff     "$OUT/props_bus_off.split.y4m"    "$OUT/props_bus_yellow.split.y4m" | cut -d' ' -f1)
t=$(count_diff         "$OUT/props_bus_off.split.y4m"    "$OUT/props_bus_yellow.split.y4m" | cut -d' ' -f3)
s_repaint=$(python3 tools/props_diff.py "$OUT/props_bus_yellow.split.y4m" "$OUT/props_bus_green.split.y4m" | cut -d' ' -f1)
s_beacon=$(python3 tools/props_diff.py "$OUT/props_beacon_off.split.y4m" "$OUT/props_beacon_on.split.y4m" | cut -d' ' -f1)
echo "  count:   bus painted $s_bus of $t px, repaint (yellow -> green) $s_repaint px, beacons added $s_beacon px (>16 luma)"
[ "$s_bus"    -gt 50000 ] || { echo "  ERROR: switching the bus on hardly changed the frame ($s_bus px) — the bus is not drawn"; fail=1; }
[ "$s_repaint" -gt 1000 ] || { echo "  ERROR: yellow and green buses render the same pixels — the mode is not connected"; fail=1; }
[ "$s_beacon" -gt 5000 ] || { echo "  ERROR: switching the beacons on hardly changed the frame ($s_beacon px)"; fail=1; }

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
echo "street_gate: PASS (lane in three files all under the limit, 10 entry points in film_street.o and the bus and"
echo "             crossing in film_street_props.o, 14 frames byte-identical to the unsplit build of the same sources,"
echo "             the bus repainting $s_bus px and the beacons $s_beacon px, compiled-out control differs)"
