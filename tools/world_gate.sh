#!/bin/sh
# world_gate: does every shot actually draw a world?
#
# The rail film shipped a character on flat indigo because the camera sat 37 m from the set: film_build_set drew nothing,
# every ground strip reported "wrote 0", and the frame was returned as finished. The engine knew -- the strip write counter
# is the number that would have caught it -- and nobody asked it. This asks it, on a sample of frames across every film,
# and fails on any sampled frame where the ground wrote no pixels at all.
#
# usage: sh tools/world_gate.sh [samples-per-film]
set -u
SAMPLES=${1:-16}
fail=0
printf '%-8s %-6s %-8s %s\n' film frame eye ground
for bin in film2 why toon film10; do
    [ -x "./$bin" ] || continue
    total=$(./$bin /tmp/wg_probe.y4m /tmp/wg_probe.wav --from=0 --to=0 2>&1 | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    [ -n "${total:-}" ] || { echo "$bin: could not read frame count"; fail=1; continue; }
    i=0
    while [ "$i" -lt "$SAMPLES" ]; do
        f=$(( i * total / SAMPLES ))
        out=$(FILM_SET_DEBUG=1 ./$bin /tmp/wg_probe.y4m /tmp/wg_probe.wav --from=$f --to=$f 2>&1)
        eye=$(printf '%s\n' "$out" | sed -n 's/.*eye=(\(.*\)).*/\1/p' | head -1)
        strips=$(printf '%s\n' "$out" | grep -c 'strip ')
        zero=$(printf '%s\n' "$out" | grep -c 'wrote 0')
        if [ "$strips" -gt 0 ] && [ "$zero" -ge "$strips" ]; then
            printf '%-8s %-6s %-22s WORLD-LESS (all %s strips wrote 0)\n' "$bin" "$f" "$eye" "$strips"
            fail=1
        fi
        i=$(( i + 1 ))
    done
done
if [ "$fail" = 0 ]; then
    echo "world_gate: PASS (every sampled frame drew ground)"
else
    echo "world_gate: FAIL (shots above render no world)"
fi
exit $fail
