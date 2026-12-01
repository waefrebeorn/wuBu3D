#!/bin/sh
# storyboard -- the sheet you approve BEFORE the render, which is what the reference pipeline asks for and this tree
# did not have.
#
# A reference posted to this box (@Yarad_ai, the "animate" skill) gates its own render on three review artifacts:
# a BEAT TABLE, STYLE FRAMES and a STORYBOARD, checked before any minutes are spent rendering. That is the right order
# and this box had it backwards: every defect in this session -- a film with no close-up, a 4.7 s freeze, captions that
# do not spell the sentence, captions rendered at 2.8% of the frame height -- was visible on a sheet and none of them
# needed a render to find. So: one image, one row per shot, the card that plays on it, and the size it asked for.
#
# usage: sh tools/storyboard.sh [film] [cols] [cell_w]
#   writes docs/STORYBOARD_<film>.md and /tmp/<film>_storyboard.png
# exit:  0 built, 1 render/tile failed

set -e
FILM="${1:-film2}"
COLS="${2:-5}"
CELLW="${3:-216}"
cd "$(dirname "$0")/.."
[ -x "./$FILM" ] || { echo "storyboard: no ./$FILM -- build it first"; exit 2; }

HDR="tools/${FILM}_script.h"
[ -f "$HDR" ] || HDR=$(ls tools/*_script.h | head -1)
CELLH=$((CELLW * 16 / 9))

# one frame per shot, from the film's own cut plan
FRAMES=$(WU_SHOT_PLAN=1 "./$FILM" /tmp/sb.y4m /tmp/sb.wav --from=0 --to=0 2>/dev/null \
         | sed -n 's/^plan frame \([0-9]*\) shot [0-9]*$/\1/p' | paste -sd, -)
[ -n "$FRAMES" ] || { echo "storyboard: the film printed no cut plan"; exit 1; }
N=$(printf '%s' "$FRAMES" | tr ',' '\n' | wc -l | tr -d ' ')
ROWS=$(( (N + COLS - 1) / COLS ))

echo "storyboard: $FILM, $N shots, ${COLS}x${ROWS} at ${CELLW}px"
if [ "${SB_REUSE:-0}" = "1" ] && [ -f /tmp/sb.y4m ]; then
    echo "storyboard: reusing /tmp/sb.y4m"
else
    timeout 1800 "./$FILM" /tmp/sb.y4m /tmp/sb.wav --frames="$FRAMES" >/dev/null 2>&1
fi || {
    echo "storyboard: render failed"; exit 1; }
ffmpeg -v error -y -i /tmp/sb.y4m -vf "scale=${CELLW}:${CELLH},tile=${COLS}x${ROWS}:padding=6:color=0x101014" \
    -frames:v 1 "/tmp/${FILM}_storyboard.png" || { echo "storyboard: tile failed"; exit 1; }

# the table: shot, time, length, the size it asked for, the card that plays on it
awk -v FILM="$FILM" '
function hhmmss(t) { return sprintf("%d:%05.2f", int(t/60), t - 60*int(t/60)) }
/^static const ToonShot/ { shots = 1; next }
shots && /^};/ { shots = 0 }
shots { if (match($0, /^    \{ [0-9]+, [0-9.]+f/)) {
            line = $0; sub(/^    \{ [0-9]+, /, "", line); sub(/f,.*/, "", line)
            w = $0; sub(/.*, /, "", w); sub(/f \},$/, "", w)
            n++; sd[n] = line + 0; sw[n] = w + 0 } }
/TOON_CAPTION\[/ { caps = 1; next }
caps && /^};/ { caps = 0 }
caps { if (match($0, /^    \{ "[^"]*"/)) {
            txt = substr($0, RSTART, RLENGTH); gsub(/^    \{ "/, "", txt); gsub(/"$/, "", txt)
            rest = $0; sub(/^.*", /, "", rest); sub(/f,.*/, "", rest)
            ct[m] = rest + 0; cc[m] = txt; m++ } }
END {
    print "# Storyboard -- " FILM "\n"
    print "| # | at | len | asks | card |"
    print "|---|----|-----|------|------|"
    t = 0; idx = 0
    for (i = 1; i <= n; ++i) {
        played = ""
        for (j = 0; j < m; ++j)
            if (ct[j] >= t - 0.001 && ct[j] < t + sd[i] - 0.001) played = played (played == "" ? "" : " / ") cc[j]
        printf "| %d | %s | %.2f s | %.3f | %s |\n", idx++, hhmmss(t), sd[i], sw[i], played
        t += sd[i]
    }
    printf "\n%d shots, %.2f s, mean %.2f s\n", idx, t, (idx ? t / idx : 0)
}
' "$HDR" > "docs/STORYBOARD_${FILM}.md"

echo "storyboard: /tmp/${FILM}_storyboard.png  (${COLS}x${ROWS} cells) and docs/STORYBOARD_${FILM}.md"
echo "storyboard: PASS"
