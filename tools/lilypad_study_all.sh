#!/bin/sh
# Study every registered lilypad link, one at a time, logging what each one was.
#
# The point is coverage, not elegance: ref_intake.py only produces a row when a post has a video, so the log records
# NO MEDIA separately rather than letting those links silently vanish from the count. Resumable — links already
# present in the log are skipped.
#
#   sh tools/lilypad_study_all.sh [limit]
set -u
LIM="${1:-999}"
TSV=docs/LILYPAD_COVERAGE.tsv
LOG=docs/LILYPAD_STUDY_LOG.tsv
[ -f "$LOG" ] || printf 'post_id\tresult\tdetail\n' > "$LOG"
n=0
tail -n +2 "$TSV" | while IFS='	' read -r pid studied pad url; do
    [ -n "${url:-}" ] || continue
    case "$url" in
        */status/*) : ;;
        *) if ! grep -q "^$pid	" "$LOG" 2>/dev/null; then printf '%s\tprofile\thandle link, not a post\n' "$pid" >> "$LOG"; fi
           continue ;;
    esac
    if grep -q "^$pid	" "$LOG" 2>/dev/null; then continue; fi
    out=$(PYTHONPATH=/opt/data/shitpost-box/pylibs timeout 150 python3 tools/ref_intake.py "$url" 2>&1 | tail -2)
    case "$out" in
        *"cuts"*) printf '%s\tmedia\t%s\n' "$pid" "$(printf '%s' "$out" | head -1 | cut -c1-160)" >> "$LOG" ;;
        *)        printf '%s\tno_media\t%s\n' "$pid" "$(printf '%s' "$out" | head -1 | cut -c1-120)" >> "$LOG" ;;
    esac
    n=$((n + 1))
    [ "$n" -ge "$LIM" ] && break
done
echo "log now: $(grep -c . "$LOG") lines"
