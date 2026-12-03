#!/bin/sh
# master_audio — measure, apply linearly, limit at 4x oversampling, then CORRECT THE RESIDUAL.
#
# The old chain aimed loudnorm at I=-14.7 with linear=true and then limited at -2.6 dBFS. On a sparse, voice-only film the
# limiter took 1.1 dB out of the result and the container measured -15.8 — outside the +-1 dB gate that the same lane
# target is judged by, on a film where nothing was wrong but the arithmetic. It is not the limiter's fault: loudnorm's
# linear gain is computed from the pre-limiter measurement, so whatever the limiter removes is simply missing.
#
# So the output is measured and corrected: up to three residual passes, each adding the shortfall as a static gain in
# front of the limiter and re-limiting at 4x. The peak is re-measured each pass; a pass that cannot gain without pushing
# TP above -2.0 takes the largest gain that keeps the ceiling and stops.
#
# usage: master_audio.sh in.mp4 out.mp4 [I]   (default I = -14.7, the measured lane target)
set -eu
IN=${1:?usage: master_audio.sh in.mp4 out.mp4 [integrated-lufs]}
OUT=${2:?}
I=${3:--14.7}

log=$(mktemp)
trap 'rm -f "$log"' EXIT

measure_i() {
    ffmpeg -hide_banner -nostats -i "$1" -map 0:a -af "loudnorm=I=$I:LRA=3.0:TP=-2.0:print_format=json" -f null - 2>"$log"
    sed -n '/^{/,/^}/p' "$log"
}
get() { echo "$2" | sed -n "s/.*\"$1\" : \"\\(.*\\)\".*/\\1/p" | head -1; }

vals=$(measure_i "$IN")
II=$(get input_i "$vals"); ITP=$(get input_tp "$vals"); ILRA=$(get input_lra "$vals")
ITH=$(get input_thresh "$vals"); OFF=$(get target_offset "$vals")
: "${II:?could not measure input loudness}"

encode() {   # $1 = extra static gain in dB, $2 = output path
    ffmpeg -v error -y -i "$IN" -map 0:v -c:v copy -map 0:a \
      -af "loudnorm=I=$I:LRA=3.0:TP=-2.0:measured_I=$II:measured_TP=$ITP:measured_LRA=$ILRA:measured_thresh=$ITH:offset=$OFF:linear=true,volume=$1dB,aresample=192000,alimiter=limit=0.741:level=disabled,aresample=48000" \
      -c:a aac -b:a 192k -ar 48000 -movflags +faststart "$2"
}

gain=0
pass=0
encode 0 "$OUT"
while [ $pass -lt 3 ]; do
    out=$(measure_i "$OUT")
    OI=$(get input_i "$out"); OTP=$(get input_tp "$out")
    [ -n "$OI" ] || break
    need=$(awk -v t="$I" -v m="$OI" 'BEGIN{ printf "%.2f", t - m }')
    room=$(awk -v p="$OTP" 'BEGIN{ printf "%.2f", -2.05 - p }')
    improve=$(awk -v n="$need" -v r="$room" 'BEGIN{ d = (n < r ? n : r); if (d < 0) d = 0; printf "%.2f", d }')
    stop=$(awk -v a="$improve" 'BEGIN{ print (a < 0.15) ? "1" : "0" }')
    [ "$stop" = "1" ] && break
    gain=$(awk -v g="$gain" -v a="$improve" 'BEGIN{ printf "%.2f", g + a }')
    encode "$gain" "$OUT"
    pass=$((pass + 1))
done

out=$(measure_i "$OUT")
OI=$(get input_i "$out"); OTP=$(get input_tp "$out"); OLRA=$(get input_lra "$out")
echo "master_audio: $OUT  (measured in ${II} LUFS / ${ITP} dBTP -> $OI LUFS / $OTP dBTP / ${OLRA} LU, $pass correction(s), gain ${gain} dB)"
