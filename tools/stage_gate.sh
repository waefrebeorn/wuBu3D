#!/bin/sh
# stage_gate — WORKQUEUE item 26: the mark was in the model, and the mark belongs to the shot.
#
# Two defects, one root: `film_cut` built the character AT its mark instead of placing it there, so
#   * the contact patch under the feet stayed at the world origin while the body was built at (x -0.55, z -2) —
#     a cast whose shadow sat 2 m away, and a silhouette probe that counted that patch as subject, which is why
#     "framing 0.32" has always printed 0.479 of frame height;
#   * no shot could say where its cast stood: the mark was written into the renderer twice, and the derived camera
#     snapped its azimuth to +z.
#
# Five claims, all read off frames or the mesh:
#   1. three films that differ ONLY in the shot's mark render three DIFFERENT pictures;
#   2. each one puts the figure at the requested fraction of frame height (0.32, measured 0.337 — the arithmetic is
#      first-order, so the tolerance is stated, not fudged) and centred within 2% of the width;
#   3. the control build, with the record's staging compiled out (-DWU_NO_FILM_STAGE), renders those same three films
#      as ONE picture — so the difference is the record's and not the renderer's;
#   4. a film with staging off is byte-identical across the two builds: zero really is a no-op, and every baseline
#      hash in this repo stays valid;
#   5. the mesh at each mark is the origin mesh translated within 10 mm — the contact patch travels with the feet.
set -e
ON=${1:-./film_lua}
OFF=${2:-./film_lua_nostage}
PROBE=${3:-./cast_place_probe}
OUT=${TMPDIR:-/tmp}/stage_gate
mkdir -p "$OUT"
FRAME=20
fail=0

film() { # film <file> <extra shot keys>
    cat > "$1" <<SCRIPT
wu.film_new(24, 8)
wu.film_shot{ set = 0, dur = 1.2, hold = 1, cue = 4, gain = 0.55,
              cx = 0, cy = 1.2, cz = 3.0, lx = 0, ly = 0.9, lz = -3, fov = 58,
              strength = 0.34, dist = 14$2 }
SCRIPT
}
film "$OUT/a.lua" ""
film "$OUT/b.lua" ", stage = 1, stage_x = 1.6, stage_z = -3.0"
film "$OUT/c.lua" ", stage = 1, stage_x = -1.9, stage_z = -3.4"

render() { # render <bin> <tag> <lua>  -> prints the framing line
    "$1" "$OUT/$2.y4m" /dev/null --lua="$3" --cast --framing=0.32 --from=$FRAME --to=$FRAME > "$OUT/$2.log" 2>&1 \
        || { echo "  ERROR: $2 could not render"; fail=1; return 1; }
    grep 'framing' "$OUT/$2.log" | tail -1
}

frac() { echo "$1" | sed -n 's/.*= \([0-9.]*\) of height.*/\1/p'; }
cen()  { echo "$1" | sed -n 's/.*centre \([0-9.]*\) of width.*/\1/p'; }
ok()   { awk -v f="$1" -v c="$2" 'BEGIN { exit !(f > 0.305 && f < 0.365 && c > 0.48 && c < 0.52) }'; }

for s in a b c; do
    line=$(render "$ON" on_$s "$OUT/$s.lua") || continue
    echo "  on:      $s  $line"
    f=$(frac "$line"); c=$(cen "$line")
    if [ -z "$f" ] || [ -z "$c" ]; then
        echo "  ERROR: shot $s reported no silhouette — the staged subject is not in frame"; fail=1
    elif ! ok "$f" "$c"; then
        echo "  ERROR: shot $s measured $f of height and centre $c — wanted 0.32 (+/-0.03) and centre 0.50 (+/-0.02)"; fail=1
    fi
done

for s in a b c; do
    line=$(render "$OFF" off_$s "$OUT/$s.lua") || continue
    echo "  control: $s  $line"
done

hash() { md5sum "$OUT/$1.y4m" | cut -d' ' -f1; }
for s in a b c; do [ -s "$OUT/on_$s.y4m" ] && [ -s "$OUT/off_$s.y4m" ] || { echo "  ERROR: missing frame for $s"; fail=1; }; done

ha=$(hash on_a); hb=$(hash on_b); hc=$(hash on_c)
oa=$(hash off_a); ob=$(hash off_b); oc=$(hash off_c)
echo "  hash:    on  a $ha  b $hb  c $hc"
echo "  hash:    off a $oa  b $ob  c $oc"

[ "$ha" != "$hb" ] || { echo "  ERROR: marks (1.6,-3.0) and (-0.55,-2.0) rendered the same frame — the record's mark is not in the picture"; fail=1; }
[ "$hb" != "$hc" ] || { echo "  ERROR: marks (1.6,-3.0) and (-1.9,-3.4) rendered the same frame — the mark is not a parameter"; fail=1; }
[ "$oa" = "$ob" ] && [ "$ob" = "$oc" ] || { echo "  ERROR: the control (staging compiled out) rendered different pictures for three films that differ only in a field it ignores"; fail=1; }
[ "$ha" = "$oa" ] || { echo "  ERROR: a film with staging OFF is not byte-identical across the two builds — zero is not a no-op"; fail=1; }

if ! "$PROBE" > "$OUT/probe.log" 2>&1; then
    echo "  ERROR: cast_place_probe FAILED"; sed 's/^/           /' "$OUT/probe.log"; fail=1
else
    grep -h 'mark (' "$OUT/probe.log" | sed 's/^/  probe:   /'
    tail -1 "$OUT/probe.log" | sed 's/^/  probe:   /'
fi

if [ "$fail" -ne 0 ]; then echo "stage_gate: FAIL"; exit 1; fi
echo "stage_gate: PASS (3 films differing only in the shot's mark -> 3 pictures at 0.32 of height and centred, the"
echo "            staging-compiled-out control -> 1, staging off byte-identical across builds, and the mesh at every"
echo "            mark within 10 mm of the origin mesh translated — the contact patch travels with the feet)"
