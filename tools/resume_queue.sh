#!/bin/sh
# resume_queue.sh — wait for the render already in flight, then finish the queue serially.
#
# Written because the hand-armed chain died with its bash wrapper while ./film6 kept rendering as an orphan, and
# after that nothing was going to pick the queue back up. One script, one loop, PIDs not patterns.
set -e
BOX=$(cd "$(dirname "$0")/.." && pwd)
cd "$BOX"
WAIT_PID=${1:-}
[ -n "$WAIT_PID" ] && shift && while kill -0 "$WAIT_PID" 2>/dev/null; do sleep 30; done

# film 6 may already have a complete y4m from the orphaned render: encode it rather than starting over
if [ -f /tmp/film6/film6.y4m ]; then
    N=$(python3 -c "import os;print(round((os.path.getsize('/tmp/film6/film6.y4m')-39)/1555206))")
    echo "resume: film6 has $N frames of 1397"
    if [ "$N" -ge 1397 ]; then
        tools/encode.sh /tmp/film6/film6.y4m /tmp/film6/mix_final.wav renders/stopsign_eight.mp4
        rm -f /tmp/film6/film6.y4m
        set -- film7 film5 film8 why
    fi
fi
tools/render_queue.sh "$@"
