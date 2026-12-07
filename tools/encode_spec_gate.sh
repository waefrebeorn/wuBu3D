#!/bin/sh
# encode_spec_gate — every DELIVERY encode site must match tools/encode_spec.sh.
# Sites: encode.sh ship_film.sh render_film.sh master_audio.sh. (ship_examples.sh and
# build_film.py previews are documented exceptions in encode_spec.sh.)
set -u
cd "$(dirname "$0")/.." || exit 2
fail=0
for f in tools/encode.sh tools/ship_film.sh tools/render_film.sh tools/master_audio.sh; do
    for v in $(grep -oE '\-crf [0-9]+' "$f" | awk '{print $2}' | sort -u); do
        if [ "$v" != "17" ]; then echo "encode_spec_gate: $f uses -crf $v (spec 17)"; fail=1; fi
    done
    for v in $(grep -oE '\-b:a [0-9]+k' "$f" | awk '{print $2}' | sort -u); do
        if [ "$v" != "256k" ]; then echo "encode_spec_gate: $f uses -b:a $v (spec 256k)"; fail=1; fi
    done
    for v in $(grep -oE 'loudnorm=I=-[0-9.]+' "$f" | sort -u); do
        if [ "$v" != "loudnorm=I=-14.7" ]; then echo "encode_spec_gate: $f uses $v (spec loudnorm=I=-14.7)"; fail=1; fi
    done
done
# the spec must actually be sourced by the quick path and the ship path (a spec nobody reads is decoration)
for f in tools/encode.sh tools/ship_film.sh tools/render_film.sh; do
    grep -q "encode_spec.sh" "$f" || { echo "encode_spec_gate: $f does not source encode_spec.sh"; fail=1; }
done
grep -q "ENC_CRF=17" tools/encode_spec.sh || { echo "encode_spec_gate: spec CRF moved"; fail=1; }
if [ "$fail" = 0 ]; then echo "encode_spec_gate: PASS (all delivery sites at CRF17 / AAC256k / I=-14.7, spec sourced)"; fi
exit "$fail"
