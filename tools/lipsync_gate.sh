#!/bin/sh
# lipsync_gate.sh -- the mouth must follow the voice, and the control proves the check can see it not doing so.
#
# The renderer publishes the envelope it used, one line per frame, under WU_DUMP_TIMELINE. The mix is measured by
# tools/audio_rms.c on the same frame grid. lipsync_score compares them. Nothing here looks at a picture: a mouth synced
# to a voice and a mouth moved by a spelling look identical in a still.
#
# usage: sh tools/lipsync_gate.sh [film]      (default film2)
# exit:  0 pass, 1 fail
set -e
FILM=${1:-film2}
HERE=$(cd "$(dirname "$0")" && pwd)
cd "$HERE/.."
TMP=${TMPDIR:-/tmp}/lipsync.$$
mkdir -p "$TMP"

BIN=./$FILM
[ -x "$BIN" ] || { echo "lipsync_gate: no $BIN binary"; exit 1; }
[ -x ./audio_rms ] || { cc -O2 -o audio_rms tools/audio_rms.c -lm; }
[ -x ./lipsync_score ] || { cc -O2 -o lipsync_score tools/lipsync_score.c -lm; }

MIX=/tmp/$FILM/mix_final.wav
[ -f "$MIX" ] || MIX=/tmp/$FILM/mix.wav
[ -f "$MIX" ] || { echo "lipsync_gate: no mix for $FILM"; exit 1; }

./audio_rms "$MIX" 30 > "$TMP/rms.txt"
WU_DUMP_TIMELINE=1 "$BIN" "$TMP/x.y4m" "$TMP/x.wav" --from=0 --to=999999 2> "$TMP/tl.txt" >/dev/null || true
awk '/^t /{ for (i = 1; i < NF; ++i) if ($i == "env") print $(i + 1) }' "$TMP/tl.txt" > "$TMP/env.txt"

echo "lipsync_gate: $FILM, $(wc -l < "$TMP/env.txt") frames"
./lipsync_score "$TMP/env.txt" "$TMP/rms.txt"
rc=$?

# CONTROL: the same two series with the envelope shifted by half a second must FAIL the same gate. A check that passes
# on a shifted mouth is not measuring sync.
awk 'BEGIN{ for (i = 0; i < 15; ++i) print "0.0" } { print }' "$TMP/env.txt" | head -n "$(wc -l < "$TMP/rms.txt")" > "$TMP/env_late.txt"
./lipsync_score "$TMP/env_late.txt" "$TMP/rms.txt" > "$TMP/ctl.txt" 2>&1 && CTL=PASS || CTL=FAIL
echo "  control (envelope delayed 0.5 s): $CTL $(grep -m1 'corr' "$TMP/ctl.txt" | tr -s ' ')"
if [ "$CTL" != "FAIL" ]; then echo "  FAIL the control passed: this gate cannot see a desynced mouth"; exit 1; fi

rm -rf "$TMP"
exit $rc
