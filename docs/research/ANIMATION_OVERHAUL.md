# ANIMATION_OVERHAUL — why the movement looked simplistic, and the researched replacement

Recorded 2026-12-07 at the user's order ("many of the animations are completely simplistic and
don't actually do things right — overhaul the animation system entirely and deep research online").

## Audit: measured root causes (before any overhaul code)

1. **Limb joints were never found.** `toon_actor.c:classify()` inferred joint roles from a
   position scan (arms y 0.85–1.40 & |x|>0.28; legs y 0.05–0.80). Measured with `WU_DUMP_POSE`:
   `arm_l=arm_r=0` (root), hips sat above the leg window. Every pose's limb rotations targeted
   joint 0. The cast already exposes the autorig's named joints (`cast_leg_joints`/
   `cast_arm_joints` over LUpperLeg/LUpperArm…); the scan was a faulty duplicate of them.
   Fixed by named-joint classify (toon_actor.c) — limbs move for the first time.
2. **Drawn sleeves ignore cast joints.** `toon_actor_draw` rotates arm_mesh_l/r by envelope
   sway only; pose functions drove cast joints (body-mesh pockets). P_POINT's 1.30 rad pitch
   never moved a sleeve. Fixed for P_CARRY via `arm_pitch/arm_yaw` drive fields; slice 1
   below extends the drive to the walk's counter-swing.
3. **The sine walk is a hip-only pendulum.** `P_WALK` rotates hip ±0.55 rad, nothing else:
   no knee flexion (swing foot scuffs), no ankle roll (flat feet), no weight shift, no spine
   counter-rotation, no head stabilization, arms static. Measured on a forced-walk profile
   strip (why f60–67, yaw 90): straight scissoring legs, flat dragging shoes, rigid arm/head.
   The planted-foot solver path exists (`gait_pose_phased`, WU_TOON_GAIT=1) but is default-off:
   measured shoe-detaches-from-ankle defect (ledger). Slice 2 fixes and enables it.
4. **No secondary motion anywhere.** Hair, ears, sleeves, head: everything is rigidly locked
   to its primary joint. No spring lag, no overshoot, no settle. Slice 3.

## Research (2026-12-07, online)

- **three-procedural-locomotion** (Mesquida): everything computed per frame from speed+heading —
  gait rhythm, footstep planning, two-bone IK legs, foot placement, posture (pelvis/torso/head/
  arms), CMU-cadence/stride tuning, heel→toe roll, counter-rotation of pelvis/shoulders,
  weight shift, arms as damped pendulums, per-seed variation.
- **Standard of Iron** (adamdjellouli): velocity-blended phase-continuous gait; walk keeps each
  foot planted 60% of cycle (double support); planted foot slides at −stride/planted_fraction;
  heel-toe roll pronounced; torso twist + stride bias; head stabilization; pelvis weight shift.
- **godot-ai-animation-toolkit ROADMAP**: two-bone leg IK with flat stance, pelvis bob/sway/
  yaw/roll, counter-rotating torso, arm swing with elbow lag, head stabilisation; and the
  cautionary measured defect: idle pelvis bob without leg re-solve drifts the feet — planted
  solving must be the default, with an opt-out param.
- **Secondary motion** (Princeton SMF paper; Houdini KineFX; Cascadeur; depuschm guidelines
  ANIM-10): spring-damper chains (stiffness (2πf)², damping 2ωζ, ζ≈0.6 underdamped
  follow-through) applied passively — secondary motion follows primary and never changes its
  goals. FABRIK for long chains (spine/tail), analytic two-bone IK for limbs.

## Slice plan

1. **Phased sine gait** (this change): hip + swing-phase knee flexion + ankle roll
   (heel-strike → flat → toe-off), spine counter-rotation, head stabilization (~70% cancel),
   drawn-arm counter-swing with 0.35 rad lag via the drive fields, cast elbows slightly bent,
   body drop twice per cycle (existing gait_drop plumbing, now applied on the sine path too).
   Proven by before/after profile strips, not by numbers.
