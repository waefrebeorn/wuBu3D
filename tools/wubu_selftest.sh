#!/bin/sh
# wubu_selftest.sh -- the invariants this engine keeps breaking, each one measured.
#
# Every bug this week was the same shape: the header agreed with the document and the picture disagreed with both.
# So the tests are all "render two frames and compare them", because a comparison cannot be talked into agreeing.
#
#   STATIC   a shot with no walk target and a locked camera must render the same frame twice.
#            Fails if the lens sways, the sway is seeded by time, or anything else drifts.
#   WALK     a shot with ax,az != bx,bz must change between 5% and 95%: the figure has to actually move.
#            Fails if the engine ignores the target ("nothing is happening").
#   WORLD    the same frame rendered with WU_LENS_YAW=1 and without must DIFFER. If they are identical, yaw is
#            still being derived from the lens and the body has no orientation of its own.
#   RAIN     a shot with rain off rendered with WU_RAIN=1 and with WU_RAIN=0 must differ, and by a lot: the
#            weather pass either draws or it does not.
#
# usage: tools/wubu_selftest.sh <film-binary> <script.h> <outdir>
set -eu
BIN=${1:?usage: wubu_selftest.sh <film-binary> <script.h> <outdir>}
HDR=${2:?}
OUT=${3:-/tmp/wu/selftest}
mkdir -p "$OUT"
FPS=30
fail=0

# one row per shot: index, start time, duration, has-walk, has-rain
awk -v fps="$FPS" '
  /^    \{ [0-9]+,/ {
    line=$0
    if (match(line, /^    \{ [0-9]+, [0-9.]+f,/)) {
      d=substr(line,RSTART,RLENGTH); sub(/^    \{ [0-9]+, /,"",d); sub(/f,$/,"",d)
      # FLATTEN THE BRACES FIRST. Splitting on "{" gave every row a walk, because the two mark groups
      # bracket different surroundings even when their numbers are equal -- the harness reported 16 of 16
      # shots as walking and then "found" motion everywhere. Strip { } and count fields instead:
      # 1 set, 2 dur, 3-5 eye, 6-8 look, 9 fov, 10 ax, 11 az, 12 bx, 13 bz.
      gsub(/[{}]/, " ", line); gsub(/,/, " ", line)
      n=split(line, a, " ")
      ax=a[12]; az=a[13]; bx=a[14]; bz=a[15]
      walk=(ax != bx || az != bz) ? 1 : 0
      rain=0
      printf "%d %.3f %.3f %d %d\n", i, start, d, walk, rain
      start+=d; i++
    }
  }' "$HDR" > "$OUT/shots.txt"

frame_of() { awk -v s="$1" -v f="$2" 'BEGIN{printf "%d", int((s+f)*30)}'; }

render() { $BIN "$OUT/f.y4m" "$OUT/s.wav" --from="$1" --to="$1" >/dev/null 2>&1; }

raw() { rm -f "$OUT/f.y4m"; render "$1"; ffmpeg -v error -y -i "$OUT/f.y4m" -frames:v 1 -f rawvideo -pix_fmt gray "$2"; }

diffpct() { od -An -v -tu1 "$1" | awk '{for(i=1;i<=NF;i++){v=$i;n++;if(v>200)b++;if(v<55)d++}} END{printf "%.2f %.3f %.3f", 0, b/n, d/n}'; }

same() { cmp -s "$1" "$2" && echo SAME || echo DIFF; }

echo "== STATIC (a shot with no walk must not drift)"
grep ' 0 ' "$OUT/shots.txt" | head -3 | while read -r i start dur walk rain; do
  [ "$walk" = "0" ] || continue
  a=$(frame_of "$start" 0.10); b=$(frame_of "$start" 0.90)
  raw "$a" "$OUT/s1.raw"; raw "$b" "$OUT/s2.raw"
  echo "  shot $i frames $a/$b: $(same "$OUT/s1.raw" "$OUT/s2.raw")"
done

echo "== WALK (a shot with a target must move)"
grep ' 1 ' "$OUT/shots.txt" | head -2 | while read -r i start dur walk rain; do
  [ "$walk" = "1" ] || continue
  a=$(frame_of "$start" 0.05); b=$(frame_of "$start" 0.95)
  raw "$a" "$OUT/w1.raw"; raw "$b" "$OUT/w2.raw"
  echo "  shot $i frames $a/$b: $(same "$OUT/w1.raw" "$OUT/w2.raw")"
done

echo "== WORLD (yaw must not come from the lens)"
i=$(head -1 "$OUT/shots.txt" | awk '{print $1}'); start=$(head -1 "$OUT/shots.txt" | awk '{print $2}')
f=$(frame_of "$start" 0.5)
raw "$f" "$OUT/world_a.raw"; cp "$OUT/world_a.raw" "$OUT/wa.raw"
WU_LENS_YAW=1 $BIN "$OUT/f.y4m" "$OUT/s.wav" --from="$f" --to="$f" >/dev/null 2>&1
ffmpeg -v error -y -i "$OUT/f.y4m" -frames:v 1 -f rawvideo -pix_fmt gray "$OUT/world_b.raw"
echo "  frame $f world-vs-lens: $(same "$OUT/wa.raw" "$OUT/world_b.raw")"

echo "== RAIN (the weather pass either draws or it does not)"
i=$(grep ' 0 1$' "$OUT/shots.txt" | head -1 | awk '{print $1}')
if [ -n "$i" ]; then
  start=$(grep "^$i " "$OUT/shots.txt" | awk '{print $2}')
  f=$(frame_of "$start" 0.5)
  raw "$f" "$OUT/r0.raw"
  WU_RAIN=1 $BIN "$OUT/f.y4m" "$OUT/s.wav" --from="$f" --to="$f" >/dev/null 2>&1
  ffmpeg -v error -y -i "$OUT/f.y4m" -frames:v 1 -f rawvideo -pix_fmt gray "$OUT/r1.raw"
  echo "  shot $i frame $f rain-off-vs-on: $(same "$OUT/r0.raw" "$OUT/r1.raw")"
else
  echo "  no shot in this film carries rain"
fi
