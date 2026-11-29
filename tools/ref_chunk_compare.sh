#!/bin/sh
# ref_chunk_compare.sh — score a full-resolution render against the reference, chunk by chunk.
#
# The whole film at 1080x1920 is 2,525 x 6.22 MB = 15.7 GB per side and this box has ~5 GB of scratch, so a single-file
# comparison is impossible. This renders N frames at a time, extracts the matching reference window, scores it, and
# deletes both before the next chunk. Peak disk is one chunk (~370 MB at 60 frames), not the film.
#
#   ./ref_chunk_compare.sh ./film_full /tmp/ref/present.mp4 1080 1920 2525 60 /tmp/curve_full.csv
#
# Prints one line per chunk and a final weighted score: an average of per-chunk scores is not the score over the film
# (chunks can differ in length), and only the weighted number is the bar.
set -e
BIN=${1:?binary}
REF=${2:?reference mp4}
W=${3:?width}
H=${4:?height}
TOTAL=${5:?total frames}
CHUNK=${6:-60}
CSV=${7:-/tmp/ref_chunks.csv}
FPS=${FPS:-30}

: > "$CSV"
echo "t0,t1,score8,score4" >> "$CSV"
start=0
sum8=0
sum4=0
nfur=0
while [ "$start" -lt "$TOTAL" ]; do
    end=$((start + CHUNK - 1))
    if [ "$end" -ge "$TOTAL" ]; then end=$((TOTAL - 1)); fi
    n=$((end - start + 1))

    "$BIN" /tmp/_chunk.y4m /tmp/_chunk.wav --ref --cast --from=$start --to=$end >/dev/null 2>&1
    ss=$(awk "BEGIN{printf \"%.4f\", $start/$FPS}")
    ffmpeg -v error -ss "$ss" -i "$REF" -frames:v "$n" -vf "scale=$W:$H,format=yuv444p" \
           -f yuv4mpegpipe /tmp/_refchunk.y4m -y

    s8=$(./cmp_y4m /tmp/_chunk.y4m /tmp/_refchunk.y4m --tol=8 | sed -n 's/.*SCORE \([0-9.]*\).*/\1/p')
    s4=$(./cmp_y4m /tmp/_chunk.y4m /tmp/_refchunk.y4m --tol=4 | sed -n 's/.*SCORE \([0-9.]*\).*/\1/p')
    echo "$start,$end,$s8,$s4" >> "$CSV"
    echo "chunk $start-$end ($n frames): tol8 $s8  tol4 $s4"
    sum8=$(awk "BEGIN{print $sum8 + $s8*$n}")
    sum4=$(awk "BEGIN{print $sum4 + $s4*$n}")
    nfur=$((nfur + n))
    rm -f /tmp/_chunk.y4m /tmp/_refchunk.y4m
    start=$((end + 1))
done
awk "BEGIN{printf \"ref_chunk_compare: %d frames, tol8 %.4f, tol4 %.4f\n\", $nfur, $sum8/$nfur, $sum4/$nfur}"