2. **Solver path**: fix the shoe-detach in `gait_pose_phased` (ankle weighting vs IK fold),
   enable by default behind `gait_gate`'s skate measurement, retire the sine walk to a
   fallback. Includes idle-planted (feet stay put during sway — the toolkit's caution).
3. **Secondary springs**: spring-damper lag on head (nod overshoot), hair/ears (dog ears,
   cast hair cap), sleeve settle after pose changes; pose-switch crossfade (0.12 s) using the
   same spring state so cuts stop popping.
4. **Pose drives for the remaining poses**: migrate P_POINT/P_SHRUG/P_TALK arm gestures onto
   the drawn-arm fields so sleeves follow the cast body.

## Status

- **Root-cause fix landed first**: `classify()` now resolves named joints
  (`cast_leg_joints`/`cast_arm_joints`); measured ids before/after in the session log
  (arm_l/r 0/0 → 3/6, legs 9–14). Rest-position side tests do not work for arms (parent-relative
  rest x ≈ 0) — side index is the mapping, by the rig's own L/R names.
- **Slice 1 landed 2026-12-07**: phased sine gait (swing knee flexion peaking mid-swing,
  phase-dependent ankle compensation + heel-strike bump, spine counter-rotation, head
  stabilisation, drawn-arm counter-swing with 0.35 rad lag, elbows soft, body drop on the
  sine path). Verified: numeric phase table (bend 49° at φ=324°, ankle −23…+33°, stance foot
  level), profile strips before/after (flexion+clearance and toe-off visible in-cycle, no
  hyperextension), regress baseline re-blessed deliberately (exact hashes changed by the
  classify fix taking effect in every pose; all six dhash descriptors bit-identical).
  gait/det/split/size gates green.
- **Slice 2 landed 2026-12-07**: planted-foot solver ON by default (`WU_TOON_GAIT=0` falls back
  to the sine walk). The recorded shoe-detach reason is already fixed in the rig (zero-length
  sole bone at each ankle, film_cast.c — weights translate, never rotate about the knee);
  solver strip shows shoes planted flat and attached. Drawn sleeves now take the clip's arm
  channel (`GaitFrame.arm` → arm_pitch fields). Measured on posed joints: knee bend 25–54°
  through the cycle, planted foot world-fixed (z constant to the mm), miss 0.000. The bend
  reads weakly in wide pant tubes at distance — costume legibility, not solver error.
- **Slice 4 landed 2026-12-07**: every remaining pose (TALK/POINT/SHRUG/LEAN/LISTEN/STAND)
  now sets the drawn-arm fields with the same pitches its cast joints take, so sleeves follow
  the gesture the body makes. Verified in the POINT shot (right sleeve foreshortened forward,
  hand in front of thigh) and the talk slice (arms naturally pitched, baseline re-blessed:
  exact hashes moved, dhash descriptors unchanged). Pose-switch popping and secondary lag
- **Slice 3 landed 2026-12-07**: pose crossfade (previous pose snapshotted on change, joint-array
  blend over 0.12 s smoothstep — research: short transitions only) + head secondary spring
  (spring-damper lag toward the head primary, w=2π·2.2 Hz, ζ=0.55; probes/out-of-order calls
  resync). Verified: cut strip settles instead of popping, talk slice re-blessed (frame 0
  identical at sync, frames 1–5 moved by the lag, descriptors unchanged), det_gate clean.
  Two latent defects surfaced and were fixed on the way: (a) film5–film10 + props_probe inline
  shot headers lacked the dog/grasp fields (those binaries had not compiled since the dog
  commit — field census + builders patched); (b) a hand-placed crowd citizen at (6.50,−1.05)
  stood exactly on the why shot-9 camera→lead sightline, hiding the lead whole at frame 636
  while the solver's 3-point sampling read 0.55 — crowd figures now carry a view-aware
  clearance (nearer figure whose projected box overlaps the lead's is skipped; probes build
  the same set through the same funnel). pose_gate PASS (61 measured).

## What did NOT change

- `wu_ik`/clip machinery, `gait_gate` thresholds, pose enum values 0–6 (P_CARRY=7 stands).
- Existing films' non-walk poses move differently wherever cast limb joints now rotate for
  real (consequence of fix 1) — regression baselines re-blessed only after looking.
