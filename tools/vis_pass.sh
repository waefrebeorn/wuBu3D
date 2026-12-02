#!/bin/sh
# vis_pass: ONE render of a film's plan, shared by every gate that asks what the frames show.
#
# THE DEFECT (item 46). vis_gate and subject_gate render the SAME frames of the SAME binaries with the SAME command --
# `WU_VIS=1 ./film --frames=<the cut plan>` -- and then parse stderr differently. Each is a full fleet render of every
# shot, so the pair costs two of everything, and `make check` spends about thirty of its thirty-five minutes there. The
# second render cannot tell you anything the first did not: the film is a function of the binary.
#
# WHAT THIS DOES. Renders the frames once, keeps the stderr in a cache keyed by the CONTENT of the binary, the frame
# list, and every WU_* switch in the environment (each of those changes what the render prints), and hands the same
# lines to whichever gate asks next. Nothing about the measurement changes: same process, same `--frames=`, same lines
# on the same pipes. The gates keep their own parsers, which is where their judgement lives.
#
# WHY THE KEY IS THE BINARY'S HASH AND NOT ITS MTIME. A stale cache that answers PASS for a film nobody rendered is a
# gate that lies, so a hit must be impossible to get wrong: rebuild with one changed line and the hash changes and the
# pass is rendered again. The frame list is hashed too, because `vis_gate 1` and `vis_gate 3` measure different frames.
#
# A HIT IS STILL CHECKED. The entry must carry the header this script writes (binary, hash, frame count) and must hold
# exactly one `vis ` line per requested frame; anything else is treated as a miss and rendered over. A truncated file
# left by a killed render is not evidence. Entries are written to a temp file and renamed, so a reader never sees half
# a pass.
#
# WU_VIS_CACHE=off forces a render (that is how this item measures itself with and without the cache).
#
# usage: sh tools/vis_pass.sh <bin> <frames-comma-list> <out>
#   prints one line: "vis_pass: <bin> <n> frames <fresh render|N s>|(cache hit), sha <hash>"
set -u
BIN=${1:?usage: vis_pass.sh <bin> <frames> <out>}
FRAMES=${2:?usage: vis_pass.sh <bin> <frames> <out>}
OUT=${3:?usage: vis_pass.sh <bin> <frames> <out>}
[ -x "./$BIN" ] || { echo "vis_pass: $BIN is not built" >&2; exit 2; }

nframes=$(printf '%s' "$FRAMES" | tr ',' '\n' | grep -c '[0-9]')
[ "$nframes" -gt 0 ] || { echo "vis_pass: empty frame list" >&2; exit 2; }

CACHE=${WU_VIS_CACHE:-/tmp/wub3d_vis_cache}
[ -n "$CACHE" ] || CACHE=/tmp/wub3d_vis_cache
dkey=$(sha256sum "./$BIN" | cut -c1-16)
fkey=$(printf '%s' "$FRAMES" | sha256sum | cut -c1-16)
# every WU_* switch in the environment can change what the render prints: WU_RF_BODYA is a different solver, WU_VIS_GRID
# a different sampler, WU_NO_AUTOFIX no solver at all. Hash them rather than listing them, so a switch added later
# cannot silently share an entry.
ekey=$(env | grep '^WU_' | grep -Ev '^WU_VIS_(CACHE|FILMS)=' | sort | sha256sum | cut -c1-12)
ENTRY="$CACHE/$(basename "$BIN").$dkey.$fkey.$ekey.vis"
HDR="vis_pass $BIN sha=$dkey frames=$nframes key=$fkey"

if [ "$CACHE" != off ] && [ -s "$ENTRY" ]; then
    have=$(grep -c '^vis ' "$ENTRY")
    if [ "$(head -1 "$ENTRY")" = "$HDR" ] && [ "$have" -eq "$nframes" ]; then
        # the entry carries a header; strip it so a hit's file is byte-identical to a fresh render's stderr
        tail -n +2 "$ENTRY" > "$OUT"
        echo "vis_pass: $BIN $nframes frames (cache hit), sha $dkey"
        exit 0
    fi
    echo "vis_pass: $BIN cache entry rejected (header '$HDR' vs '$(head -1 "$ENTRY")', $have of $nframes vis lines) -- rendering" >&2
fi

mkdir -p "$CACHE"
# The render writes a real y4m (1.5 MB per frame at 540x960) and a wav; at 123 frames that is ~190 MB per pass and
# TMPDIR on this box points at the slow volume, so the raw output goes to /tmp and only the text is kept.
TMP=$(mktemp /tmp/vispass.XXXXXX) || exit 2
trap 'rm -f "$TMP" "$TMP.body" "$TMP.full" "$TMP.y4m" "$TMP.wav"' EXIT
s=$(date +%s)
WU_VIS=1 ./"$BIN" "$TMP.y4m" "$TMP.wav" --frames="$FRAMES" >/dev/null 2>"$TMP.body"
rc=$?
e=$(date +%s)
have=$(grep -c '^vis ' "$TMP.body")
if [ "$rc" -ne 0 ] || [ "$have" -ne "$nframes" ]; then
    echo "vis_pass: $BIN rendered $have of $nframes frames (exit $rc) -- a plan that did not all render is not a measurement" >&2
    cp "$TMP.body" "$OUT" 2>/dev/null
    exit 1
fi
{ echo "$HDR"; cat "$TMP.body"; } > "$TMP.full"
[ "$CACHE" = off ] || mv "$TMP.full" "$ENTRY"
cp "$TMP.body" "$OUT"
echo "vis_pass: $BIN $nframes frames fresh render $((e-s)) s, sha $dkey"
exit 0
