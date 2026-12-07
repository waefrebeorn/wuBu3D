#!/bin/sh
# master_audio — measure, apply linearly, limit at 4x oversampling, then CORRECT THE RESIDUAL.
#
# THE LIMITER CEILING IS THE TARGET CEILING. It was 0.741 (-2.6 dBFS) while the loudness target asked for -2.0 dBTP, so
# half a decibel of the gain the correction asked for was eaten by a limiter set stricter than the goal: three passes,
# each asking for +0.5 dB, landed at -15.23 LUFS instead of -14.7 and reported "3 corrections". limit=0.780 is -2.16 dBFS
# -- 0.194 dB under the -2.0 ceiling, which is the headroom AAC adds back when it encodes (at 0.794 the delivered file
# measured -1.91 dBTP, i.e. 0.09 dB over the lane ceiling).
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
      -af "loudnorm=I=$I:LRA=3.0:TP=-2.0:measured_I=$II:measured_TP=$ITP:measured_LRA=$ILRA:measured_thresh=$ITH:offset=$OFF:linear=true,volume=$1dB,aresample=192000,alimiter=limit=0.780:level=disabled,aresample=48000" \
      -c:a aac -b:a 256k   # encode_spec.sh ENC_AAC (single delivery spec) -ar 48000 -movflags +faststart "$2"
}

gain=0
pass=0
encode 0 "$OUT"
while [ $pass -lt 3 ]; do
    out=$(measure_i "$OUT")
    OI=$(get input_i "$out"); OTP=$(get input_tp "$out")
    [ -n "$OI" ] || break
    need=$(awk -v t="$I" -v m="$OI" 'BEGIN{ printf "%.2f", t - m }')
    # THE PEAK CEILING IS THE LIMITER'S JOB, NOT THE GAIN LOOP'S. This loop used to stop adding gain as soon as the true
    # peak reached -2.0, on the theory that the peaks had no room left -- so on a sparse voice-only film it gave up 1.1 dB
    # short (delivered -15.8 LUFS against a -14.7 target) and still printed PASS. The limiter holds the ceiling at 0.780
    # however much gain is pushed into it, so the loop now keeps correcting toward the loudness target and the ceiling is
    # enforced after the fact, by measuring the encoded result.
    improve=$(awk -v n="$need" 'BEGIN{ d = n; if (d > 1.50) d = 1.50; if (d < 0) d = 0; printf "%.2f", d }')
    stop=$(awk -v a="$improve" 'BEGIN{ print (a < 0.15) ? "1" : "0" }')
    [ "$stop" = "1" ] && break
    gain=$(awk -v g="$gain" -v a="$improve" 'BEGIN{ printf "%.2f", g + a }')
    encode "$gain" "$OUT"
    pass=$((pass + 1))
done

out=$(measure_i "$OUT")
OI=$(get input_i "$out"); OTP=$(get input_tp "$out"); OLRA=$(get input_lra "$out")
# the ceiling is enforced here: AAC adds about 0.1-0.2 dBTP back, so anything above -2.0 pulls the gain back and re-encodes
over=$(awk -v p="$OTP" 'BEGIN{ printf "%.2f", (p > -2.00) ? (p + 2.00) : 0 }')
if [ "$(awk -v o="$over" 'BEGIN{ print (o > 0.01) ? 1 : 0 }')" = "1" ]; then
    gain=$(awk -v g="$gain" -v o="$over" 'BEGIN{ g = g - o - 0.05; if (g < 0) g = 0; printf "%.2f", g }')
    encode "$gain" "$OUT"
    out=$(measure_i "$OUT"); OI=$(get input_i "$out"); OTP=$(get input_tp "$out"); OLRA=$(get input_lra "$out")
fi
echo "master_audio: $OUT  (measured in ${II} LUFS / ${ITP} dBTP -> $OI LUFS / $OTP dBTP / ${OLRA} LU, $pass correction(s), gain ${gain} dB)"
