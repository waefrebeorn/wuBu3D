#!/bin/sh
# film_sky_gate — the per-shot backdrop must reach the picture, and the control must prove the gate can fail.
#
# Item 16 built the sky body and left it unwired. The failure this gate exists for is not "the sky is wrong" — the unit
# tests own the gradient and the solid angle — it is "the record says sky and the frame does not have one", which is the
# same shape as the unconnected LUT and the EXR export pasted into the wrong loop.
#
# So it renders the shipped film twice: once from the normal renderer, once from a build with the sky call compiled out
# (-DWU_FILM_NO_SKY). The normal build must print a per-shot count with pixels and disc > 0 and a frame hash that
# differs from the control; the control must print no such line at all.
set -e
ON=${1:-./film_lua}
OFF=${2:-./film_lua_nosky}
OUT=${TMPDIR:-/tmp}/film_sky_gate
mkdir -p "$OUT"

"$ON"  "$OUT/on.y4m"  "$OUT/on.wav"  > "$OUT/on.txt"  2>&1
"$OFF" "$OUT/off.y4m" "$OUT/off.wav" > "$OUT/off.txt" 2>&1

line=$(grep -E 'sky: [0-9]+ of [0-9]+ px filled' "$OUT/on.txt" | tail -1 || true)
ctrl=$(grep -cE 'sky: [0-9]+ of [0-9]+ px filled' "$OUT/off.txt" || true)

fail=0
if [ -z "$line" ]; then
    echo "  ERROR on: no sky line — the record's backdrop never reached the pass"
    fail=1
else
    px=$(echo "$line" | sed -E 's/.*sky: ([0-9]+) of ([0-9]+) px filled.*/\1/')
    tot=$(echo "$line" | sed -E 's/.*sky: ([0-9]+) of ([0-9]+) px filled.*/\2/')
    disc=$(echo "$line" | sed -E 's/.*disc ([0-9]+) px.*/\1/')
    echo "  on:  $line"
    [ "$px" -gt 0 ] || { echo "  ERROR on: sky filled 0 of $tot px"; fail=1; }
    [ "$disc" -gt 0 ] || { echo "  ERROR on: no sun-disc pixel in the sky it filled"; fail=1; }
fi
if [ "$ctrl" -ne 0 ]; then
    echo "  ERROR control: a build with the sky pass compiled out still printed a count"
    fail=1
else
    echo "  off: no sky line (the pass is compiled out — the control)"
fi
if cmp -s "$OUT/on.y4m" "$OUT/off.y4m"; then
    echo "  ERROR: the sky pass changed no byte of the film"
    fail=1
else
    echo "  on/off frames differ: $(md5sum "$OUT/on.y4m" | cut -d' ' -f1) vs $(md5sum "$OUT/off.y4m" | cut -d' ' -f1)"
fi

if [ "$fail" -ne 0 ]; then
    echo "film_sky_gate: FAIL"
    exit 1
fi
echo "film_sky_gate: PASS (per-shot sky reaches the picture; compiled-out control has none)"
