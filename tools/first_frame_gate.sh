#!/bin/sh
# first_frame_gate.sh -- the first frame a viewer sees must be the picture, not a fade from black.
#
# On a feed that autoplays muted in a scroll the opening frame IS the advertisement: it is on screen before the sound,
# before the second frame, and it is the only frame many people will ever see. A quarter second of black at the head of
# the file spends that frame on nothing.
#
# Measured with ffmpeg's own per-frame luma (signalstats YAVG), so the number is luma in the same units as everything
# else in this tree. Two failures:
#   - frame 0 under 40 luma: the film starts black or near black
#   - frame 0 under 60% of the steady-state mean: an opening ramp, even a short one, so what the viewer sees first is a
#     dimmer frame than the film
#
# usage: sh tools/first_frame_gate.sh <file.mp4|file.y4m>
# exit:  0 pass, 1 fail
set -e
SRC=$1
[ -f "$SRC" ] || { echo "first_frame_gate: no $SRC"; exit 1; }
TMP=${TMPDIR:-/tmp}/ffg.$$
mkdir -p "$TMP"

ffmpeg -hide_banner -i "$SRC" -vf "signalstats,metadata=print:file=$TMP/ss.txt" -frames:v 90 -f null - 2>/dev/null || true
grep -o 'YAVG=[0-9.]*' "$TMP/ss.txt" | cut -d= -f2 > "$TMP/luma.txt"
N=$(wc -l < "$TMP/luma.txt")
[ "$N" -ge 10 ] || { echo "first_frame_gate: only $N frames measured"; exit 1; }

FIRST=$(head -1 "$TMP/luma.txt")
STEADY=$(tail -n +11 "$TMP/luma.txt" | awk '{s+=$1; n++} END{ if (n) printf "%.1f", s/n; else print 0 }')
echo "first_frame_gate: $(basename "$SRC") -- frame 0 luma $FIRST, steady-state $STEADY over $((N-10)) frames"

RC=0
awk -v l="$FIRST" 'BEGIN{ if (l+0 < 40) { printf "  FAIL frame 0 is luma %.1f: the film opens on black\n", l+0; exit 1 } }' || RC=1
awk -v f="$FIRST" -v s="$STEADY" 'BEGIN{ if (s+0 > 0 && f+0 < 0.60*s) { printf "  FAIL frame 0 is %.0f%% of the steady state: the film opens on a ramp, not a picture\n", 100*f/s; exit 1 } }' || RC=1

# CONTROL: the same clip with black spliced onto the front must fail. Built here rather than trusted, because the defect
# being gated was invisible for sixty films: a fade from black looks like a title card until it is measured.
ffmpeg -v error -y -f lavfi -i "color=c=black:s=540x960:d=0.5:r=30" -i "$SRC" -filter_complex "[0:v][1:v]concat=n=2:v=1[o]" \
    -map "[o]" -t 4 "$TMP/blackhead.mp4" 2>/dev/null
ffmpeg -hide_banner -i "$TMP/blackhead.mp4" -vf "signalstats,metadata=print:file=$TMP/cs.txt" -frames:v 20 -f null - 2>/dev/null || true
CFIRST=$(grep -o 'YAVG=[0-9.]*' "$TMP/cs.txt" | head -1 | cut -d= -f2)
if [ "$(awk -v l="$CFIRST" 'BEGIN{ print (l+0 < 40) ? 1 : 0 }')" = "1" ]; then
    echo "  control (black spliced on the front): frame 0 luma $CFIRST -- FAIL as required"
else
    echo "  control (black spliced on the front): frame 0 luma $CFIRST -- DID NOT FAIL, this gate cannot see a black opening"
    RC=1
fi

rm -rf "$TMP"
[ $RC -eq 0 ] && echo "first_frame_gate: PASS" || echo "first_frame_gate: FAIL"
exit $RC
