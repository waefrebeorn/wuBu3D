#!/bin/sh
# clutter_sweep: distribution of the composition measure across every film.
#
# The measure is the fraction of a subject's OUTLINE whose neighbouring pixel is much brighter than the actor and near
# enough to be an object rather than sky. Validated once: 27/2366 (0.011) on a frame with a lit green signal behind the
# character's head, 2/2033 (0.001) on a clean control. One validated pair is not a threshold, so this samples the fleet and
# prints every raw count rather than a verdict -- the point is to see what normal looks like before anything gates on it.
#
# usage: sh tools/clutter_sweep.sh [samples-per-film] [out.tsv]
set -u
N=${1:-8}
OUT=${2:-/tmp/clutter.tsv}
printf 'film\tframe\tshot\tbody\tholes\toutline\tbright\tactor_luma\n' > "$OUT"
for bin in film2 why toon film10; do
    [ -x "./$bin" ] || continue
    total=$(./$bin /tmp/cs.y4m /tmp/cs.wav --from=0 --to=0 2>&1 | sed -n 's/.*, \([0-9]\{1,\}\) frames at.*/\1/p' | head -1)
    [ -n "${total:-}" ] || continue
    i=0
    while [ "$i" -lt "$N" ]; do
        f=$(( (i * total / N) + total / (2 * N) ))
        line=$(WU_VIS=1 WU_CLUTTER_DEBUG=1 ./$bin /tmp/cs.y4m /tmp/cs.wav --from=$f --to=$f 2>/dev/null | grep -m1 'clutter-dbg: body')
        [ -n "$line" ] || { i=$(( i + 1 )); continue; }
        body=$(printf '%s' "$line" | sed -n 's/.*body \([0-9]*\),.*/\1/p')
        holes=$(printf '%s' "$line" | sed -n 's/.*holes \([0-9]*\) hot.*/\1/p')
        outline=$(printf '%s' "$line" | sed -n 's/.*outline \([0-9]*\) bright.*/\1/p')
        bright=$(printf '%s' "$line" | sed -n 's/.*bright \([0-9]*\),.*/\1/p')
        luma=$(printf '%s' "$line" | sed -n 's/.*luma \([0-9]*\).*/\1/p')
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$bin" "$f" "?" "${body:-}" "${holes:-}" "${outline:-}" "${bright:-}" "${luma:-}" >> "$OUT"
        i=$(( i + 1 ))
    done
done
echo "wrote $OUT"
