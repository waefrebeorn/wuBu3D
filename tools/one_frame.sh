#!/bin/sh
# one_frame.sh — render ONE frame of the current build and leave a PNG to look at.
#
# The workflow rule this exists for: a film render is not an improvement, it is half an hour of disk and CPU that
# changes nothing you can point at. One frame, one look, one fix. The .y4m is written under the scratch dir and deleted
# in the same command, so a loop that runs this two hundred times leaves nothing behind.
#
# usage: ./tools/one_frame.sh <frame> [out-png]
set -e
F=${1:-400}
OUT=${2:-/opt/data/cache/scratch/look_$F.png}
TMP=/opt/data/cache/scratch/.one_$F.y4m
cd "$(dirname "$0")/.."
./film2 "$TMP" /dev/null --from="$F" --to="$F" >/dev/null 2>&1
ffmpeg -v error -y -i "$TMP" -frames:v 1 "$OUT"
rm -f "$TMP"
echo "$OUT"
