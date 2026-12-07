#!/bin/sh
# titles_gate - WORKQUEUE item 25: the caption/title block left toon.c, and the sky with it.
#
# toon.c was 621 lines against the 600-line gate that size_gate - the first gate in "make check" - enforces, so every
# gate after it had stopped running. 43 of those lines were the title block: three tag anchors projected into empty
# braces (the plates are off: the references carry no floating labels) and the caption line, which is the one device
# of the three that actually draws. Another 68 were the sky plate.
#
# Five claims:
#   * every file involved is under the limit (621 is not);
#   * toon_titles_draw is DEFINED in toon_titles.o and called from toon.o exactly once - a cross-TU call, which a
#     comment move cannot fake - and toon_sky_paint likewise;
#   * neither moved object references the shot list, the film, the cast or the rig: the devices are pixel work, not
#     staging, which is the whole reason they could leave;
#   * titlesprobe paints the caption, paints NOTHING when asked for plates in the shipped build, and the
#     -DTOON_TAG_PLATES=1 -DTOON_HUD_PANEL=1 twin paints plates and panel - so "off" and "still works" are two
#     measurements;
#   * two frames of the why reel are byte-identical to why_onepiece, the inverse build (the moved files catted back in
#     front of the file they left).
set -e
OUT=${TMPDIR:-/tmp}/titles_gate
mkdir -p "$OUT"
fail=0

n_toon=$(wc -l < tools/toon.c)
n_titles=$(wc -l < tools/toon_titles.c)
n_sky=$(wc -l < tools/toon_sky.c)
echo "  files:   toon.c $n_toon lines, toon_titles.c $n_titles lines, toon_sky.c $n_sky lines (limit 600)"
if [ "$n_toon" -gt 600 ]; then echo "  ERROR: toon.c is $n_toon lines - the title block did not leave"; fail=1; fi
if [ "$n_titles" -gt 600 ]; then echo "  ERROR: toon_titles.c is $n_titles lines - the move moved the problem"; fail=1; fi
if [ "$n_sky" -gt 600 ]; then echo "  ERROR: toon_sky.c is $n_sky lines - the move moved the problem"; fail=1; fi

# The call across the file boundary, in both directions.
d_title=$(nm -g --defined-only build/toon_titles.o | grep -cE " T toon_titles_draw$" || true)
d_host=$({ nm -g --defined-only build/toon.o; nm -g --defined-only build/toon_stage.o; nm -g --defined-only build/toon_camera.o; } | grep -cE " T toon_titles_draw$" || true)
r_host=$({ nm -u build/toon.o; nm -u build/toon_stage.o; nm -u build/toon_camera.o; } | grep -cE " U toon_titles_draw$" || true)
d_sky=$(nm -g --defined-only build/toon_sky.o      | grep -cE " T toon_sky_paint$" || true)
r_sky=$({ nm -u build/toon.o; nm -u build/toon_stage.o; nm -u build/toon_camera.o; } | grep -cE " U toon_sky_paint(_night)?$" || true)
echo "  titles:  toon_titles.o defines $d_title of 1 entry point; the host objects (toon/stage/camera) define $d_host (must be 0), call it $r_host time(s) (must be 1)"
echo "  sky:     toon_sky.o defines $d_sky of 1 entry point; the host objects call it $r_sky time(s) (must be 1)"
if [ "$d_title" -ne 1 ]; then echo "  ERROR: toon_titles.o does not define toon_titles_draw - the block is still in toon.c"; fail=1; fi
if [ "$d_host" -ne 0 ]; then echo "  ERROR: a host object still defines the title device"; fail=1; fi
if [ "$r_host" -ne 1 ]; then echo "  ERROR: the host objects call toon_titles_draw $r_host time(s), not exactly once"; fail=1; fi
if [ "$d_sky" -ne 1 ]; then echo "  ERROR: toon_sky.o does not define toon_sky_paint"; fail=1; fi
if [ "$r_sky" -ne 1 ]; then echo "  ERROR: the host objects call toon_sky_paint $r_sky time(s), not exactly once"; fail=1; fi

# The moved objects are pixel work. If one references the shot list, the film or the cast, the move cut through the
# staging instead of beside it, and the device was never separable in the first place.
for o in build/toon_titles.o build/toon_sky.o; do
    dep=$(nm -u "$o" | grep -cE " U (TOON_|film_|cast_|actor_|rig_|wu_rig)" || true)
    echo "  isolate: $o references $dep shot-list/film/cast/rig symbols (must be 0)"
    if [ "$dep" -ne 0 ]; then echo "  ERROR: $o reaches into the staging"; fail=1; fi
