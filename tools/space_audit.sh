#!/bin/sh
# space_audit — what the tree costs, and whether that is over budget.
#
# The tree was 209 MB against a 25 GB volume shared with everything else, and two thirds of it was output: 24 rendered
# mp4s inside the repo, QC screenshots, an attic of one-off scripts, and reference contact sheets stored as PNG. None of
# it was source. This prints the ten biggest directories, the file types that dominate, and fails when the tree crosses
# the budget, so "the repo got heavy again" is a build failure instead of something noticed months later.
#
# Renders belong in /opt/data/work/renders (outside the tree). Contact sheets are JPEG; PNG was 13 MB for five sheets.
BUDGET_MB=${BUDGET_MB:-120}
cd "$(dirname "$0")/.." || exit 1

total=$(du -sm . 2>/dev/null | cut -f1)
echo "tree: ${total} MB of ${BUDGET_MB} MB budget"
echo
echo "largest directories:"
du -sm */ 2>/dev/null | sort -rn | head -10 | awk '{printf "  %6s MB  %s\n", $1, $2}'
echo
echo "largest files:"
find . -type f -size +2M 2>/dev/null | xargs -r du -sm 2>/dev/null | sort -rn | head -8 |
    awk '{printf "  %6s MB  %s\n", $1, $2}'
echo
echo "by extension:"
find . -type f 2>/dev/null | sed -n 's/.*\.\([A-Za-z0-9]\{1,6\}\)$/\1/p' | sort | uniq -c | sort -rn | head -8 |
    awk '{printf "  %6d files  .%s\n", $1, $2}'

if [ "$total" -gt "$BUDGET_MB" ]; then
    echo
    echo "FAIL: tree is ${total} MB, budget ${BUDGET_MB} MB. Renders go to /opt/data/work/renders; screenshots and"
    echo "      contact sheets are regenerable and are not source."
    exit 1
fi
echo
echo "ok: ${total} MB"
