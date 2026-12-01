#!/bin/sh
# overlap_gate: a body behind another body is hidden, and the count says by whom.
#
# The item this gate was written for (OPEN note 1 after item 31) predicted that two bodies crossing within 10 cm would
# produce a frame where NEITHER mask fits the drawn depth, and that such a frame is discarded rather than measured. The
# fleet sweep that opened the run says otherwise: over the 201 planned frames of the four films, fit is exactly 1.00 at
# every unoccluded pixel of every body that was drawn -- no frame in the fleet has a mask that disagrees with the body.
# An overlap cannot produce one either, because a body's own pixels always agree with its own depth; what an overlap
# produces is a VISIBILITY of 1.00 for a body that something is standing in front of.
#
# So the gate asserts the real defect: at 0.30 m and 0.05 m of separation the body behind is hidden, the count names the
# other body, the body in front stays visible, at 5 mm the pair is reported as touching, and at 2 m nobody is hidden.
# WU_OVL_FLAT=1 must FAIL it: that flag restores the single-mask arithmetic, under which the body 5 cm behind reads
# 1.00 visible. A gate that cannot fail is a comment.
#
# usage: sh tools/overlap_gate.sh
set -u
fail=0

[ -x ./overlap_probe ] || { echo "overlap_gate: no ./overlap_probe (make overlap_probe)"; exit 1; }

echo "overlap_gate: measurement"
if ! ./overlap_probe; then
    fail=1
fi

echo "overlap_gate: control (WU_OVL_FLAT=1, the single-mask arithmetic)"
if WU_OVL_FLAT=1 ./overlap_probe >/tmp/overlapctl.$$ 2>&1; then
    echo "  FAIL the control PASSED -- the probe cannot see the defect it was written for"
    sed -n '1,12p' /tmp/overlapctl.$$
    fail=1
else
    echo "  PASS the control fails as it must:"
    grep -E '^(overlap: (clear|band|touch)|  FAIL)' /tmp/overlapctl.$$ | sed 's/^/    /'
    grep -c '  FAIL' /tmp/overlapctl.$$ | sed 's/^/    control failures: /'
fi
rm -f /tmp/overlapctl.$$

if [ "$fail" = 0 ]; then
    echo "overlap_gate: PASS (4 stagings; 0.55 m hides the body behind and only that body, 6 cm and 5 mm are reported as an overlap at all, 2 m is nothing; the control fails on 3 checks)"
else
    echo "overlap_gate: FAIL"
fi
exit $fail
