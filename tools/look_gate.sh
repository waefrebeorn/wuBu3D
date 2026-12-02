#!/bin/sh
# look_gate.sh -- is the film's light and colour inside the range the reference corpus actually occupies?
#
# The corpus is the 65 measured rows of docs/REF_INTAKE.json, read with the same instrument (tools/wu_refstat.c) at the
# same size, so the numbers are comparable rather than merely similar:
#
#     luma   min 42.0   p10 66.9   p50 105.8   p90 139.2   max 197.8
#     sat    min 0.134   p10 0.293  p50 0.412   p90 0.558   max 0.678
#
# The gate holds a film to the 10th..90th percentile band on both. Outside it a film is not "wrong", it is unlike the
# films it is competing with: too bright reads as toy, too flat reads as grey, and a viewer scrolling past says which
# without being able to name it.
#
# usage: sh tools/look_gate.sh <file.mp4|file.y4m> [label]
# exit:  0 pass, 1 fail
set -e
SRC=$1
LABEL=${2:-$(basename "$SRC")}
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/.."
TMP=${TMPDIR:-/tmp}/look.$$
mkdir -p "$TMP"

[ -x ./wu_refstat ] || { echo "look_gate: build wu_refstat first"; exit 1; }
[ -f "$SRC" ] || { echo "look_gate: no $SRC"; exit 1; }

measure() {
    ffmpeg -v error -i "$1" -vf "fps=30,scale=180:320" -f rawvideo -pix_fmt rgb24 - 2>/dev/null \
        | ./wu_refstat 180 320 30 | tail -1
}

_m=$(measure "$SRC")
luma=$(echo "$_m" | awk '{print $2}')
sat=$(echo "$_m" | awk '{print $4}')
echo "look_gate: $LABEL -- luma $luma (band 66.9..139.2), saturation $sat (band 0.293..0.558)"

RC=0
awk -v l="$luma" 'BEGIN{ if (l < 66.9) { printf "  FAIL luma %.1f under the corpus p10: the film is darker than 90%% of the references\n", l; exit 1 } if (l > 139.2) { printf "  FAIL luma %.1f over the corpus p90: brighter than 90%% of the references\n", l; exit 1 } }' || RC=1
awk -v s="$sat" 'BEGIN{ if (s < 0.293) { printf "  FAIL saturation %.3f under p10: the film is greyer than 90%% of the references\n", s; exit 1 } if (s > 0.558) { printf "  FAIL saturation %.3f over p90: more saturated than 90%% of the references\n", s; exit 1 } }' || RC=1

# CONTROL: the same clip pushed a quarter stop brighter must fail this gate. A look gate that passes a clip it was
# handed already overexposed is measuring nothing.
ffmpeg -v error -y -i "$SRC" -vf "eq=brightness=0.25" -t 5 "$TMP/bright.mp4" 2>/dev/null
_cm=$(measure "$TMP/bright.mp4")
cluma=$(echo "$_cm" | awk '{print $2}')
if [ "$(awk -v l="$cluma" 'BEGIN{ print (l > 139.2) ? 1 : 0 }')" = "1" ]; then
    echo "  control (clip brightened): luma $cluma -- FAIL as required"
else
    echo "  control (clip brightened): luma $cluma -- DID NOT FAIL, the gate cannot see an overexposed film"
    RC=1
fi

rm -rf "$TMP"
[ $RC -eq 0 ] && echo "look_gate: PASS" || echo "look_gate: FAIL"
exit $RC
