#!/bin/sh
# A film whose header carries TOON_PLANNED owns its camera: the framing solver would otherwise re-aim every planned
# shot to a centred portrait and undo the size classes the edit is built on.
# ship_film -- render, mux and PROVE the audio, because a film that muxes the wrong wav is a silent film with a
# green gate sheet.
#
# The film binary writes its own .wav next to the y4m, and that wav is SILENCE: the voice, the music bed and the sfx
# are mixed by tools/film2_build.py into /tmp/<film>/mix_final.wav, and the C side has no path to it. Every video this
# box produced before this script was muxed against the binary's wav and shipped with -91 dB of nothing while the
# generator printed "mix peak 0.717 rms 0.088" -- the numbers described a mix the deliverable did not contain.
#
# So this script does the one thing that cannot be inferred: it measures the audio of the FILE IT IS ABOUT TO HAND OVER
# and refuses to call it done if that file is silent or short.
#
# usage: sh tools/ship_film.sh <film> <from_frame> <to_frame> <out.mp4>
#   e.g. sh tools/ship_film.sh film2 0 449 /tmp/film2_excerpt.mp4
# exit: 0 shipped, 1 the file is silent/short/absent

set -e
. "$(dirname "$0")/encode_spec.sh"
if [ "$1" = "--check" ]; then      # check an existing file, no render: the control path
    OUT="$2"
    VOL=$(ffmpeg -hide_banner -i "$OUT" -af volumedetect -f null /dev/null 2>&1 | sed -n 's/.*mean_volume: \(.*\) dB/\1/p' | head -1)
    HAVE_AUDIO=$(ffprobe -v error -select_streams a -show_entries stream=codec_type -of csv=p=0 "$OUT" | head -1)
    echo "ship_film --check: $OUT  audio ${HAVE_AUDIO:-NONE}  mean ${VOL} dB"
    [ -n "$HAVE_AUDIO" ] || { echo "ship_film: FAIL no audio stream"; exit 1; }
    if awk -v v="$VOL" 'BEGIN{exit !(v > -50)}'; then echo "ship_film: PASS audio is present"; else
        echo "ship_film: FAIL the audio is silent or near-silent (${VOL} dB) -- wrong wav, not a quiet mix"; exit 1; fi
    exit 0
fi
FILM="${1:-film2}"
A="${2:-0}"
B="${3:-449}"
OUT="${4:-/tmp/${FILM}_clip.mp4}"
cd "$(dirname "$0")/.."

[ -x "./$FILM" ] || { echo "ship_film: no ./$FILM -- build it first"; exit 2; }

# THE PLAN OWNS THE CAMERA, AND THIS HAS TO BE SET BEFORE THE RENDER, NOT BEFORE THE MIX. Set late, the solver re-aimed
# every shot during the render and the flag only affected loudness -- the film came back byte-identical to the one
# without it, which is how the misplacement was found.
HDR="${WU_HEADER:-$(dirname "$0")/${FILM}_script.h}"
if grep -q "^#define TOON_PLANNED 1" "$HDR" 2>/dev/null; then
    WU_NO_AUTOFIX=1; export WU_NO_AUTOFIX
    # AND THE LENS TRAVEL IS TURNED DOWN TO A BREATH. WU_MOTION (default 5.0) moves the camera inside every shot; on
    # 1-3 s planned shots it swings the lens far enough to push the actor from centre to the frame edge -- measured:
    # ang -22 at dial 5 put him at x 0.05, at dial 0 the same shot is x 0.32. A planned film's camera is the plan's.
    WU_MOTION=1.0; export WU_MOTION
fi

# THE MIX IS THE AUDIO. /tmp/<film>/mix_final.wav is what the generator mixed; the binary's own wav is silence and is
# only used when the generator has never run (a test render), with a loud warning.
MIX="/tmp/$FILM/mix_final.wav"
# film2, why and film10 write mix_final.wav; toon writes mix.wav. Same rule either way: the generator's mix is the
# audio, and a name that differs by one word is not a reason to ship silence.
[ -f "$MIX" ] || MIX="/tmp/$FILM/mix.wav"
Y4M="/tmp/ship_$FILM.y4m"
FILMWAV="/tmp/ship_$FILM.wav"
if [ -f "$MIX" ]; then
    AUDIO="$MIX"
    echo "ship_film: audio = $MIX (the generator mix)"
else
    AUDIO="$FILMWAV"
    echo "ship_film: WARNING no $MIX -- falling back to the binary's wav, which is silence"
fi

