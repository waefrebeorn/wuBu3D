#!/bin/sh
# insert_gate.sh -- measure every CUTAWAY in a finished film instead of trusting its numbers.
#
# Why this exists: three separate films shipped cutaways that pointed at nothing (a chalk mark buried in bark, a
# sign board behind the boy, a signal lens photographed from 0.9 m as a dark blob). Each time the header agreed with
# the document and the frame disagreed with both, because an insert has no subject in frame BY CONSTRUCTION, so no
# guard and no plancheck rule can tell a good cutaway from a black rectangle. Only the picture can.
#
# For every shot whose kind is "insert", sample the frame at 55% of the shot and report:
#   YAVG  mean luma (0-255)      -- a blob is dark: the lens at 0.9 m measured 12
#   YHIGH fraction of very bright pixels -- a white wall with nothing on it reads the same as a lit sign
#   YDARK fraction of near-black pixels -- >0.55 means most of the frame is shadow: nothing is legible there
# WHAT THESE NUMBERS CANNOT DO: they do not separate a legible cutaway from an empty one. Measured on THE GREEN,
# a frame I had already read and rejected as a dark blob scored EDGE 0.0024, and the corrected frame of two signal
# posts with the red lens lit scored 0.0024 as well -- both are smooth CG surfaces on a flat sky, and no single
# statistic over the pixels tells them apart. Histogram concentration was tried too and did not separate them
# (0.61 for the blob, 0.66 for the good frame). So this tool reports, it does not judge: every cutaway in the film
# gets a line, you look at the frames it points at, and the verdict is yours. A gate that pretends to decide this
# is worse than no gate, because it will pass a black rectangle with a bright corner in it.
#
# usage: tools/insert_gate.sh <script.h> <master.mp4> [film fps, default 30]
set -eu
HDR=${1:?usage: insert_gate.sh <script.h> <master.mp4> [fps]}
MP4=${2:?}
FPS=${3:-30}

TMP=${TMPDIR:-/tmp}/insert_gate
mkdir -p "$TMP"

# The shot table: one row per shot, "{ set, dur, eye, look, fov, ..., kind, ... }". Durations are what the film
# actually plays, so cumulative seconds are the timeline; no frame-number arithmetic and no second opinion.
awk -v fps="$FPS" '
  /^    \{ [0-9]+,/ {
    line = $0
    if (match(line, /^    \{ [0-9]+, [0-9.]+f,/)) {
      dur = substr(line, RSTART, RLENGTH); sub(/^    \{ [0-9]+, /, "", dur); sub(/f,$/, "", dur)
      # THE HEADER HAS NO "insert" STRING. filmc marks a cutaway by writing want = -1.0f, which is the same flag
      # toon_insert.h reads; plancheck reports those rows as INSERT. Detect the number, not a word that is not there.
      kind = (line ~ /-1\.000f/) ? "insert" : "other"
      printf "%d %.3f %s\n", n, start + 0.55 * dur, kind
      start += dur
      n++
    }
  }' "$HDR" > "$TMP/shots.txt"

printf '%-6s %-7s %-6s %-6s %-6s %-7s\n' shot at YAVG YDARK YHIGH EDGE
nshot=0
while read -r n t kind; do
  [ "$kind" = "insert" ] || continue
  nshot=$((nshot + 1))
  ffmpeg -v error -ss "$t" -i "$MP4" -frames:v 1 -f rawvideo -pix_fmt gray "$TMP/f.raw" -y 2>/dev/null
  # one pass over the pixels in awk: mean, dark fraction, bright fraction. No image library, no python.
  # EDGE FRACTION is the measure that separates a blob from a subject: a lens photographed from 0.9 m is a dark
  # field with no edges anywhere in it, while the same lens at 3 m has a lit disc, a rim and a housing. Mean luma
  # alone cannot tell them apart in a night film, where everything sits near 55.
  read -r yavg ydark yhigh ef <<EOF
$(od -An -v -tu1 "$TMP/f.raw" | awk '{for(i=2;i<=NF;i++){v=$i;w=$(i-1);s+=v;n++;if(v<24)d++;if(v>235)b++;dv=v-w;if(dv<0)dv=-dv;if(dv>24)e++}} END{if(n)printf "%.0f %.2f %.2f %.4f", s/n, d/n, b/n, e/n; else print "0 0 0 0"}')
EOF
  [ -n "${yavg:-}" ] || continue
  awk -v a="$yavg" -v d="$ydark" -v e="$ef" 'BEGIN{ if (a < 30 || d > 0.55 || e < 0.004) print "  <- look at this one" }'
  printf '%-6s %-7.2f %-6s %-6s %-6s %-6s\n' "$n" "$t" "$yavg" "$ydark" "$yhigh" "$ef"
done < "$TMP/shots.txt"

echo "insert_gate: $nshot cutaway(s) listed -- look at the frames before calling them good"
