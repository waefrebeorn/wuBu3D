#!/bin/sh
# encode.sh — one place for the encode parameters, so the loudness target is not copy-pasted per film.
#
# usage: tools/encode.sh <in.y4m> <mix.wav> <out.mp4>
#
# Loudness target: -13 LUFS / TP -1.0 / LRA 2. Measured references run -10.6 to -16.7 LUFS with LRA 1-2.5
# (docs/AUDIO_LOUDNESS.md); the -16 target used on the first films sits at the quiet end and reads thin.
set -e
IN=$1
WAV=$2
OUT=$3
[ -f "$IN" ] || { echo "encode: no input $IN" >&2; exit 1; }
[ -f "$WAV" ] || { echo "encode: no audio $WAV" >&2; exit 1; }
ffmpeg -v warning -y -i "$IN" -i "$WAV" \
  -c:v libx264 -preset veryfast -crf 21 -pix_fmt yuv420p \
  -c:a aac -b:a 160k -af "loudnorm=I=-13:TP=-1.0:LRA=2" \
  -movflags +faststart -shortest "$OUT"
ffmpeg -v error -i "$OUT" -f null - || { echo "encode: DECODE FAILED $OUT" >&2; exit 1; }
echo "encode: $OUT"
ffprobe -v error -show_entries format=duration,size -show_entries stream=codec_type,nb_frames -of default=nw=1 "$OUT"
