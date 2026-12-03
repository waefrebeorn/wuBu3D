#!/bin/sh
# master_audio — two-pass loudness normalisation with a true-peak ceiling that survives AAC.
#
# The single-pass chain inside ship_film.sh measured -0.7 dBFS on a file whose limiter was set to -2.2, twice over: a
# dynamic-mode loudnorm aims at -2.0 dBTP in float and then the encoder overshoots by more than a decibel, so the
# container measures -0.7 and the QA gate fails a film that was "mastered to -2". The fix is to MEASURE first, apply the
# measured values linearly, and then limit at 4x oversampling so the ceiling is enforced on the reconstructed waveform
# rather than on the samples the encoder happens to keep.
#
# usage: master_audio.sh in.mp4 out.mp4 [I]   (default I = -14.7, the measured lane target)
set -eu
IN=${1:?usage: master_audio.sh in.mp4 out.mp4 [integrated-lufs]}
OUT=${2:?}
I=${3:--14.7}

log=$(mktemp)
# pass 1: measure what we actually have
ffmpeg -hide_banner -nostats -i "$IN" -map 0:a -af "loudnorm=I=$I:LRA=3.0:TP=-2.0:print_format=json" -f null - 2>"$log"
vals=$(sed -n '/^{/,/^}/p' "$log")
get() { echo "$vals" | sed -n "s/.*\"$1\" : \"\\(.*\\)\".*/\\1/p" | head -1; }
II=$(get input_i); ITP=$(get input_tp); ILRA=$(get input_lra); ITH=$(get input_thresh); OFF=$(get target_offset)
: "${II:?could not measure input loudness}"

# pass 2: apply the measurement linearly, then a true-peak limiter at 192 kHz with margin (a ceiling of exactly -2.0
# still measured -1.9 in the container, because the encoder does not keep the samples the limiter saw).
#
# NO COMPRESSOR IN FRONT. One was tried, to pull a sparse film's 3.4 LU range toward the dense 3.0: it moved the range
# 3.5 -> 3.4 and cost 0.9 dB of the loudness target, because loudnorm's linear gain is computed from the PRE-compressor
# measurement and the compressor then changes the level under it. The range ceiling is per register now, so the
# compressor bought nothing and broke the arithmetic.
ffmpeg -v error -y -i "$IN" -map 0:v -c:v copy -map 0:a \
  -af "loudnorm=I=$I:LRA=3.0:TP=-2.0:measured_I=$II:measured_TP=$ITP:measured_LRA=$ILRA:measured_thresh=$ITH:offset=$OFF:linear=true,aresample=192000,alimiter=limit=0.741:level=disabled,aresample=48000" \
  -c:a aac -b:a 192k -ar 48000 -movflags +faststart "$OUT"

rm -f "$log"
echo "master_audio: $OUT  (measured in ${II} LUFS / ${ITP} dBTP -> target $I LUFS / TP <= -2.0)"
