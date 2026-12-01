#!/bin/sh
# npc_near_gate -- a crowd figure must not stand inside the lens.
#
# The crowd marks are fixed street coordinates and the camera goes wherever the framing puts it. When a wide backs
# up through the crowd, the lens ends up 0.4 m from a citizen's shoulder: half the frame is a teal wall, the head is
# off the top edge, and whatever the shot is about is behind it. Measured on film2 shot 1 of the 23-shot edit.
#
# film_street_crowd.c refuses to draw a citizen within 2.20 m of the eye (WU_NPC_NEAR_OFF reinstates the defect,
# WU_NPC_NEAR_D moves the radius so this gate can see the mechanism work without waiting for an edit to back a camera
# into the crowd again -- on the current 29-shot edit NOTHING is within 2.20 m, which is the point, and a gate that
# only ever printed 0 would not tell a working guard from a deleted one).
#
# Three checks, and the third is the one that makes the other two mean something:
#   1. radius 2.20 (the real one)  -> 0 culled: no citizen is inside the lens on this edit
#   2. radius 40.0 (everything)    -> >0 culled: the guard the film runs is the guard that culls
#   3. radius 40.0 + WU_NPC_NEAR_OFF -> 0 culled: the control, with the defect put back, does not cull
#
# usage: sh tools/npc_near_gate.sh [film] [frame]
# exit:  0 pass, 1 fail

set -e
FILM="${1:-film2}"
FRAME="${2:-119}"
cd "$(dirname "$0")/.."
[ -x "./$FILM" ] || { echo "npc_near_gate: no ./$FILM -- build it first"; exit 2; }

culled() {   # $1 = radius, $2 = extra env
    env $2 WU_NPCDBG=1 WU_NPC_NEAR_D="$1" timeout 300 "./$FILM" /tmp/npcgate.y4m /tmp/npcgate.wav \
        --frames="$FRAME" 2>&1 >/dev/null | grep -c 'npc culled' || true
}

real=$(culled 2.20 "")
wide=$(culled 40.0 "")
ctrl=$(culled 40.0 "WU_NPC_NEAR_OFF=1")

echo "npc_near_gate: $FILM frame $FRAME"
echo "  radius 2.20 (real):        $real culled"
echo "  radius 40.0 (mechanism):   $wide culled"
echo "  radius 40.0 + NEAR_OFF:    $ctrl culled (control)"

bad=0
[ "$real" -eq 0 ] || { echo "  FAIL $real citizen(s) within 2.20 m of the lens"; bad=1; }
[ "$wide" -gt 0 ] || { echo "  FAIL the guard culls nothing even at 40 m -- it is not on the draw path"; bad=1; }
[ "$ctrl" -eq 0 ] || { echo "  FAIL the control culled $ctrl with the guard switched off"; bad=1; }

if [ $bad -eq 0 ]; then
    echo "npc_near_gate: PASS (no citizen inside the lens; the guard that says so culls when it is asked to, and the control does not)"
else
    echo "npc_near_gate: FAIL"
fi
exit $bad
