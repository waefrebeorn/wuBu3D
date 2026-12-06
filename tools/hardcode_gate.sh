#!/bin/sh
# hardcode_gate: no file may gain (or silently lose) unnamed numeric literals.
#
# tools/hardcode_scan.c counts bare numbers whose meaning lives only in the author's head (see its header for
# the rule and exemptions). docs/hardcode.baseline records the count per file; this gate fails if any count
# CHANGES in either direction -- growth is new hardcoding, shrinkage means the baseline is stale and must be
# re-blessed deliberately in the same commit as the naming pass. Files absent from the baseline must scan at
# zero. Two files are locked at zero by explicit baseline entries (src/wu_film.c, src/www/wb_atmos.c).
set -u
cd "$(dirname "$0")/.." || exit 1
cur=$(mktemp)
./bin/hardcode_scan src/*.c src/*/*.c tools/*.c 2>/dev/null | sed -nE 's/^ *([0-9]+)  (.+)$/\2 \1/p' | sort > "$cur"
fail=0
# every baselined file must match exactly
while read -r path want; do
    case "$path" in '#'|'') continue;; esac
    got=$(awk -v p="$path" '$1==p {print $2}' "$cur")
    [ -z "$got" ] && got=0
    if [ "$got" != "$want" ]; then
        echo "  ERROR: $path: $got unnamed numbers, baseline says $want -- name them (or re-bless deliberately)"
        fail=1
    fi
done < docs/hardcode.baseline
# every unbaselined file must be at zero (it simply may not appear in the scan output)
while read -r path got; do
    [ -n "$path" ] || continue
    if ! grep -q "^$path " docs/hardcode.baseline; then
        echo "  ERROR: $path: $got unnamed numbers and no baseline entry -- name them or baseline the file"
        fail=1
    fi
done < "$cur"
rm -f "$cur"
if [ "$fail" -ne 0 ]; then echo "hardcode_gate: FAIL"; exit 1; fi
echo "hardcode_gate: PASS (counts match docs/hardcode.baseline)"
