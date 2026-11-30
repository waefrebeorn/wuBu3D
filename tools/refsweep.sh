#!/bin/sh
# refsweep.sh — re-measure every reference still on disk at the settings the hand count says are right.
#
# The corpus was measured at 2 fps (a sampler that cannot see a cut shorter than 0.5 s) and then re-run at 30 fps with
# a threshold chosen for 2 fps (which undercounts by about 2x). Both numbers were wrong for opposite reasons. This
# sweep uses 30 fps and threshold 12, which reproduces the one thing that is not a detector: ten distinct setups
# counted by eye in fifteen seconds of jizelle_patriot's short = 1.5 s mean shot (this measures 1.56 s).
#
# ffmpeg pipes straight into the C tool, so no reference ever writes a raw intermediate to the 25 GB volume.
cd /opt/data/work/wubu3d || exit 1
OUT=docs/REF_CALIBRATED.tsv
# No gap override. The invocation used to pass 10 as the merge window, which is (int)(30 * 0.35): the python reference
# merges candidates closer than 10.5 frames and the C merged closer than 10, so a pair exactly 10 apart counted as two
# cuts in the sweep and one everywhere else. One film in this corpus had such a pair, and the sweep was the odd one out.
TOOL=${TOOL:-/tmp/wu_refstat}
[ -x "$TOOL" ] || { echo "refsweep: no $TOOL" >&2; exit 1; }
# FORCE=1 re-measures everything. Without it the sweep skips any film already in the table -- right for resuming an
# interrupted run, wrong for correcting one: a fixed instrument re-run against a full table skipped all 17 rows and left
# the wrong numbers in place looking freshly generated.
if [ "${FORCE:-0}" = "1" ]; then
    printf 'id\tframes\tduration_s\tcuts\tmean_s\tmedian_s\tluma\tsat\n' > "$OUT"
else
    [ -f "$OUT" ] || printf 'id\tframes\tduration_s\tcuts\tmean_s\tmedian_s\tluma\tsat\n' > "$OUT"
fi

for f in /tmp/refs/*.mp4; do
    [ -f "$f" ] || continue
    id=$(basename "$f" .mp4)
    [ "${FORCE:-0}" = "1" ] || { grep -q "^$id	" "$OUT" && continue; }
    line=$(ffmpeg -v error -i "$f" -vf "fps=30,scale=180:320" -f rawvideo -pix_fmt rgb24 - 2>/dev/null \
           | "$TOOL" 180 320 30)
    frames=$(printf '%s\n' "$line" | awk '/^frames/{print $2}')
    dur=$(printf '%s\n' "$line" | awk '/^frames/{print $6}')
    cuts=$(printf '%s\n' "$line" | awk '/^cuts/{print $2}')
    mean=$(printf '%s\n' "$line" | awk '/^cuts/{print $4}')
    med=$(printf '%s\n' "$line" | awk '/^cuts/{print $6}')
    luma=$(printf '%s\n' "$line" | awk '/^luma/{print $2}')
    sat=$(printf '%s\n' "$line" | awk '/^luma/{print $4}')
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$frames" "$dur" "$cuts" "$mean" "$med" "$luma" "$sat" >> "$OUT"
    printf '%s %s s cuts %s mean %s\n' "$id" "$dur" "$cuts" "$mean"
done

echo "--- sweep done, corpus means (30 fps, threshold 12):"
awk -F'\t' 'NR>1 && $4+0>0 {n++; m+=$5; d+=$3; c+=$4}
            END{printf "%d films  mean shot %.3f s  mean duration %.1f s  total cuts %d\n", n, m/n, d/n, c}' "$OUT"
