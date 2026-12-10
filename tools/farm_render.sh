#!/bin/sh
# farm_render.sh <out_y4m> <first> <last> <chunk_frames>
# Renders a twobit frame range as chunks and joins them. Chunk starts overlap
# by 2 frames: the toon pre-roll (item 62) makes a chunk bitwise-exact from
# its SECOND drawn frame on, so the first drawn frame of each later chunk is
# dropped and the overlap frames come from the previous chunk. (SSAA chunks
# are exact at every frame, item 68; the overlap costs nothing there.) Any
# chunk's wav is byte-identical to the full-run wav (item 67); chunk 0's wav
# is copied to <out_y4m>.wav. film_lua chunks need no overlap (item 63).
# Sequential here; the ranges are the work list for parallel machines.
# Joining is a byte splice, not ffmpeg: y4m frames are fixed-size after one
# header line, and this ffmpeg build has no y4m muxer.
set -eu
OUT=$1; FIRST=$2; LAST=$3; CHUNK=$4
OVERLAP=2
DIR=$(mktemp -d)
trap 'rm -rf "$DIR"' EXIT
F=$FIRST; N=0; PIECES=""
while [ "$F" -le "$LAST" ]; do
  L=$((F + CHUNK - 1)); [ "$L" -gt "$LAST" ] && L=$LAST
  ./twobit "$DIR/raw_$F.y4m" "$DIR/chunk_$F.wav" --from=$F --to=$L > "$DIR/log_$F.txt" 2>&1
  if [ "$N" -eq 0 ]; then cp "$DIR/chunk_$F.wav" "$OUT.wav"; fi
  PIECES="$PIECES $DIR/raw_$F.y4m"
  echo "chunk $F..$L done"
  [ "$L" -ge "$LAST" ] && break
  F=$((L - OVERLAP + 1)); N=$((N + 1))
done
python3 - "$OUT" "$OVERLAP" $PIECES <<'PYEOF'
import sys
out, overlap, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
def parse_header(data):
    nl = data.index(b"\n") + 1
    hdr = data[:nl].decode()
    parts = hdr.split()
    w = int([p[1:] for p in parts if p.startswith("W")][0])
    h = int([p[1:] for p in parts if p.startswith("H")][0])
    c = [p[1:] for p in parts if p.startswith("C")][0]
    fs = w * h * 3 if c.startswith("444") else w * h * 3 // 2
    return data[:nl], fs
with open(out, "wb") as o:
    for i, path in enumerate(files):
        data = open(path, "rb").read()
        hdr, fs = parse_header(data)
        if i == 0: o.write(hdr)
        body = data[len(hdr):]
        stride = fs + len(b"FRAME\n")
        assert len(body) % stride == 0, f"{path}: torn frame"
        skip = 0 if i == 0 else overlap
        for k in range(skip * stride, len(body), stride):
            o.write(body[k:k + stride])
PYEOF
echo "wrote $OUT (frames $FIRST..$LAST) and $OUT.wav"