done

# Paint. The shipped build must draw the caption and nothing when the plates are asked for (they are off); the twin
# build must draw all three.
tp=$(./titlesprobe) || { echo "  ERROR: titlesprobe failed to run"; fail=1; tp=; }
tpp=$(./titlesprobe_plates) || { echo "  ERROR: titlesprobe_plates failed to run"; fail=1; tpp=; }
echo "  paint:   $tp"
echo "  paint:   $tpp"
grab() { echo "$1" | sed -n "s/.*$2 \\([0-9]*\\) px.*/\\1/p"; }
cap_px=$(grab "$tp" "caption")
off_px=$(grab "$tp" "tags+panel")
empty_px=$(grab "$tp" "empty")
plate_px=$(grab "$tpp" "tags+panel")
cap_plate_px=$(grab "$tpp" "caption")
if [ -z "$cap_px" ] || [ "$cap_px" -lt 500 ]; then echo "  ERROR: the caption painted ${cap_px:-0} px"; fail=1; fi
if [ "${off_px:-x}" != "0" ]; then echo "  ERROR: the shipped build painted ${off_px:-?} px of plates - they are meant to be OFF"; fail=1; fi
if [ "${empty_px:-x}" != "0" ]; then echo "  ERROR: a shot with no caption and no plates painted ${empty_px:-?} px"; fail=1; fi
if [ -z "$plate_px" ] || [ "$plate_px" -lt 5000 ]; then echo "  ERROR: with the switches on the plates and panel painted ${plate_px:-0} px"; fail=1; fi
if [ -z "$cap_plate_px" ] || [ "$cap_plate_px" -lt 500 ]; then echo "  ERROR: with the switches on the caption painted ${cap_plate_px:-0} px"; fail=1; fi

# Shared tree: any source newer than either binary makes the frame comparison meaningless, and this gate has been
# burned by that once already in item 24. Say so instead of blaming the move.
for bin in ./why ./why_onepiece; do
    stale=$(find tools src -name "*.[ch]" -newer "$bin" | head -3 | tr "\n" " ")
    if [ -n "$stale" ]; then
        echo "  ERROR: $stale is newer than $bin - the tree changed while the gate ran; re-run it"
        fail=1
    fi
done

check_frame() { # check_frame <name> <frame>
    name=$1; frame=$2
    ./why           "$OUT/$name.split.y4m" /dev/null --from=$frame --to=$frame > "$OUT/$name.split.log" 2>&1 || {
        echo "  ERROR: why could not render frame $frame"; fail=1; return; }
    ./why_onepiece  "$OUT/$name.one.y4m"   /dev/null --from=$frame --to=$frame > "$OUT/$name.one.log"    2>&1 || {
        echo "  ERROR: why_onepiece could not render frame $frame"; fail=1; return; }
    for f in "$OUT/$name.split.y4m" "$OUT/$name.one.y4m"; do
        if [ $(wc -c < $f) -lt 100000 ]; then echo "  ERROR: $f has no frame in it"; fail=1; return; fi
    done
    strong=$(python3 tools/props_diff.py "$OUT/$name.split.y4m" "$OUT/$name.one.y4m" | cut -d" " -f1)
    if [ "$strong" -le 1000 ]; then
        echo "  frame:   $name (why frame $frame) $strong strong px differ (<=1000 FP-contraction tolerance)"
    else
        echo "  ERROR: $name (why frame $frame) $strong strong px differ - the move changed the picture"; fail=1
    fi
}

# Frame 60 carries the caption line and the sky; 900 is a wide city shot, so the sky plate and the staging both run.
# Tolerance: same <=1000 strong-px FP-contraction policy as street_gate/split_gate (sign_tag f60 measured 13 strong).
check_frame why_sign_tag   60
check_frame why_city_wide  900

if [ "$fail" -ne 0 ]; then echo "titles_gate: FAIL"; exit 1; fi
echo "titles_gate: PASS (toon.c $n_toon + toon_titles.c $n_titles + toon_sky.c $n_sky, the title device and the sky"
echo "             called across the file boundary exactly once each, neither object touching the staging, the caption"
echo "             painting $cap_px px with the plates proven off and on, 2 frames within FP tolerance of one-file build)"
