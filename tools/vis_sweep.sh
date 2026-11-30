#!/bin/sh
# vis_sweep: subject visibility across every film, sampled. The only QA signal in this build that has been validated
# against frames a human looked at (0.98 on a legible medium shot, 0.25 on a head-over-a-wall).
#
# usage: sh tools/vis_sweep.sh [samples-per-film]
set -u
N=${1:-4}
printf '%-8s %-6s %-6s %s\n' film frame shot visible
for bin in film2 why toon film10; do
    [ -x "./$bin" ] || continue
    total=$(./$bin /tmp/vs.y4m /tmp/vs.wav --from=0 --to=0 2>&1 | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    [ -n "${total:-}" ] || continue
    i=0
    while [ "$i" -lt "$N" ]; do
        f=$(( (i * total / N) + total / (2 * N) ))
        line=$(WU_VIS=1 ./$bin /tmp/vs.y4m /tmp/vs.wav --from=$f --to=$f 2>&1 | grep -m1 '^vis')
        printf '%-8s %-6s %-6s %s\n' "$bin" "$f" \
            "$(printf '%s' "$line" | sed -n 's/.*shot \([0-9]*\).*/\1/p')" \
            "$(printf '%s' "$line" | sed -n 's/^vis frame [0-9]* shot [0-9]*: \([0-9.]*\) visible.*/\1/p')"
        i=$(( i + 1 ))
    done
done