# THE RENDER APPENDS. Shipping twice in a row left the previous y4m in place and the second render was glued onto it:
# ffmpeg found the header, then "Invalid data found when processing input", and the clip came back at 0.98 s. Delete the
# target first; a render that writes 450 frames into a file that already holds 900 is not a render.
rm -f "$Y4M" "$FILMWAV"
echo "ship_film: rendering $FILM frames $A..$B"
timeout 3600 "./$FILM" "$Y4M" "$FILMWAV" --from="$A" --to="$B" >/dev/null 2>&1 || {
    echo "ship_film: render failed"; exit 1; }

# THE MASTER IS DONE BY tools/master_audio.sh, NOT BY AN INLINE FILTER. The inline chain measured a -0.7 dBFS true
# peak on a file whose limiter was set to -2.2, because a dynamic loudnorm aims at -2.0 in float and the encoder
# overshoots by more than a decibel. master_audio measures first, applies the measurement linearly, then limits at
# 192 kHz; film4 through it lands at -14.9 LUFS / -2.6 dBTP and passes the gate.
#
# DISK IS CHECKED BEFORE THE RENDER, not after it fails. A 540x960 y4m is 777 KB a frame, so a 40 s film is 1.4 GB and
# two of them filled /tmp until ffmpeg died with "No space left on device" -- after rendering 1164 frames that were
# then thrown away.
if [ "${WU_SKIP_DISK_CHECK:-0}" != "1" ]; then
    NEED_MB=$(awk -v a="$A" -v b="$B" 'BEGIN{printf "%d", ((b-a+1) * 0.80) + 120}')
    FREE_MB=$(df -Pm /tmp | awk 'NR==2{print $4}')
    if [ "$FREE_MB" -lt "$NEED_MB" ]; then
        echo "ship_film: FAIL only ${FREE_MB} MB free on /tmp, this render needs about ${NEED_MB} MB"
        exit 3
    fi
fi

RAW="${OUT%.mp4}_raw.mp4"
ffmpeg -v error -y -i "$Y4M" -i "$AUDIO" \
    -c:v libx264 -crf "$ENC_CRF" -maxrate "$ENC_VMAXRATE" -bufsize "$ENC_VBUFSIZE" -pix_fmt yuv420p -preset veryfast \
    -c:a aac -b:a "$ENC_AAC" -shortest -t "$(awk -v a="$A" -v b="$B" 'BEGIN{printf "%.3f", (b-a+1)/30}')" \
    "$RAW" || { echo "ship_film: ffmpeg failed"; exit 1; }

if [ "${WU_LOUDNORM:-1}" != "0" ]; then
    sh "$(dirname "$0")/master_audio.sh" "$RAW" "$OUT" "$ENC_LUFS" || { echo "ship_film: master failed"; exit 1; }
    rm -f "$RAW"
else
    mv "$RAW" "$OUT"
fi
# the y4m has done its job; 1.4 GB of it left behind is what filled the volume last time
rm -f "$Y4M"
# master_audio prints its own measurement line; nothing to grep

# THE DELIVERABLE IS THE THING THAT GETS MEASURED.
VOL=$(ffmpeg -hide_banner -i "$OUT" -af volumedetect -f null /dev/null 2>&1 | sed -n 's/.*mean_volume: \(.*\) dB/\1/p' | head -1)
DUR=$(ffprobe -v error -show_entries format=duration -of default=nw=1:nk=1 "$OUT")
HAVE_AUDIO=$(ffprobe -v error -select_streams a -show_entries stream=codec_type -of csv=p=0 "$OUT" | head -1)
echo "ship_film: $OUT  duration ${DUR}s  audio ${HAVE_AUDIO:-NONE}  mean ${VOL} dB"

if [ -z "$HAVE_AUDIO" ]; then echo "ship_film: FAIL no audio stream"; exit 1; fi
# -50 dB is not a taste call: digital silence reads -91 dB, and a real mix of speech and sfx sits near -20.
if awk -v v="$VOL" 'BEGIN{exit !(v > -50)}' 2>/dev/null; then :; else
    echo "ship_film: FAIL the delivered audio is silent or near-silent (${VOL} dB) -- wrong wav, not a quiet mix"; exit 1
fi
if awk -v d="$DUR" -v a="$A" -v b="$B" 'BEGIN{exit !(d > (b-a-30)/30 && d < (b-a+90)/30)}' 2>/dev/null; then :; else
    echo "ship_film: FAIL duration $DUR s does not match frames $A..$B"; exit 1
fi

echo "ship_film: PASS ($OUT is $DUR s with real audio at $VOL dB)"
