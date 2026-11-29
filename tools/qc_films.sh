#!/bin/sh
# qc_films.sh — the checks that actually catch a bad delivery, per file.
#
#   tools/qc_films.sh renders/*.mp4
#
# For each film: does it decode at all, do the stream durations agree (an audio track shorter than the picture is
# the classic mux bug), is there a frozen stretch longer than a second (a stuck shot), and is the first half-second
# not black (a fade-in hole)?
set -e
[ $# -gt 0 ] || set -- renders/*.mp4
printf '%-28s %8s %8s %8s %8s %s\n' FILE DUR_V DUR_A DRIFT FREEZE FIRST
for f in "$@"; do
    [ -f "$f" ] || continue
    V=$(ffprobe -v error -select_streams v:0 -show_entries stream=duration -of default=nw=1:nk=1 "$f" 2>/dev/null || echo 0)
    A=$(ffprobe -v error -select_streams a:0 -show_entries stream=duration -of default=nw=1:nk=1 "$f" 2>/dev/null || echo 0)
    DRIFT=$(python3 -c "print('%.2f' % (float('$V' or 0) - float('$A' or 0)))")
    # freezedetect reports the longest frozen run; noise-tolerant defaults (0.003) so a still frame is not a freeze
    FRZ=$(ffmpeg -v info -i "$f" -vf "freezedetect=n=0.003:d=1.0" -map 0:v -f null - 2>&1 |
          grep -o "freeze_duration: [0-9.]*" | awk '{print $2}' | sort -rn | head -1)
    [ -n "$FRZ" ] || FRZ=0
    # mean luma of the first 15 frames: a fade from black reads as 'black' here and is usually a defect
    FIRST=$(ffmpeg -v error -i "$f" -frames:v 15 -vf "scale=32:32,format=gray" -f rawvideo - 2>/dev/null |
            od -An -tu1 -v | awk '{for(i=1;i<=NF;i++){s+=$i;n++}} END{if(n>0)printf "%.0f", s/n; else printf "0"}')
    printf '%-28s %8s %8s %8s %8s %s\n' "$(basename "$f")" "$V" "$A" "$DRIFT" "$FRZ" "${FIRST:-0}"
done
