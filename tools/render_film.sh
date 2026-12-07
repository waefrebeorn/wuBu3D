#!/bin/sh
# render_film.sh FILM [--video existing.mp4] [--dur seconds] [--no-bed]
#
# ONE COMMAND THAT PRODUCES A FINISHED FILM, SOUND INCLUDED.
#
# Every master in renders/ before this script was silent: nothing in the pipeline ever called the bed generator, and the
# cue track the film writes is for a voice that none of the six documents has. tools/bed_synth.c is the researched
# six-layer bed and docs/research/BED_MUSIC.md is its rationale; it was simply never wired to a render. This script is
# the wiring:
#
#   build -> render y4m + cue wav -> synthesise the bed at the film's own length -> mix -> loudnorm -> mp4
#
# The bed is ducked (arg 3 = 1) so that a real voice track, when a document gains one, sits on top of it without the
# levels being redone. Loudness target is the one the shipped masters used: I=-14.8, TP=-2.1, LRA=11.
#
#   ./render_film.sh themark                 render from the document, ~25 min at 720x1280
#   ./render_film.sh themark --video x.mp4   remux an existing video with the bed (no re-render)
#   ./render_film.sh themark --no-bed        video only, for a frame check
set -e
. "$(dirname "$0")/encode_spec.sh"

FILM="$1"
[ -n "$FILM" ] || { echo "usage: render_film.sh FILM [--video f.mp4] [--dur s] [--no-bed]" >&2; exit 2; }
shift

VIDEO=""; DUR=""; BED=1
while [ $# -gt 0 ]; do
    case "$1" in
        --video) VIDEO="$2"; shift 2 ;;
        --dur)   DUR="$2"; shift 2 ;;
        --no-bed) BED=0; shift ;;
        *) echo "render_film.sh: unknown option $1" >&2; exit 2 ;;
    esac
done

W=720; H=1280; FPS=30
OUT_DIR=/opt/data/work/renders
TMP=/tmp/wu
mkdir -p "$OUT_DIR" "$TMP"

if [ -z "$VIDEO" ]; then
    echo "== build"
    make filmgen FILM="$FILM" >/dev/null
    echo "== render"
    ./"$FILM" "$TMP/${FILM}_r.y4m" "$TMP/${FILM}_cue.wav"
    VIDEO="$TMP/${FILM}_r.mp4"
    ffmpeg -v error -y -i "$TMP/${FILM}_r.y4m" -c:v libx264 -preset veryfast -crf "$ENC_CRF" -maxrate "$ENC_VMAXRATE" -bufsize "$ENC_VBUFSIZE" -pix_fmt yuv420p "$VIDEO"
    rm -f "$TMP/${FILM}_r.y4m"
fi

# the film's own length, unless told
if [ -z "$DUR" ]; then
    DUR=$(ffprobe -v error -show_entries format=duration -of default=nw=1:nk=1 "$VIDEO")
    echo "== duration ${DUR}s (measured from the video)"
fi

if [ "$BED" = "0" ]; then
    echo "== no bed: writing video-only master"
    cp "$VIDEO" "$OUT_DIR/${FILM}_master.mp4"
    echo "MASTER_OK $OUT_DIR/${FILM}_master.mp4"
    exit 0
fi

echo "== bed: six layers, ${DUR}s, ducked"
make -s bin/bed_synth >/dev/null 2>&1 || cc -O2 -std=c11 -o bin/bed_synth tools/bed_synth.c -lm
./bin/bed_synth "$TMP/${FILM}_bed.wav" "$DUR" 1

echo "== mix + measured master (loudnorm ${ENC_LUFS} LUFS via master_audio.sh, the one delivery chain)"
ffmpeg -v error -y -i "$VIDEO" -i "$TMP/${FILM}_bed.wav" \
    -map 0:v:0 -map 1:a:0 -c:v copy -c:a aac -b:a "$ENC_AAC" -movflags +faststart -shortest \
    "$TMP/${FILM}_pre.mp4"
sh "$(dirname "$0")/master_audio.sh" "$TMP/${FILM}_pre.mp4" "$OUT_DIR/${FILM}_master.mp4" "$ENC_LUFS"

LUFS=$(ffmpeg -hide_banner -nostats -i "$OUT_DIR/${FILM}_master.mp4" -af ebur128=framelog=quiet -f null - 2>&1 |
       awk '/^ *I:/ { print $(NF-1), $NF; exit }')
echo "== done: $OUT_DIR/${FILM}_master.mp4  integrated ${LUFS}"
echo "MASTER_OK $OUT_DIR/${FILM}_master.mp4"
