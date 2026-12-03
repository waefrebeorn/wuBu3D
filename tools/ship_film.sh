#!/bin/sh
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

# LOUDNESS IS NORMALISED HERE, ONCE, TO THE MEASURED DELIVERY TARGET. The lane ships -14.7 LUFS with a 1.5 LU range
# and a -2 dBFS true peak (docs/research/MASK_MEASURED.md); film4 shipped -16.9 / 5.1 / -3.3 and sounded 2.2 dB quiet
# with 3.4x the dynamic range of the genre, which on a phone speaker reads as "muffled" rather than "quiet". loudnorm
# with a linear-once pass sets all three at the master, so no later stage has to remember. WU_LOUDNORM=0 skips it for a
# control render.
AF="anull"
if [ "${WU_LOUDNORM:-1}" != "0" ]; then
    # ...and a true-peak limiter AFTER it, because loudnorm aims at -2.0 dBTP in float and the AAC encoder overshoots
    # that by ~0.2 dB, which is exactly how a mastered -2.0 file measures -1.8 in the container. The limiter is set at
    # -2.2 so the encoded file lands at or below -2.0, measured, not assumed.
    AF="loudnorm=I=-14.7:LRA=3.0:TP=-2.0:print_format=summary,alimiter=limit=-2.2dB:level=disabled"
fi
ffmpeg -v info -y -i "$Y4M" -i "$AUDIO" \
    -c:v libx264 -crf 20 -pix_fmt yuv420p -preset veryfast \
    -af "$AF" -c:a aac -b:a 128k -shortest -t "$(awk -v a="$A" -v b="$B" 'BEGIN{printf "%.3f", (b-a+1)/30}')" \
    "$OUT" 2>/tmp/ship_loudnorm.log || { echo "ship_film: ffmpeg failed"; exit 1; }
grep -E "^ *Input Integrated|^ *Output Integrated" /tmp/ship_loudnorm.log | sed 's/^ */ship_film loudnorm: /' || true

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
