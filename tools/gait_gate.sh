#!/bin/sh
# gait_gate — a planted foot must stay planted, and the gate must be able to fail.
#
# The unit suite owns the rig (wu_tests_rig_33: every joint inside the body) and nothing in src/ can own the walk,
# because the walk lives in tools/. So the walk is gated by building it twice and measuring both:
#
#   IK  (the shipped build)      the ankle is placed and the knee solved
#   FK  (-DWU_GAIT_NO_IK)        the legs swing as angles with the knee locked — the cycle animation tutorials teach
#
# The IK build must move its planted foot less than a millimetre, keep it on the ground, reach every keyed target, and
# swing its arms against the same-side leg. The FK control must do the opposite by a wide margin (tens of centimetres),
# and the two must not produce the same pose. A gate that passes on the control has proven nothing.
set -e
IK=${1:-./gait_gate}
FK=${2:-./gait_gate_noik}
OUT=${TMPDIR:-/tmp}/gait_gate
mkdir -p "$OUT"

"$IK" > "$OUT/ik.txt" 2>&1
"$FK" > "$OUT/fk.txt" 2>&1

num() { sed -E "$2" "$1"; }
ik_line=$(grep 'planted foot drift' "$OUT/ik.txt")
fk_line=$(grep 'planted foot drift' "$OUT/fk.txt")
ik_cycle=$(grep 'frames over two cycles' "$OUT/ik.txt")
ik_arm=$(grep 'left hand travels' "$OUT/ik.txt")
ik_sil=$(grep 'silhouette' "$OUT/ik.txt")
ik_hash=$(grep 'pose hash' "$OUT/ik.txt" | sed -E 's/.*pose hash ([0-9a-f]+).*/\1/')
fk_hash=$(grep 'pose hash' "$OUT/fk.txt" | sed -E 's/.*pose hash ([0-9a-f]+).*/\1/')

dL=$(echo "$ik_line" | sed -E 's/.*samples: ([0-9.]+) mm L.*/\1/')
dR=$(echo "$ik_line" | sed -E 's/.*mm L, ([0-9.]+) mm R.*/\1/')
gL=$(echo "$ik_line" | sed -E 's/.*leaves the ground by ([0-9.]+) .*/\1/')
fL=$(echo "$fk_line" | sed -E 's/.*samples: ([0-9.]+) mm L.*/\1/')
fR=$(echo "$fk_line" | sed -E 's/.*mm L, ([0-9.]+) mm R.*/\1/')
off=$(echo "$ik_cycle" | sed -E 's/.*, ([0-9]+) off-reach frames/\1/')

echo "  ik: $ik_cycle"
echo "  ik: $ik_line"
echo "  ik: $ik_arm"
echo "  ik: $ik_sil"
echo "  fk: $fk_line"

fail=0
# 1. the planted foot does not move
awk "BEGIN{exit !($dL < 1.0 && $dR < 1.0)}" || { echo "  ERROR ik: the planted foot slides ($dL / $dR mm)"; fail=1; }
# 2. it stays on the ground
awk "BEGIN{exit !($gL < 1.0)}" || { echo "  ERROR ik: the planted foot leaves the ground by $gL mm"; fail=1; }
# 3. every keyed target was inside the leg's reach
[ "$off" = "0" ] || { echo "  ERROR ik: $off frames asked for a target the leg could not reach"; fail=1; }
# 4. the arm swings against its own leg, by a visible amount
echo "$ik_arm" | grep -q 'AGAINST' || { echo "  ERROR ik: the arm swings WITH the same-side foot"; fail=1; }
hand=$(echo "$ik_arm" | sed -E 's/.*travels ([0-9.]+) m.*/\1/')
awk "BEGIN{exit !($hand > 0.05)}" || { echo "  ERROR ik: the hand travels only $hand m"; fail=1; }
# 5. the control must be visibly worse, on the same clip and the same body
awk "BEGIN{exit !($fL > 20.0 && $fR > 20.0)}" || { echo "  ERROR control: the knee-locked build skates only $fL / $fR mm — the gate proves nothing"; fail=1; }
# 6. and the two must not draw the same pose
[ "$ik_hash" != "$fk_hash" ] || { echo "  ERROR: both builds hashed the same pose ($ik_hash)"; fail=1; }

if [ "$fail" -ne 0 ]; then
    echo "gait_gate: FAIL"
    exit 1
fi
echo "  poses differ: $ik_hash vs $fk_hash"
echo "gait_gate: PASS (planted foot $dL/$dR mm over the stance, knee-locked control skates $fL/$fR mm on the same clip)"
