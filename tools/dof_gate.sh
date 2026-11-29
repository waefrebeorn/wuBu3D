#!/bin/sh
# dof_gate — WORKQUEUE item 21: the shot's focus must reach the picture, and the control must prove it can fail.
#
# The defect is the tree's oldest shape: a correct unit with no caller. `src/wu_dof.c` has passed for as long as the
# suite has had `wu_test_dof_26`, and no film could ask for it — `grep dof tools/*.c` found no caller and `film_opts`
# had no flag, so every frame this tree renders is sharp from the floor to the wall. The unit tests own the optics; this
# gate owns the CONNECTION, which is what a diff of a correct module cannot show.
#
# Four claims, all read off the frames:
#
#   1. the shipped build prints one focus line per shot (the record/flag reached the pass); the control, with the pass
#      compiled out (-DWU_FILM_NO_DOF), prints none;
#   2. a band so wide that no pixel can reach full blur leaves the frame BYTE-IDENTICAL and reports 0 of N px — the
#      early-out that makes every baseline hash in this repo still valid, verified on a real film frame rather than
#      asserted in a comment. (The frame is an interior: at infinity the CoC is 1 by definition, so a frame with sky in
#      it can never print zero, and picking one and calling the difference a bug would be measuring the sky);
#   3. at a shallow band the flag moves the picture, and two focal planes move it DIFFERENTLY — the distance is a
#      parameter, not a switch;
#   4. the control renders the same bytes for every one of those settings, so the numbers above are the pass's and not
#      the flag parser's.
set -e
ON=${1:-./film_lua}
OFF=${2:-./film_lua_nodof}
OUT=${TMPDIR:-/tmp}/dof_gate
mkdir -p "$OUT"
NOOP=30      # shot 0: an interior, so "no pixel is far enough away to blur" is a claim the scene can satisfy
PIC=130      # shot 3: the frame the shallow-band claims are measured on

run() { # run <bin> <name> <frame> <args...>
    bin=$1; name=$2; frame=$3; shift 3
    "$bin" "$OUT/$name.y4m" /dev/null --from="$frame" --to="$frame" "$@" > "$OUT/$name.log" 2>&1
}

run "$ON"  on_base   "$NOOP"
run "$ON"  on_noop   "$NOOP" --dof=2:400
run "$ON"  on_base2  "$PIC"
run "$ON"  on_near   "$PIC"  --dof=2:0.8
run "$ON"  on_far    "$PIC"  --dof=12:0.8
run "$OFF" ctl_base  "$NOOP"
run "$OFF" ctl_noop  "$NOOP" --dof=2:400
run "$OFF" ctl_base2 "$PIC"
run "$OFF" ctl_near  "$PIC"  --dof=2:0.8
run "$OFF" ctl_far   "$PIC"  --dof=12:0.8

fail=0
nline=$(grep -c 'focus: ' "$OUT/on_near.log" || true)
cline=$(grep -c 'focus: ' "$OUT/ctl_near.log" || true)
echo "  on:  $(grep 'focus: ' "$OUT/on_near.log" | tail -1)"
echo "  on:  $(grep 'focus: ' "$OUT/on_noop.log" | tail -1)"
[ "$nline" -ge 1 ] || { echo "  ERROR on: no focus line — the shot's focus never reached the pass"; fail=1; }
[ "$cline" -eq 0 ] || { echo "  ERROR control: a build with dof compiled out still printed a focus line"; fail=1; }

if cmp -s "$OUT/on_noop.y4m" "$OUT/on_base.y4m"; then
    echo "  noop: a 400 m band left frame $NOOP byte-identical ($(md5sum "$OUT/on_base.y4m" | cut -d' ' -f1))"
else
    echo "  ERROR noop: a band no pixel can reach still changed frame $NOOP"; fail=1
fi

if cmp -s "$OUT/on_near.y4m" "$OUT/on_base2.y4m"; then
    echo "  ERROR near: --dof=2:0.8 parsed but frame $PIC is byte-identical — the flag is not connected"; fail=1
else
    echo "  near: $(python3 tools/dof_measure.py "$OUT/on_base2.y4m" "$OUT/on_near.y4m" "$OUT/on_far.y4m" near)"
fi
if cmp -s "$OUT/on_near.y4m" "$OUT/on_far.y4m"; then
    echo "  ERROR plane: focus 2 m and focus 12 m rendered the same frame — the distance is not a parameter"; fail=1
else
    echo "  plane: $(python3 tools/dof_measure.py "$OUT/on_near.y4m" "$OUT/on_far.y4m" "$OUT/on_base2.y4m" near)"
fi

# The record route and the flag route are the same lens. The script below is examples/film.lua with one key added to
# every shot; the flag below is the same two numbers. If the record and the flag disagree about focus, these two frames
# differ, and one of them is lying about the shot.
sed 's/sky = 1/sky = 1, dof = 1, dof_focus = 2, dof_band = 0.8, dof_radius = 8, dof_levels = 3/' examples/film.lua > "$OUT/focus.lua"
"$ON" "$OUT/on_lua.y4m" /dev/null --lua="$OUT/focus.lua" --from="$PIC" --to="$PIC" > "$OUT/on_lua.log" 2>&1
if cmp -s "$OUT/on_lua.y4m" "$OUT/on_near.y4m"; then
    echo "  record: the Lua script's dof keys and --dof=2:0.8 rendered the same frame ($(md5sum "$OUT/on_lua.y4m" | cut -d' ' -f1))"
else
    echo "  ERROR record: the Lua record and the flag describe different lenses ($(md5sum "$OUT/on_lua.y4m" | cut -d' ' -f1) vs $(md5sum "$OUT/on_near.y4m" | cut -d' ' -f1))"; fail=1
fi

# the control: one hash per frame, across every focus setting asked for that frame
ctl_bad=0
ctl_hash=$(md5sum "$OUT/ctl_base.y4m" | cut -d' ' -f1)
for f in ctl_noop; do
    [ "$(md5sum "$OUT/$f.y4m" | cut -d' ' -f1)" = "$ctl_hash" ] || ctl_bad=$((ctl_bad + 1))
done
ctl_hash2=$(md5sum "$OUT/ctl_base2.y4m" | cut -d' ' -f1)
for f in ctl_near ctl_far; do
    [ "$(md5sum "$OUT/$f.y4m" | cut -d' ' -f1)" = "$ctl_hash2" ] || ctl_bad=$((ctl_bad + 1))
done
if [ "$ctl_bad" -eq 0 ]; then
    echo "  control: frame $NOOP (2 settings) $ctl_hash, frame $PIC (3 settings) $ctl_hash2 — the flag is inert with the pass"
    echo "           compiled out, so every difference above is the pass's and not the parser's"
else
    echo "  ERROR control: $ctl_bad of 3 settings changed the picture without the pass"; fail=1
fi

if [ "$fail" -ne 0 ]; then echo "dof_gate: FAIL"; exit 1; fi
echo "dof_gate: PASS (per-shot focus reaches the picture; a 400 m band is a byte no-op; focus 2 m and 12 m differ;"
echo "            the Lua record and the flag render the same lens; the compiled-out control is inert)"
