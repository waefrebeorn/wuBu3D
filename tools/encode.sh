#!/bin/sh
# encode.sh — one place for the encode parameters, so the loudness target is not copy-pasted per film.
#
# usage: tools/encode.sh <in.y4m> <mix.wav> <out.mp4>
#
# Loudness/video/audio parameters come from encode_spec.sh (single delivery spec, GAPS H):
# CRF17 / AAC256k / integrated -14.7 LUFS TP -2.0. This quick path is single-pass loudnorm;
# shipped masters go through master_audio.sh (measured two-pass, same target).
set -e
. "$(dirname "$0")/encode_spec.sh"
IN=$1
WAV=$2
OUT=$3
[ -f "$IN" ] || { echo "encode: no input $IN" >&2; exit 1; }
[ -f "$WAV" ] || { echo "encode: no audio $WAV" >&2; exit 1; }
ffmpeg -v warning -y -i "$IN" -i "$WAV" \
  -c:v libx264 -preset veryfast -crf "$ENC_CRF" -maxrate "$ENC_VMAXRATE" -bufsize "$ENC_VBUFSIZE" -pix_fmt yuv420p \
  -c:a aac -b:a "$ENC_AAC" -af "loudnorm=I=$ENC_LUFS:TP=$ENC_TP:LRA=2" \
  -movflags +faststart -shortest "$OUT"
ffmpeg -v error -i "$OUT" -f null - || { echo "encode: DECODE FAILED $OUT" >&2; exit 1; }
echo "encode: $OUT"
ffprobe -v error -show_entries format=duration,size -show_entries stream=codec_type,nb_frames -of default=nw=1 "$OUT"
