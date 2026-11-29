#!/bin/sh
# render_queue.sh — render and encode films ONE AT A TIME, in the order given.
#
#   tools/render_queue.sh film6 film7 film5 film8 why
#
# Why a script: the hand-armed chains used `while pgrep -f "^\./film7"` guards, and two guards armed at different
# times both saw "nothing running" in the gap between one film's encode and the next film's first frame, so two
# renderers shared a box that behaves like one core and both crawled at ~12% CPU. One process, one loop, one queue.
#
# RESUMES a partial render. A y4m interrupted by a kill or a full disk is truncated to its last COMPLETE frame and
# only the remainder is rendered, then appended. y4m frames are a 6-byte "FRAME\n" marker plus w*h*1.5 bytes: the
# arithmetic must use that chunk size, not w*h*1.5, or the truncation lands mid-frame and the file decodes N
# frames and then dies with "Invalid data found when processing input".
set -e
BOX=$(cd "$(dirname "$0")/.." && pwd)
cd "$BOX"
[ $# -gt 0 ] || { echo "usage: tools/render_queue.sh <film> [film...]" >&2; exit 2; }

total_of() {  # expected frame count from the generated script header
    python3 - "$1" <<'EOF'
import re, sys
try:
    h = open("tools/%s_script.h" % sys.argv[1]).read()
except OSError:
    print(0); raise SystemExit
t = float(re.search(r"#define TOON_TOTAL ([\d.]+)f", h).group(1))
print(int(round(t * 30)))
EOF
}

for f in "$@"; do
    case "$f" in
        why)     OUT=renders/why_red_amber.mp4 ;;
        film2)   OUT=renders/npc_route.mp4 ;;
        film5)   OUT=renders/manhole_round.mp4 ;;
        film6)   OUT=renders/stopsign_eight.mp4 ;;
        film7)   OUT=renders/hydrant_colours.mp4 ;;
        film8)   OUT=renders/centreline.mp4 ;;
        film9)   OUT=renders/bus_yellow.mp4 ;;
        film10)  OUT=renders/crosswalk_stripes.mp4 ;;
        *)       OUT=renders/$f.mp4 ;;
    esac
    TMP=/tmp/$f
    Y4M=$TMP/$f.y4m
    SIZE=1555206          # 6 + 540*960*1.5
    [ -x "./$f" ] || { echo "queue: no binary ./$f (run make $f)" >&2; exit 1; }
    [ -f "$TMP/mix_final.wav" ] || { echo "queue: no $TMP/mix_final.wav (run tools/${f}_build.py)" >&2; exit 1; }

    TOTAL=$(total_of "$f")
    DONE=0
    [ -f "$Y4M" ] && DONE=$(python3 -c "import os;print(max(0,(os.path.getsize('$Y4M')-39)//$SIZE))")

    if [ "$TOTAL" -gt 0 ] && [ "$DONE" -gt 0 ] && [ "$DONE" -lt "$TOTAL" ]; then
        echo "queue: $f resuming at $DONE/$TOTAL"
        python3 -c "import os;os.truncate('$Y4M',39+$DONE*$SIZE)"
        ./"$f" "$TMP/$f.tail.y4m" "$TMP/cues.wav" --from="$DONE" --to="$((TOTAL-1))" > "$TMP/tail.log" 2>&1
        tail -c +40 "$TMP/$f.tail.y4m" >> "$Y4M"
        rm -f "$TMP/$f.tail.y4m"
        GOT=$(python3 -c "import os;print(round((os.path.getsize('$Y4M')-39)/$SIZE))")
        echo "queue: $f assembled $GOT/$TOTAL"
        [ "$GOT" -eq "$TOTAL" ] || { echo "queue: FRAME COUNT MISMATCH on $f" >&2; exit 1; }
    else
        echo "queue: rendering $f -> $OUT"
        ./"$f" "$Y4M" "$TMP/cues.wav" > "$TMP/render.log" 2>&1
    fi
    tools/encode.sh "$Y4M" "$TMP/mix_final.wav" "$OUT"
    rm -f "$Y4M"
    echo "queue: done $f"
done
echo "queue: all films complete"
