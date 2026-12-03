#!/bin/sh
# refs_x.sh -- fetch and measure X/Twitter video references, no python.
#
#   sh refs_x.sh <status-id> [<status-id> ...]
#
# For each id: fxtwitter metadata -> highest mp4 -> /opt/data/work/refs/<id>.mp4,
# then ffprobe dimensions/duration, scene-cut counts at two thresholds on a
# DOWNSCALED copy (a 1080x1920 decode does not fit this box's one core), audio
# mean/peak, and one contact sheet of 20 frames with their source times.
# Everything is appended to refs/refs.tsv so the numbers survive the session.
set -u
OUT=${OUT:-/opt/data/work/refs}
mkdir -p "$OUT"
TSV="$OUT/refs.tsv"
[ -f "$TSV" ] || printf 'id\tw\th\tdur\tcuts030\tmean_shot\taudio_mean\taudio_max\ttitle\n' > "$TSV"

for id in "$@"; do
    j="$OUT/$id.json"
    if [ ! -s "$j" ]; then
        curl -sL "https://api.fxtwitter.com/status/$id" -o "$j" || { echo "fetch fail $id"; continue; }
    fi
    url=$(grep -o '"url":"https://video.twimg.com[^"]*"' "$j" | head -1 | sed 's/^"url":"//; s/"$//')
    [ -n "$url" ] || { echo "no video url $id"; continue; }
    # the FIRST "text" in the JSON is the tweet's own text; a greedy regex took the last one and
    # labelled two different references with each other's titles
    title=$(grep -o '"text":"[^"]\{0,80\}' "$j" | head -1 | sed 's/^"text":"//' | tr '\t' ' ')
    mp4="$OUT/$id.mp4"
    [ -s "$mp4" ] || curl -sL "$url" -o "$mp4"
    dims=$(ffprobe -v error -select_streams v:0 -show_entries stream=width,height -of csv=p=0 "$mp4")
    w=$(echo "$dims" | cut -d, -f1); h=$(echo "$dims" | cut -d, -f2)
    dur=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$mp4" | cut -c1-6)
    # scene 0.30 on a 180-wide copy: calibrated against hand counts on the corpus (see watch-video skill)
    cuts=$(ffmpeg -hide_banner -i "$mp4" -vf "scale=180:-2,select='gt(scene,0.30)',showinfo" -f null - 2>&1 | grep -c "pts_time:")
    mean=$(awk -v d="$dur" -v c="$cuts" 'BEGIN{ if (c>0) printf "%.2f", d/(c+1); else printf "n/a" }')
    au=$(ffmpeg -hide_banner -vn -i "$mp4" -af volumedetect -f null - 2>&1)
    am=$(echo "$au" | sed -n 's/.*mean_volume: \(.*\) dB/\1/p' | head -1)
    ax=$(echo "$au" | sed -n 's/.*max_volume: \(.*\) dB/\1/p' | head -1)
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$id" "$w" "$h" "$dur" "$cuts" "$mean" "$am" "$ax" "$title" >> "$TSV"
    printf '%s  %sx%s  %ss  cuts %s  mean shot %s  audio %s/%s dB  %s\n' "$id" "$w" "$h" "$dur" "$cuts" "$mean" "$am" "$ax" "$title"
    # a contact sheet: 20 tiles, 1 every dur/20 seconds, source time burned in
    sheet="$OUT/$id.sheet.png"
    if [ ! -s "$sheet" ]; then
        ffmpeg -hide_banner -v error -y -i "$mp4" -vf "fps=20/$dur,scale=200:-2,drawtext=text='%{pts\:hms}':x=2:y=2:fontsize=14:fontcolor=white:box=1:boxcolor=black@0.6,tile=5x4" -frames:v 1 "$sheet"
    fi
done
