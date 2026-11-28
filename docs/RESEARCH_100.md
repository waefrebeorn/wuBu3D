# 100 research gaps — rigging, animation and engine style

Produced 2026-11-28 by ten parallel research tracks, then **checked twice**: every claim about *our* code was
re-verified against the source, and every citation is checked against a live HTTP response by
`tools/verify_sources.py`. A gap that turns out to exist under another name is listed as a **have**, not a gap —
`docs/ENGINE_INVENTORY.md` (41 modules, 228 public functions) is the reference for that.

**How to read an entry.** *What* is the technique and the maths that make it work. *Lack* is why the current
engine cannot do it, naming the module. *CPU* is the concrete C11 approach for a single-core software renderer.
Effort is a working-day estimate for someone who knows the engine, not a schedule promise.

**Verified against our tree** (so these entries are not guessing): `PostParams` really is one struct applied
uniformly (`wu_post.h:36`); `wu_sim` has no quaternion, orientation or inertia state at all; `hold_time()` exists
in `wu_cartoon.c:49` and only the tests call it; `wu_cloth.c:89` multiplies every correction by `l->stiff` inside
the Gauss-Seidel loop; `Clip` channels really are `"y"/"rot_y"/"x"/"scale"` with `MAX_KEYS 16`; `squash_stretch()`
exists and has no caller outside `wu_tests.c`; `exr_write_passes` emits `B,G,NX,NY,NZ,R,Z` and no id or motion
channel; `ik2` is `V2f`-only with an integer bend flag.

## Ranked: the first twelve

Chosen for the ratio of visible difference to days of work, and because each one unblocks others.

1. **#61 banded cel ramp** (3 d) — the single change that makes a render read as stylized rather than dim.
2. **#62 outline pair** (4 d) — hull + depth/normal lines; interior creases are invisible today.
3. **#11 3D two-bone IK with pole** (2 d) — `ik2` is 2D; every foot and grip solve depends on this.
4. **#96 exposure-sheet retimer** (3 d) — on twos/threes; `wu_cut` already has the quantiser, it needs layers.
5. **#91 impact frames** (1.5 d) — 0.02 s flashes measured in the reference films; one event table away.
6. **#81 physically-based bloom** (3 d) — our threshold-and-blur clips highlight gradients.
7. **#87 grain + blue-noise dither** (3 d) — kills 8-bit banding, the biggest amateur tell.
8. **#41 spring-bone chains** (3 d) — hair, straps, tails; `wu_sim` has one spring and no chains.
9. **#1 optimized centres of rotation** (3 d) — fixes candy-wrapper without DQS's bulge.
10. **#32 spline IK spine** (4 d) — blocky avatars need a bend, not a hinge chain.
11. **#71 Kajiya-Kay strand specular** (1.5 d) — 40 lines, and the highlight becomes a band not a dot.
12. **#92 smear frames** (3 d) — velocity-extruded prisms for the fastest frame.

---

## 1–10 · Skinning and deformation maths

### 1. Optimized centres of rotation (CoR skinning) — 3 d
**What.** Blend rotations about a per-vertex pivot instead of blending matrices: `p' = Σ wᵢ(Rᵢ(p−c) + c + tᵢ)`.
`c` is solved once at bind time by minimising `‖LBS(p) − rigidᵢ(p)‖²` — a 3×3 normal-equation solve
`A = Σ wᵢ(I−Rᵢ)ᵀ(I−Rᵢ)`. Rotating every influence about the *same* centre removes the non-orthogonal average that
collapses a 180° twist, and unlike DQS it does not bulge the joint.
**Lack.** `skin_bone_matrix` builds `R` from rest segment a→b and leaves translation at the bone head, so every
influence has a different origin — the candy-wrapper cause. `skin_dqs` fixes the twist and adds bulge; neither can
express a per-vertex pivot.
**CPU.** `float *cor` of `n*3`; accumulate A and b over sampled poses, 3×3 Cholesky with a bone-head fallback when
singular. Runtime cost is per *bone*: `tᵢ' = tᵢ + c − Rᵢc`, then the existing palette and vertex loop unchanged.
**Sources.** https://studios.disneyresearch.com/wp-content/uploads/2020/04/Real-time-Skeletal-Skinning-with-Optimized-Centers-of-Rotation.pdf ·
https://la.disneyresearch.com/publication/skinning-with-optimized-cors/

### 2. Screw-linear (log/exp) dual-quaternion blending — 2.5 d
**What.** A unit dual quaternion encodes a screw (axis, angle, translation along the axis, moment). Blending in
the Lie algebra, `q = exp(Σ wᵢ log qᵢ)`, interpolates rigid motions along the screw — exact for one joint, free of
DLB's translation collapse when adjacent bones differ by a large rotation plus offset.
**Lack.** `skin_dqs` is pure DLB: it averages real and dual parts linearly. Joints with a long offset (wrist,
ankle) shrink toward the joint under large relative rotation, and there is no exp/log anywhere.
**CPU.** Per frame per bone build `float logdq[bones*8]` = `{θn, dn + θm, θ, d}`; per vertex the same weighted sum
and antipodal fix already in `skin_dqs`, then `dq_exp()` with one `sincosf`; reuse `dq_apply`.
**Sources.** https://dcgi.fel.cvut.cz/wp-content/wpallimport-dist/publications/pdf/publications-2008-kavan-tog-adqb-paper.pdf ·
https://users.cs.utah.edu/~ladislav/kavan06dual/kavan06dual.pdf

### 3. Swing/twist deformer (volume-preserving, anti-bulge) — 6 d
**What.** Kavan & Sorkine's closed form
`Γ(Q,x) = ((1−s(x))I + s(x)Q_swing) Q_twist^{t(x)} x`, with two scalar fields distributing swing and twist along the
bone. Blending the *deformed point* rather than the matrix keeps the bone direction rigid while the material
squashes orthogonally.
**Lack.** We blend matrices or screws and never evaluate a per-joint spatial map. `skin_swing_twist` /
`skin_twist_distribute` spread degrees across joints but cannot change how a vertex offset deforms.
**CPU.** Per-bone canonical frames; two floats per vertex per bone (`s`, `t`) where there was one weight; per
vertex per joint: transform into the joint frame, 2D rotation by `t·θ_twist`, then the swing lerp.
**Sources.** https://users.cs.utah.edu/~ladislav/kavan12elasticity/kavan12elasticity.pdf ·
https://users.cs.utah.edu/~ladislav/kavan12elasticity/kavan12elasticity.html

### 4. Delta Mush smoothing of the skinned result — 3 d
**What.** Bind time: Laplacian-smooth a copy of the rest mesh and store the tangent-space delta. Per frame: skin
both, re-smooth the posed positions, then add the delta rotated into the smoothed surface's frame. Low-frequency
collapse is replaced by the volume-preserving smoothed shape; detail rides along as displacement.
**Lack.** `skin_smooth` smooths the *weight field*, not positions. LBS output is final, so every collapse ships.
**CPU.** CSR neighbours from `skin_adjacency_quads`, distance weights, 3–5 Jacobi iterations ping-ponged. Two LBS
passes into `out[]` and `sm[]`, then per-vertex frame from the smoothed normal plus one polar-decomposition step.
**Sources.** https://pdfs.semanticscholar.org/c38f/c245a9e080b4f7f106940297b27eaf181494.pdf ·
https://binh.graphics/papers/2019s-DDM/Direct_Delta_Mush_and_Variants.pdf

### 5. Bone heat weighting (surface equilibrium + visibility) — 6 d
**What.** Solve `(L + H_b) w_b = H_b p_b` per bone on the mesh Laplacian, with `H_b` diagonal and non-zero only
where a vertex has line of sight to the bone. Heat diffuses over the surface, so weights respect connectivity and
visibility and do not leak across the arm–torso gap.
**Lack.** `skin_weights_by_distance` is Euclidean point-to-segment (the header itself calls it "the cheap stand-in
for heat diffusion") plus explicit Jacobi `skin_weights_diffuse`, which has no visibility term at all.
**CPU.** Cotangent CSR Laplacian; per-bone occupancy via a uniform grid of triangles and one segment test per
vertex; assemble `L + diag(h)` once (pattern shared), sparse Cholesky per bone, one solve each.
**Sources.** https://groups.csail.mit.edu/graphics/pubs/baran-2007-ara.pdf ·
https://docs.blender.org/manual/en/latest/animation/armatures/skinning/parenting.html

### 6. Geodesic voxel binding — 5 d
**What.** Voxelise the interior plus a boundary shell, seed bone voxels, propagate geodesic distance with Fast
Marching, then interpolate trilinearly per skin vertex and convert to weights (`1/dᵖ`, normalised). Distance is
measured *through the volume*, so a hand resting on a hip is far from the hip bone.
**Lack.** `skin_seg_distance` is straight-line; limbs passing close to the body swap weights, and nothing builds
an occupancy grid.
**CPU.** `float *dist`, `unsigned char *state`, a binary min-heap; one sweep per bone reusing the grid; 8 corner
reads plus trilinear blend per vertex.
**Sources.** https://web.stanford.edu/class/cs248/pdf/class_13_skinning.pdf ·
https://help.autodesk.com/cloudhelp/2020/ENU/Maya-CharacterAnimation/files/GUID-EEFC3BE1-B386-4664-BD19-8688C58D1618.htm

### 7. Bounded biharmonic weights — 8 d
**What.** Minimise `∫‖Δw‖²` subject to handle constraints and `Σwᵢ = 1`. The bi-Laplacian energy gives C¹
weights with linear precision and a true partition of unity, instead of the plateau-and-clamp look of iterated
averaging.
**Lack.** `skin_smooth` + `skin_topk` are local: no global energy, no handle constraints, no linear precision.
**CPU.** Diagonal mass matrix + CSR Laplacian, `Q = LᵀM⁻¹L` applied matrix-free, handle columns eliminated into the
RHS, Jacobi-preconditioned CG to 1e-5, then trimming passes (clamp to [0,1], renormalise).
**Sources.** https://igl.ethz.ch/projects/bbw/bounded-biharmonic-weights-siggraph-2011-jacobson-et-al.pdf

### 8. Pose-space deformation keyed on joint angles — 4 d
**What.** `p' = LBS(p) + Σ cₖ(θ) Dₖ` with `c = (K + λI)⁻¹k(θ)`, `kᵢⱼ = exp(−‖θᵢ−θⱼ‖²/2σ²)`. A knee crease or
shoulder fold is sculpted as an example and reproduced by blending in *pose* space.
**Lack.** There is no morph channel and no pose-parameter evaluation anywhere; LBS is the only deformation path.
**CPU.** `PoseSpace { K, dim, thetas, deltas, kinv }` with `kinv` a precomputed Cholesky; per frame K² ops then
`Σ cₖ Dₖ` accumulated into the LBS output; expose the coefficients as clip channels.
**Sources.** https://www.cs.utoronto.ca/~jacobson/seminar/lewis-et-al-2000.pdf ·
https://web.stanford.edu/class/cs248/pdf/class_13_skinning.pdf

### 9. Morph targets (glTF blend shapes), sparse — 3.5 d
**What.** `p = base + Σ mₖ δₖ` with optional normal/tangent deltas and sparse accessors storing only displaced
vertices — the way glTF, Unity and Blender actually ship facial shapes.
**Lack.** `Mesh` holds positions and normals per quad corner only: no target array, no sparse index/value pairs,
no weight channel.
**CPU.** `struct Target { int n; int *idx; float *dpos, *dnrm, *dtan; }`; `idx == NULL` means dense; evaluation is
one scratch accumulate then normalise normals and Gram-Schmidt tangents.
**Sources.** https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html ·
https://docs.blender.org/manual/en/latest/animation/shape_keys/shape_keys_panel.html

### 10. Cage deformation with mean-value / Green coordinates — 5 d
**What.** Bind the mesh to a coarse cage as `p = Σ φᵢ(c) vᵢ`, with mean-value `φᵢ = (tan(αᵢ/2)+tan(βᵢ/2))/|vᵢ−p|`,
or Green coordinates which add a normal-weighted term and are provably shape-preserving. Move the cage; the mesh
follows with linear precision and no skeleton.
**Lack.** The only deformation driver is a bone palette; there are no handle sets and no coordinate precomputation,
so clothing volumes and bulk shapes cannot follow anything but a joint.
**CPU.** Per-vertex CSR row of `φ` (and `ψ` for Green) over cage triangles — 10–30 non-zeros; runtime is one sparse
dot product per vertex. The cage is just a `Mesh`, so existing quad code is reused.
**Sources.** https://graphics.stanford.edu/courses/cs468-05-fall/Papers/p561-ju.pdf ·
http://www.math.tau.ac.il/~levin/Yaron2010.pdf

---

## 11–20 · Inverse kinematics

### 11. 3D analytic two-bone IK with pole vector — 2 d
**What.** `d = |T−R|` clamped to `[|l₁−l₂|+ε, l₁+l₂−ε]`; `cosA = (l₁²+d²−l₂²)/(2l₁d)`; the elbow sits in the plane
spanned by `dir` and the pole-projected perpendicular: `E = R + l₁(cosA·dir + sinA·perp)`. Rotations come from
`quat_from_to` on each rest direction, the lower one expressed parent-relative. The pole sign is chosen from
`dot(cross(T−R, P−R), rest_bend_normal)` so the knee never flips mid-stride.
**Lack.** `ik2` is `V2f`-only with an integer bend flag — no 3D basis, no pole, no rest reference, no rotations out.
**CPU.** ~60 lines: orthonormal basis as three `V3`, `atan2f` rather than `acosf` for stability near extension;
1 sqrt, 2 atan2, 3 quat builds per limb.
**Sources.** https://theorangeduck.com/page/simple-two-joint · https://theorangeduck.com/page/avoiding-flip-over-ik

### 12. FABRIK points → bone rotations — 3 d
**What.** FABRIK gives positions only. Convert: `qᵢ_world = quat_from_to(rest_dirᵢ, normalize(pᵢ₊₁−pᵢ))`,
`qᵢ_local = qᵢ₋₁_world⁻¹ qᵢ_world`, with a parallel-transported up vector supplying the twist that a swing-only
from-to leaves undefined.
**Lack.** `ik_fabrik` edits a caller's `V3 pts[]` and returns a residual; there is no rest direction and no twist
frame, so solved points cannot become an avatar pose.
**CPU.** `V3 pts[64]`, `quat q[64]` on the stack matching the existing `len[64]` cap; ~40 lines after convergence.
**Sources.** https://www.andreasaristidou.com/publications/papers/FABRIK.pdf ·
https://www.math.ucsd.edu/~sbuss/ResearchWeb/ikmethods/iksurvey.pdf

### 13. CCD n-bone solver — 3 d
**What.** For each joint from tip to root: rotate by the angle between (end−joint) and (target−joint), damped by
`min(1, max_step/angle)`, then re-run FK. Converges in ~10 iterations for 4–8 bone chains, and per-joint limits
fall out because each joint rotates independently.
**Lack.** There is an analytic 2-bone close and a position-space FABRIK, but no solver that accumulates rotations
on a real hierarchy — the cheapest way to drive a spine, tail or arm-to-grip on one core.
**CPU.** 8 iterations × 12 joints ≈ 96 quat-vector rotations per frame; early-out at `|t−e| < 1e-3`.
**Sources.** https://en.wikipedia.org/wiki/Inverse_kinematics ·
https://www.math.ucsd.edu/~sbuss/ResearchWeb/ikmethods/iksurvey.pdf

### 14. Jacobian transpose IK — 3 d
**What.** `J` is 3×n with column `axisⱼ × (e−pⱼ)`; update `dqⱼ = α·dot(axisⱼ×(e−pⱼ), e_vec)` with the optimal
step `α = dot(e, JJᵀe)/|JJᵀe|²`, clamped.
**Lack.** No Jacobian, no per-joint axis bookkeeping, no differentiation of the chain — orientation targets need a
differential formulation.
**CPU.** `J` columns as `V3`, `JJᵀ` as 6 unique floats, 8–15 iterations, ~120 lines reusing the CCD FK pass.
**Sources.** https://www.math.ucsd.edu/~sbuss/ResearchWeb/ikmethods/iksurvey.pdf ·
https://en.wikipedia.org/wiki/Jacobian_matrix_and_determinant

### 15. Damped least squares with singularity handling — 4 d
**What.** `dq = Jᵀ(JJᵀ + λ²I)⁻¹e`. Damping scales up as the smallest singular value approaches zero, so the
straight-limb singularity — which is exactly the R6/R15 rest pose — damps instead of exploding.
**Lack.** There is no matrix code in `wu_ik` at all: no 3×3 inverse, no eigenvalue estimate, no λ.
**CPU.** `float a[9]`, inverse by determinant + cofactor adjugate with `|det| < 1e-8` boosting λ; 20 iterations,
~600 flops per limb.
**Sources.** https://www.math.ucsd.edu/~sbuss/ResearchWeb/ikmethods/iksurvey.pdf ·
https://en.wikipedia.org/wiki/Damped_least_squares

### 16. Anatomical joint limits (hinge, swing cone, twist range) — 3 d
**What.** Decompose local `q` into swing·twist about the bone's rest axis, clamp twist to a range and the swing to
a cone half-angle, recompose. Applied as a projection after every solver iteration so the solver always sees a
feasible pose.
**Lack.** `ik2`'s only constraint is a 2D bend sign; there is no limit data, no hinge axis, no cone — an elbow can
hyperextend and a knee can bend backwards with nothing to stop it.
**CPU.** `{V3 hinge_axis; float tw_min, tw_max, cone_half}` per joint, axis-angle split, two quat multiplies, plus
a static limit table per R6/R15 joint.
**Sources.** https://en.wikipedia.org/wiki/Revolute_joint · https://docs.unity3d.com/Manual/class-ConfigurableJoint.html

### 17. Foot IK: planting and ankle alignment — 5 d
**What.** Per-foot state machine. Planted: freeze the ankle in world space, sample the ground, retarget the 3D
chain, and orient the sole with `quat_from_to(world_up, ground_normal)·yaw`. Release over ~0.1 s on lift-off;
planted-foot delta feeds a pelvis correction.
**Lack.** No scene query, no ankle joint, no contact state, and the 2-bone solver is 2D — it cannot target a 3D
ankle or orient a sole. Feet skate on any non-flat surface.
**CPU.** Two 3D two-bone solves + two bilinear heightfield samples per frame; `{uint8 planted; float plant_t; V3
contact, normal}` per foot; ~200 lines including the sampler.
**Sources.** https://github.khronos.org/Vulkan-Site/tutorial/latest/Advanced_glTF/Procedural_Animation_IK/04_foot_placement.html ·
https://guillaumeblanc.github.io/ozz-animation/samples/foot_ik/

### 18. Hand IK and two-handed weapon grip — 4 d
**What.** The weapon carries a grip frame; the right arm solves to the wrist, then the wrist is set so the palm's
grip axis coincides with the weapon's. The support hand targets `T_weapon · offset_left` from a per-weapon table,
with wrist limits clamped and recoil applied post-solve so the grip never detaches.
**Lack.** No attachment graph, no orientation target in any solver, no per-weapon offsets; hands are rigid boxes,
so a two-handed prop has no second target and the support hand floats.
**CPU.** `TRS {V3 t; quat r; V3 s}`; wrist from two quat multiplies; a 7-float offset table per weapon; ~150 lines.
**Sources.** https://www.devunallocated.com/projects/project-killhouse/procedural-weapon-animations-condensed ·
https://www.cryengine.com/docs/static/engines/cryengine-3/categories/1114113/pages/1605638

### 19. Aim / look-at with neck–torso distribution — 3 d
**What.** `q_delta = quat_from_to(head_forward, aim)`, split into yaw and pitch, distributed over torso/chest/neck/
head by weights with per-joint yaw/pitch caps; leftover angle is dropped rather than dumped on one joint, and a
spine twist follows the gaze.
**Lack.** FABRIK targets a position, not a direction. There is no head/neck chain, no per-joint weight, no caps.
**CPU.** 3–5 joints each `{max_yaw, max_pitch, weight}`; one from-to plus 4–5 slerps (nlerp with sign fix is
cheaper); ~80 lines, no matrices.
**Sources.** https://docs.unity3d.com/Packages/com.unity.animation.rigging@1.3/manual/constraints/MultiAimConstraint.html ·
https://theorangeduck.com/page/quaternion-from-two-vectors

### 20. Hip-height adaptation and pelvis solving — 4 d
**What.** With foot targets fixed, run FK from the nominal pelvis: `drop = ankle_target_z − fk_ankle_z`, take the
max over legs, clamp to a crouch limit, offset the pelvis, re-solve, repeat twice. Orient the pelvis to the mean
foot-plane normal and counter-rotate in the spine; blend the offset with a critically damped spring.
**Lack.** The pelvis is never solved — no leg-reach check, no crouch clamp, no foot-plane input, so a foot on a
step either floats or the knee snaps straight.
**CPU.** Two-pass loop around the 3D two-bone solve, a `V3` pelvis offset, two float ops for the spring; ~120 lines.
**Sources.** https://www.sidefx.com/docs/houdini/nodes/sop/kinefx--adapttoterrain.html ·
https://mgv.sggw.edu.pl/article/download/2297/1987/2234


---

## 21–30 · Retargeting, motion capture and locomotion

### 21. Motion matching pose database + feature search — 12 d
**What.** Score every candidate pose in a mocap database against the current state and a desired future trajectory,
then jump to the cheapest pose. Features are future trajectory positions/facings at several horizons plus foot
position/velocity and hip velocity; a KD- or VP-tree makes the search cheap.
**Lack.** A keyframe player addresses clips by name and time. No per-frame feature extraction, no spatial index, no
cost function, no ability to enter a clip at an arbitrary frame.
**CPU.** Bake features to flat arrays; 4–8D KD-tree, leaf buckets of 8–16; branch-and-bound k-NN on squared
distance; penalties for pose discontinuity and clip age; switch with an inertialised blend. SoA layout.
**Sources.** https://www.gdcvault.com/play/1023280/Motion-Matching-and-The-Road ·
https://o3de.org/motion-matching-in-o3de-a-data-driven-animation-technique/

### 22. Learned motion matching runtime — 18 d
**What.** A decompressor maps a latent plus trajectory features to a pose; a stepper predicts the next latent. It
reproduces database search at far lower memory and CPU cost.
**Lack.** No database and no search layer means no training signal; and there is no inference path, no latent state
and no offline cook step.
**CPU.** Train offline, export weights as `static const float`; 2–3 layer MLP forward with FMA and ReLU/ELU;
double-buffered latent; 16-bit weights if memory-bound; keep a small database fallback for exact foot contacts.
**Sources.** https://theorangeduck.com/media/uploads/other_stuff/Learned_Motion_Matching.pdf ·
https://www.ubisoft.com/en-us/studio/laforge/news/3NWqwcMU9lMfumgfPAEfka/learned-motion-matching

### 23. Motion warping and root-motion warping — 8 d
**What.** Deform a clip so its root and limb trajectories satisfy a new target (point, facing, ledge) while detail
survives: extract per-frame root delta, fit a similarity transform mapping source start/end to target start/end,
apply with a cubic ease across the warp window, distribute yaw between root and pelvis, then IK the feet and hands.
**Lack.** Clips are local-space curves with a fixed duration and fixed root path: no root-motion semantics, no
constraint representation, no solver to redistribute a correction.
**CPU.** Accumulate root deltas; 2D similarity (translation, rotation, optional scale); cubic ease; two-bone IK
after; classic motion warping fits a cubic B-spline displacement to constraints and adds it to the curves.
**Sources.** http://www.cs.cmu.edu/~aw/pdf/motion_warping.pdf ·
https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine

### 24. Skeleton proportion retargeting — 10 d
**What.** Map motion between skeletons of different proportions: scale translations by segment-length ratios, map
rotations through a bone table, then correct positions with IK so feet stay planted and knees do not hyperextend.
**Lack.** Copying local rotations to a differently proportioned rig preserves angles but not world positions —
sliding feet, interpenetration, over-extension. There is no avatar, no bone map, no T-pose calibration.
**CPU.** Bone map + canonical T-pose; scale each translation by `L_target/L_source`; analytic two-bone IK per limb
toward retargeted end effectors with pole vectors; optional Gauss-Newton pass over joint-position error + smoothness.
**Sources.** https://graphics.cs.wisc.edu/Papers/1998/Gle98/retarget-preprint.pdf ·
https://docs.unity.com/en-us/engine/6000.6/manual/animation-section/animation-mecanim/avatar-creationand-setup/retargeting

### 25. Foot phase and sync markers — 6 d
**What.** Per-foot normalised phase through stance and swing plus event markers (plant, pass, lift) so clips are
aligned at contacts, not at arbitrary times. Phase drives stride warping and foot locking.
**Lack.** The player knows only clip time — no contact labels, no phase, no marker table, so two walk clips blended
at equal normalised time can put one foot in stance and the other in swing.
**CPU.** Offline: label contacts from foot height + horizontal speed with hysteresis, store markers as normalised
times plus per-frame phase. Runtime: advance phase by rate, sync marker-to-marker, warp each leg around stance.
**Sources.** https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-sync-groups-in-unreal-engine ·
https://theorangeduck.com/page/code-vs-data-driven-displacement

### 26. 1D and 2D blend spaces — 5 d
**What.** Parametric pose sampling: 1D along speed, 2D across a velocity plane using a triangulated sample set and
barycentric weights, all clips time-normalised to a shared phase.
**Lack.** Only discrete clips and cross-fades: no parameter axes, no triangulation, no barycentric weights, no
common phase — so continuous speed variation needs a combinatorial number of authored clips.
**CPU.** Resample each clip onto a fixed phase grid (30 samples), store root velocity per sample, Delaunay the 2D
points at cook time; at runtime locate the triangle, get barycentrics, nlerp/slerp bones, lerp root; inverse-distance
weighting outside the hull.
**Sources.** https://docs.unity.com/en-us/engine/6000.0/manual/animation-section/animation-mecanim/animation-animator-controller/animation-state-machines/animation-blend-trees/blend-tree-2dblending ·
https://dev.epicgames.com/documentation/en-us/unreal-engine/blend-spaces-in-unreal-engine

### 27. Layered / partial-body masks — 5 d
**What.** Per-bone weight masks so one clip drives only part of the body (upper-body aim over leg locomotion), plus
additive layers that apply a delta over a base pose, with ordering and hierarchy-aware falloff.
**Lack.** One pose, one weight, one pipeline: no bone mask, no reference pose for extracting additive deltas, no
layer ordering, no falloff rule.
**CPU.** `float w[MAX_BONES]` + a parent-propagation rule; evaluate base, then overrides blended by mask, then
additives as `inverse(reference) · pose` scaled and composed; precompute masks at cook time.
**Sources.** https://docs.unity.com/en-us/engine/6000.0/manual/animation-section/animation-mecanim/avatar-creationand-setup/class-avatar-mask ·
https://dev.epicgames.com/documentation/unreal-engine/using-layered-animations-in-unreal-engine

### 28. Animation compression: curve reduction + quantisation — 7 d
**What.** Remove keys whose loss stays under an error bound using constant/linear approximation, quantise each
track to a per-track range in 16-bit or variable bit rates, and decode at runtime while respecting the bound.
**Lack.** Raw float keys per bone per frame: no cooker, no error metric, no quantisation ranges, no bitstream
decoder — so memory and bandwidth scale with frame rate and bone count.
**CPU.** Fit linear segments per track dropping keys under ~0.1° / 0.1 cm; per-track min + extent; `uint16` codes;
runtime decode `min + code·extent/65535` then interpolate; store a per-clip error bound and validate against source.
**Sources.** https://nfrechette.github.io/2016/11/15/anim_compression_quantization/ · https://github.com/nfrechette/acl

### 29. Phase-driven procedural walk and run — 9 d
**What.** Generate gait from a phase variable: phase advances with speed, legs offset by half a cycle, foot
trajectories synthesised for stance and swing, pelvis height and arm swing following phase; blend walk/run parameter
sets by speed.
**Lack.** No cycle model, no phase accumulator, no foot-placement policy, no IK-based leg synthesis — stride length,
cadence and foot height cannot adapt.
**CPU.** Phase in [0,1) advanced by `speed/stride·dt`; stance line + Hermite swing arc; two-bone IK to foot
targets; pelvis from the support leg; blend parameter sets by speed.
**Sources.** https://www.pure.ed.ac.uk/ws/files/35467734/phasefunction.pdf ·
https://www.gdcvault.com/play/1020583/Animation-Bootcamp-An-Indie-Approach

### 30. Turn-in-place adaptation — 7 d
**What.** When the requested turn exceeds what locomotion can bend to, select a pivot/turn clip by angle and entry
speed, replant the feet, shift weight, and warp the clip's root yaw so the character ends exactly at the requested
facing without sliding.
**Lack.** Fixed root-yaw curves and fixed foot plants: no pivot selection, no facing error term, no yaw warping, no
replant solve — a 180° input either plays a wrong clip or rigidly rotates with sliding feet.
**CPU.** Signed remaining yaw → clip bucket → time-warped root yaw with ease in/out; pin the pivot foot with IK,
lift and replant the other on a phase schedule; blend by remaining angle.
**Sources.** https://diglib.eg.org/bitstream/handle/10.1111/cgf14628/v41i8pp107-118.pdf ·
https://www.gdcvault.com/play/1012342/Animation-Warping-for-Responsiveness-in

---

## 31–40 · Rig structure, control rigs and faces

### 31. Control-rig / deform-rig split with a constraint DAG — 6 d
**What.** A control layer of non-deforming handles (FK controls, IK targets, poles, space switches) and a deform
layer that carries the weights. Deform bones are not keyed; they are resolved each frame by an ordered graph of
parent/orient/point/aim constraints plus FK-over-IK blend weights.
**Lack.** `Clip` is at most four named float channels sampled by time, and `skin_bone_matrix` builds a rigid
transform from rest segment to posed segment. No rig graph, no per-bone ordering beyond the joint array, no bone
that exists only to drive others.
**CPU.** `struct RigNode { int kind, parent, src[2]; float offset[3], weight; uint32_t flags; }`; Kahn topo-sort at
load with cycles rejected there, not per frame; evaluate local TRS → world, compose constraint targets with stored
offsets, slerp toward FK by weight; dirty bits so only changed subtrees re-evaluate.
**Sources.** https://dev.epicgames.com/documentation/en-us/unreal-engine/control-rig-in-unreal-engine ·
https://docs.blender.org/manual/en/latest/animation/constraints/relationship/child_of.html

### 32. Spline IK spine with arc-length distribution — 4 d
**What.** Bones distributed along a control curve by arc length, each rotation derived from the curve's tangent
frame, chain able to stretch. It is what makes a 4–6 bone spine bend smoothly instead of kinking at every joint.
**Lack.** A joint hierarchy only accumulates local rotations: no curve object, no arc-length parameterisation, no
way to place a bone at parameter *t* along a path.
**CPU.** 4–8 control points flattened with de Casteljau to 32 samples; cumulative chord-length table per frame;
point-at-length by binary search + lerp; parallel-transport the up vector between samples to avoid Frenet flipping;
`local = inverse(parent_world)·look_at(tangent, transported_up)`.
**Sources.** https://docs.blender.org/manual/en/latest/animation/armatures/posing/bone_constraints/inverse_kinematics/spline_ik.html

### 33. Bone roll, twist joints and twist correctives — 5 d
**What.** Rest roll per bone, swing-twist decomposition of any pose delta, a chain of virtual twist bones absorbing
rotation gradually at arc-length fractions, and a corrective driven by measured twist.
**Lack.** `skin_bone_matrix` is "a rigid transform, no twist" by its own comment: no roll axis, no twist parameter,
no corrective channel. LBS collapses at 180°; DQS keeps it rigid but still puts the twist nowhere.
**CPU.** `float roll` on the bone; decompose `q = q_swing·q_twist` about local Y; insert N−1 virtual bones giving
each `q_twist^(fᵢ−fᵢ₋₁)`; drive a corrective from the signed twist angle through the SDK curve system.
**Sources.** https://docs.blender.org/manual/en/latest/animation/armatures/bones/properties/bendy_bones.html ·
https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-twist-corrective-in-unreal-engine

### 34. Set-driven keys (driven attributes) — 3 d
**What.** Pose-to-pose mapping rather than time-to-value: a curve whose input is another attribute's current value,
with clamp, extrapolation and add/multiply/override modes. The mechanism behind correctives, finger curl and facial
secondary motion.
**Lack.** Clips are time-indexed (`float t[16], v[16]`) sampled by clip time; no attribute registry, no way to use
one animated value as another's input, no ordering guarantee.
**CPU.** Flat `float attr[]` table keyed by id; `struct Driver { int in, out; Curve c; int blend; float lo, hi; }`
evaluated inside the same topo order as constraints; two-phase per frame if drivers chain; Hermite sampling with
clamped/linear extrapolation.
**Sources.** https://docs.blender.org/manual/en/latest/animation/drivers/index.html

### 35. FACS action-unit expression layer — 6 d
**What.** Authoring and runtime in Action Units (AU1 brow raise, AU4 brow lower, AU6 cheek raise, AU12 lip corner
pull, AU45 blink, AU26 jaw drop) with 0–5 intensities, independent L/R sides, and defined combination behaviour.
**Lack.** The vocabulary is bone rotations and named float channels: no expression state, no AU table, no per-side
intensity, no rule for two expressions moving the same brow; additive bone deltas drift off-model.
**CPU.** ~30 AUs each a sparse target list `{BONE|MORPH, index, axis, delta}` plus a side mask; `float au[64]`;
neutral pose → add `delta·intensity` → clamp per-axis and per-morph; priority per AU so AU1+AU4 do not sum to 2.0.
**Sources.** https://www.paulekman.com/facial-action-coding-system/ · https://en.wikipedia.org/wiki/Facial_Action_Coding_System

### 36. ARKit 52 blendshape set — 4 d
**What.** The 52 canonical `ARFaceAnchor.BlendShapeLocation` coefficients as named morph targets at 0–1, so a
phone capture and the rest of the pipeline speak the same names.
**Lack.** Deformation is bone weights only: no morph targets, no per-vertex deltas, no named coefficient slots, no
combination semantics — captured facial data has nowhere to land.
**CPU.** Sparse sorted delta lists per shape plus dense fallback; per frame accumulate active coefficients into a
scratch buffer, then morph before skinning so joints still deform the corrected surface; bitmask of active shapes;
one static name table shared by FACS, viseme and capture paths.
**Sources.** https://developer.apple.com/documentation/arkit/arfaceanchor/blendshapelocation ·
https://developer.apple.com/tutorials/data/documentation/arkit/arfaceanchor/blendshapelocation.md

### 37. Phoneme-to-viseme lip-sync with coarticulation — 5 d
**What.** Phoneme sequence in, viseme timeline out, with per-phoneme durations, holds and coarticulation so
adjacent mouth shapes overlap instead of snapping; plus a jaw-open scalar.
**Lack.** No speech path at all: dialogue would be hand-keyed per frame, with no phoneme inventory, no duration
model and no blending window.
**CPU.** Embedded ARPAbet→viseme table (9–15 classes); timeline with 60–120 ms transitions; raised-cosine dominance
weights normalised across active phonemes (the cheap Cohen–Massaro); map to ARKit mouth coefficients + jawOpen,
clamp total closure so bilabials do not invert the lips.
**Sources.** https://learn.microsoft.com/en-us/azure/ai-services/speech-service/how-to-speech-synthesis-viseme ·
https://dgp.toronto.edu/~elf/JALISIG16.pdf

### 38. Eye aim with eyelid follow and blink — 4 d
**What.** Eyeball orientation solved from a look-at target with convergence, a corneal offset so the iris reads on a
blocky head, and eyelids that follow eye pitch plus independent blink and squint, with the lid margin staying on the
eyeball surface.
**Lack.** A hierarchy can hold an eye bone but nothing computes its rotation from a target, handles the degenerate
up-vector case, or converges both eyes; lids have no relation to eye pitch, so glances must be keyed in lockstep.
**CPU.** Basis from `f = normalize(target − eye)`, `r = normalize(cross(world_up, f))`, `u = cross(f, r)` with an up
fallback at `|cross| < 1e-4`; slerp from rest with a max angle; per-eye ray/plane intersection for convergence;
`lid = clamp(k_pitch·pitch + k_blink·blink + k_squint·squint, 0, max)`; 2–4 frame saccade ease plus micro-noise.
**Sources.** https://docs.blender.org/manual/en/latest/animation/constraints/tracking/damped_track.html ·
https://kangaroobuilder.com/face/eyes/

### 39. Jaw rig: hinge-plus-slide with lip and chin follow — 3 d
**What.** A dedicated jaw solve: pivot at the condyle, hinge rotation for open plus forward and lateral slide, a
height-based weight ramp over the lower face, chin/lower lip/tongue following at fractions of the opening, and an
opening limit taken from tooth geometry.
**Lack.** A rigid segment transform rotates the jaw as one piece at full weight, shearing the mouth corner; there
is no second axis, no tooth-derived limit, no tongue or lip-follow channel.
**CPU.** Pivot + hinge axis; `w = smoothstep(y_lip, y_chin, y)` ramp blended against the head matrix; lower lip and
chin driven at 0.4–0.7 of `jaw_open`; tongue bone parented to the jaw floor; DQS in the jaw region so the chin does
not collapse at wide openings.
**Sources.** https://studios.disneyresearch.com/wp-content/uploads/2019/05/An-Empirical-Rig-for-Jaw-Animation-Paper.pdf ·
https://dgp.toronto.edu/~elf/JALISIG16.pdf

### 40. Pose-space deformation (PSD) with RBF weights — 5 d
**What.** Example poses each tagged with the joint-angle vector that triggers them, blended at runtime by an RBF
and added after skinning — the standard fix for shoulder, hip and face folds no weight field can make.
**Lack.** `skin_lbs` and `skin_dqs` are functions of bone matrices alone: no example database, no pose parameter
vector, no pose-space distance, no post-skin delta.
**CPU.** P ≤ 40 poses each with a parameter vector and a sparse delta list; `dᵢ = ‖p − pᵢ‖²` with per-axis weights,
`wᵢ = exp(−dᵢ/2σ²)` normalised, or solve the RBF system once at load for exact interpolation; gate on a bounding
check so neutral frames cost nothing.
**Sources.** https://www.cs.utoronto.ca/~jacobson/seminar/lewis-et-al-2000.pdf ·
https://cgl.ethz.ch/Downloads/Publications/Papers/2008/Bic08/Bic08.pdf


---

## 41–50 · Secondary motion and simulation detail

### 41. Verlet spring-bone chains with per-iteration stiffness — 3 d
**What.** An N-joint chain (hair lock, tail, antenna, strap) pinned to a skinned bone, segments held at rest length
by position projection, with gravity, drag and a rest-pose pull. Stiffness, damping and iteration count must not
change each other: convert authored `k` to per-iteration `k_eff = 1−(1−k)^(1/iters)`.
**Lack.** `wu_sim` has only `sim_spring()` — one position/velocity pair toward one fixed anchor. No joint array, no
rest-length constraint between joints, no parent inheritance, no angular limit.
**CPU.** Verlet `x' = 2x − x_prev + a·h²`, 2–4 Gauss-Seidel length projections with inverse-mass weighting and the
root at `w=0`; damping by rewriting `x_prev`, not by scaling a velocity; re-pin the root from the skinned matrix
each step; fixed `h = 1/120`; clamp per-step correction to `0.5L` so teleports do not whip.
**Sources.** https://www.gamedeveloper.com/programming/advanced-character-physics ·
https://matthias-research.github.io/pages/publications/XPBD.pdf

### 42. Jiggle bones: angular spring-damper in bone space — 2 d
**What.** A rotation-only secondary bone (belly, ear, ponytail base) that lags its parent, overshoots and settles,
authored as three numbers, colliding with capsules.
**Lack.** Channels are scalar floats driven by clip keys: no quaternion/Euler channel, no angular velocity, nowhere
to add torque from parent acceleration — so the same pose reached slowly and reached in one frame is identical.
**CPU.** `θ`, `θdot`; torque `−k(θ−θ_rest) − c·θdot − (a_parent·axis)·m·r`; semi-implicit Euler with
`c = 2√(km)` for critical damping, `0.6·` that for visible overshoot; substep while `h√(k/m) > 0.5`; clamp to the
limit then push the tail out of every capsule; compose as a quaternion delta after the palette.
**Sources.** https://github.com/vrm-c/vrm-specification/blob/master/specification/VRMC_springBone-1.0/README.md ·
https://www.cs.cmu.edu/~baraff/sigcourse/notesd1.pdf

### 43. Guide-hair strands with follow-the-leader — 6 d
**What.** 8–20 guide strands per scalp patch, 20–60 render strands interpolated from guides by scalp barycentrics;
collision against head and shoulder capsules with strand thickness and friction; LOD drops guides and collision with
distance without popping.
**Lack.** No strand primitive and no scalp parameterisation: `Mesh` is quad soup with per-quad normals and skinning
binds vertices to bones with no per-strand root frame. Hair is either a rigid shell or a card that never reacts.
**CPU.** Follow-the-leader `xᵢ = xᵢ₋₁ + Lᵢ·normalize(xᵢ − xᵢ₋₁)` — zero stretch in one pass, no iteration; blend
the direction toward rest by per-segment stiffness for shape memory; closest-point capsule push-out with friction;
LOD0 12 guides with collision, LOD1 4 without, state carried across switches.
**Sources.** https://matthias-research.github.io/pages/publications/FTLHairFur.pdf ·
https://www.cs.columbia.edu/cg/pdfs/143-rods.pdf

### 44. Substepped XPBD cloth with per-material compliance — 8 d
**What.** Stiffness becomes a material property (compliance, m/N) independent of iteration count and timestep, with
separate stretch/shear/bending compliance plus strain limiting.
**Lack.** `wu_cloth.c:89` multiplies every correction by `l->stiff` inside the loop, so effective stiffness depends
on iteration count and vertex order; damping has no `dt`; no compliance, no bending-angle constraint, no strain limit.
**CPU.** `alpha_tilde = alpha/h²`, `Δλ = (−C − alpha_tilde·λ)/(w₁+w₂+alpha_tilde)`; prefer 4–8 substeps × 1
iteration over 1 × 8 — substeps are what makes stiff fabric converge; bending as a dihedral constraint or 2-ring
distance at `alpha ≈ 1e-3`; final strain-limiting pass at 1.1× rest; preallocate the constraint array (today
`add_link` reallocs per link).
**Sources.** https://matthias-research.github.io/pages/publications/XPBD.pdf ·
https://www.cs.cmu.edu/~baraff/papers/sig98.pdf

### 45. Shape-matching soft clusters for squash and wobble — 4 d
**What.** Body parts that deform and recover — belly squashing on landing, backpack bulging on impact. No
connectivity or stiffness matrix needed: a point cloud per cluster and its rest shape, `gᵢ = R·qᵢ + c`,
`xᵢ += α(gᵢ − xᵢ)`, unconditionally stable for `α ≤ 1`.
**Lack.** One fixed LBS/DQS transform per vertex against a constant rest pose: nothing can hold a per-vertex
deviation that persists, rotates with the body and decays — which is exactly what wobble is.
**CPU.** Mass-weighted centroid; `A_pq = Σ mᵢ(xᵢ−c)(qᵢ−q₀)ᵀ`; `R` by 3×3 polar decomposition (Jacobi SVD or Müller's
10-iteration quaternion iteration); overlapping clusters share weights; drive α from vertical impulse.
**Sources.** https://matthias-research.github.io/pages/publications/MeshlessDeformations_SIG05.pdf

### 46. Rigid accessories with compliant straps — 4 d
**What.** Backpack, satchel, sword or charm as a 6-DOF body on a compliant strap, colliding with torso capsules and
ground, with angular inertia so it swings and settles.
**Lack.** `wu_sim` state is positions and velocities only: no orientation, no angular velocity, no inertia tensor, no
contact manifold. Anything parented to a bone is welded to it — which is why keyframed props read as weightless.
**CPU.** `quat q` + `ω`, diagonal `I⁻¹` for boxes; `q += ½h(0,ω)⊗q` then normalise; strap as spring-damper until
`k` exceeds ~1e4 N/m, then switch to an XPBD distance constraint (explicit springs are unstable past
`h < 2/√(k/m)`); OBB-vs-capsule closest point with friction and a 0.02 m speculative margin; sleep below thresholds.
**Sources.** https://matthias-research.github.io/pages/publications/PBDBodies.pdf ·
https://www.cs.cmu.edu/~baraff/sigcourse/notesd2.pdf

### 47. Cape and skirt panels bound to bone attachment rows — 5 d
**What.** Panels authored in bone-local UV space whose pinned rows follow shoulder or waist bones, kept inextensible
by unilateral long-range attachment constraints, kept out of the legs by capsule colliders and a skirt cone.
**Lack.** `cloth_init` builds a flat world-space grid and `cloth_pin` only sets `inv_mass = 0`: no vertex-to-bone
binding, no per-frame kinematic target, no body colliders. A cape is either static or stretches to the floor.
**CPU.** Recompute pinned rows by skinning the bind matrices each step and derive velocity from the delta; per free
particle precompute `d_max` to its nearest pinned particle and project back onto that sphere after the solve (one
unilateral pass kills global stretch); skirt = thigh/shin capsules plus a downward-growing cone clamp; re-project
pinned rows last so they never drift.
**Sources.** https://matthias-research.github.io/pages/publications/sca2012cloth.pdf ·
https://www.cs.ubc.ca/~rbridson/docs/cloth2003.pdf

### 48. Spatially varying wind with gust envelope and curl noise — 3 d
**What.** Wind sampled in space and time: mean direction, slow gust envelope, curl-noise turbulence over 1–4 m so a
hem and a collar see different air; force applied per triangle by projected area and relative velocity.
**Lack.** The only wind is `ps->e.wind`, one constant `V3` added to particle velocity, and there is **no noise
function anywhere in `src/`** — every simulated element gets an identical force every instant, which reads as
vibration, not wind.
**CPU.** Potential from 2–3 octaves of hash-based 3D value noise advected by `mean_wind·t`, then
`v = curl(ψ)` by six central differences — divergence-free, so cloth does not inflate and particles do not pool in
sinks; gust `0.5 + 0.5Σaᵢsin(2πfᵢt+φᵢ)` with irrational ratios (0.13/0.31/0.73 Hz) so it never visibly repeats;
triangle force `½ρC_dA·max(0, n·(v_wind − v_body))²·n` for flap-and-stall; evaluate at 30 Hz into a cache and lerp.
**Sources.** https://www.cs.ubc.ca/~rbridson/docs/bridson-siggraph2007-curlnoise.pdf ·
https://mrl.cs.nyu.edu/~perlin/paper445.pdf

### 49. Per-instance vegetation sway — 3 d
**What.** Grass, shrubs and trees bending in the same wind field, each instance with its own phase, more bend at
the tip than the root, leaf detail layered on the trunk bend.
**Lack.** `wu_scatter` produces `Instance{pos, rot, scale}` and nothing else: no animation state, no per-vertex
height attribute, no transform hook — and instancing one clip across a field makes every plant sway in lockstep.
**CPU.** Bake per-vertex height `h ∈ [0,1]`; `offset = A·h²·wind_dir` as a rotation about `cross(up, wind_dir)` by
`θ(h) = A·h²/L` so the base stays planted and normals rotate with the geometry; two summed modes (0.2–0.5 Hz whole
plant, 1.5–3 Hz tips); per-instance phase from a hash; leaf quads delayed 2–3 frames to fake gust propagation.
**Sources.** https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-16-vegetation-procedural-animation-and-shading-crysis ·
https://developer.nvidia.com/gpugems/gpugems3/part-i-geometry/chapter-6-gpu-generated-procedural-wind-animations-trees

### 50. Fixed-timestep loop with interpolation and determinism — 2 d
**What.** Step every secondary sim at fixed `h` decoupled from frame time, keep previous/current state for render
interpolation, cap steps against the death spiral, fix ordering and seeds so a re-run renders identically.
**Lack.** `wu_sim`, `cloth_step` and `anim_tick` all consume the frame's `dt` and store no previous state, so a
dropped frame changes a cloth's trajectory permanently, two renders of one frame disagree, and 24 vs 60 fps give
different apparent stiffness.
**CPU.** `acc += min(frame_dt, 0.25)`; `while (acc >= h && steps++ < 8) { swap(prev,curr); step(h); acc -= h; }`;
`alpha = acc/h`; render `lerp/slerp`; `h = 1/120` (1/240 for stiff straps); PCG32 seeded from a stable object id;
fixed constraint order, no pointer-order iteration, no `-ffast-math`; re-project pinned vertices after the lerp so a
moving cape root does not lag a frame.
**Sources.** https://gafferongames.com/post/fix_your_timestep/ · https://gafferongames.com/post/deterministic_lockstep/

---

## 51–60 · Physics-driven characters

### 51. Articulated ragdoll with a sequential-impulse solver — 9 d
**What.** 12–16 bodies with mass, inertia tensor, world orientation and angular velocity, tied by hinge/ball joints
and solved together with contacts by projected Gauss-Seidel: iterate rows, accumulate and clamp impulses, warm-start
from last frame, add Baumgarte bias, integrate `q += ½ω⊗q·dt` and renormalise.
**Lack.** `wu_sim` integrates points only (`sim_integrate`, `sim_collide_plane`, `sim_spring`). No orientation, no
inertia, no contact manifold between bodies, no joint rows — a limb cannot fall and be pulled back by its parent.
**CPU.** `Body { V3 p, v; quat q; V3 w; float inv_m; mat3 inv_I_world; }` rebuilt as `R·inv_I_body·Rᵀ`; contacts
from capsule-vs-heightfield/plane with up to 4 points; joint rows as 2×3/3×3 blocks packed flat; 8–12 PGS sweeps
with accumulated, warm-started impulses; islands sorted by body index for determinism.
**Sources.** https://box2d.org/files/ErinCatto_SequentialImpulses_GDC2006.pdf ·
https://animation.rwth-aachen.de/media/papers/2012-EG-STAR_Rigid_Body_Dynamics.pdf

### 52. Active ragdoll: per-bone physics/animation blend — 5 d
**What.** Every bone gets a physics weight: 0 plays the clip, 1 is fully simulated, in between blends the poses while
joint drives still pull toward the animated pose. Handoff must match pose *and* velocity or the limb pops.
**Lack.** `wu_anim` cross-fades two clips only: one pose provider, no per-bone weight, so a hit or stumble can only
be another whole clip.
**CPU.** `Pose { V3 pos[32]; quat rot[32]; float w[32]; }` from two providers, slerp/lerp by `w`, then feed the
blend back as PD targets; ramp `w` over 6–12 fixed steps; carry velocity by finite-differencing the last two poses.
**Sources.** https://github.khronos.org/Vulkan-Site/tutorial/latest/Advanced_glTF/Physics_Integration/04_ragdoll_handoff.html ·
https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-driven-animation-in-unreal-engine

### 53. Balance: COM, capture point, angular momentum — 6 d
**What.** Per step compute whole-body COM and velocity, the capture point `CP = com + v·√(h/g)`, the support polygon
from foot contacts, and a cascade that keeps CP inside it — ankle torque, then hip, then a step — with angular
momentum feedback so a spinning torso is countered instead of toppling.
**Lack.** A kinematic root has no mass distribution to sum, no support polygon, no COM velocity, and `wu_sim` has no
torque actuator at all, so "balance" cannot even be measured.
**CPU.** `M = Σmᵢ`, `com = Σmᵢpᵢ/M`, `com_vel` from the delta; contact points to a 2D convex hull (≤6 points);
point-in-polygon test on CP; error vector to the nearest edge drives `τ = k_p·e − k_d·com_vel`; escalate ankle →
hip → step; pure function of state, so a unit test can assert CP stays inside for a static stance.
**Sources.** https://www.cs.cmu.edu/~cga/legs/Pratt_Goswami_Humanoids2006.pdf ·
http://graphics.cs.cmu.edu/nsp/course/15-869/2012/papers/PhysicsAnimation_EG11.pdf

### 54. PD pose-tracking controllers with stable gains — 4 d
**What.** `τ = k_p(q_target − q) − k_d·qdot`, clamped to the joint's torque limit, with `k_p = Iωₙ²`,
`k_d = 2ζωₙI` derived from the joint's own inertia, gravity feedforward, and `ωₙ·dt ≤ 0.3` for stability.
**Lack.** Clip-driven joints write the angle directly: no actuator, no tracking error, no torque budget, no
timestep-dependent stability — every problem PD exists to solve is designed out.
**CPU.** Torque as an impulse `τ·dt` in the same fixed-step solver; per-joint `τ_max` from rig data; feedforward
`Σmᵢg·rᵢ`; for precision advance `(q, qdot)` with the closed-form second-order solution over `dt` instead of
explicit Euler, which stays exact when the sim runs at 120 Hz and the shot renders at 24–30.
**Sources.** https://www.cs.ucdavis.edu/~neff/papers/MIG10_DynamicPoseControl.pdf · https://arxiv.org/abs/1804.02717

### 55. Footstep planning and stepping reflexes — 7 d
**What.** Decide when and where to put a foot: proactive placement along the nav path by a Raibert rule
(`hip + v·T/2 + k(v − v_desired)`), and reactive stepping when the capture point leaves the support polygon, with
the target clamped to leg reach and committed at foot-off.
**Lack.** `wu_nav` produces a 2D A* path with no time, no footfalls and no support state; feet are wherever the clip
puts them, so nothing can name a world-space foothold or trigger "this push needs a step left".
**CPU.** `FootState {planted|swing, plant_point, swing_start_t, swing_end_t, target}`; sample the path at predicted
stance time; reactive target = `CP + margin·step_dir` with a shortened swing; commit at foot-off; solve with the 3D
two-bone IK; sine lift arc; evaluate at the fixed sim rate.
**Sources.** https://arongranberg.com/2016/12/footstep-planning-part-1/ · https://arxiv.org/abs/1912.06078

### 56. Procedural gait with world-space foot plant — 6 d
**What.** Gait from phase instead of a clip: hip/knee/ankle curves as functions of phase, a swing foot arcing between
two committed world plant points, a stance foot fixed in the world (zero sliding), pelvis bob and sway from double
support, and IK putting the planted foot on the actual terrain under slopes and stairs.
**Lack.** `Clip` holds at most 4 scalar channels (`y`, `rot_y`, `x`, `scale`, `MAX_KEYS 16`): no per-bone rotation
tracks, no phase, no world-space foot anchor — so any cycle slides with the root and cannot adapt to stairs.
**CPU.** Phase `p ∈ [0,1)`, right foot `p+0.5`; swing `lerp(plant_prev, plant_next, smoothstep) + up·lift·sin(πs)`;
stance = the plant point unchanged; pelvis `base − bob·cos(4πp)` and `A·sin(2πp)` sway; bilinear heightfield lookup
sets `plant.y` at plant time; `ik2`-equivalent 3D solve for the knee. Pure function of `(phase, plants, dt)`.
**Sources.** https://www.theorangeduck.com/page/inverse-kinematics-foot-locking ·
https://guillaumeblanc.github.io/ozz-animation/samples/foot_ik/

### 57. Get-up transitions from an arbitrary rest pose — 6 d
**What.** Recover to standing from prone/supine/either side: roll to prone, push up on hands, plant a knee, rise —
each stage a contact-consistent target pose with exit conditions on COM height and contact set.
**Lack.** Clips are fixed-length and start from a fixed pose; with no ragdoll there is no arbitrary rest pose to
recover from, which is why there is a fall clip and no way back.
**CPU.** State machine selected on entry by the torso up-vector and the sign of local x; each state is a PD target
pose plus scripted hand/foot plants; exit on COM thresholds; blend the final rise into idle over 0.3 s; bail back to
ragdoll if tracking error or foot slip exceeds limits.
**Sources.** http://profs.etsmtl.ca/sandrews/pdf/getup_SCA2022_preprint.pdf · https://arxiv.org/abs/2205.00307

### 58. Hit reactions: impulse response plus additive flinch — 4 d
**What.** On impact convert the contact impulse `J` at offset `r` into `dv = J/m` and `dω = I⁻¹(r × J)`, layer a
short procedural flinch (torso twist, head snap, arm guard) on top of the base pose, and decay it over 0.2–0.6 s.
Strong hits escalate the affected chain to partial ragdoll and recover.
**Lack.** A kinematic character has no mass and no contact point, so an impact cannot produce a response — the only
option is a full authored clip that cannot vary with where, from which direction, or how hard.
**CPU.** The contact solver already has `J` and `r`: record `{local_dir, magnitude, body_id}` on the first frame of
a new contact; 2–4 bone additive pose in the character's local frame; amplitude `clamp(|J|/m / v_ref)`; critically
damped envelope; escalate to `w = 1` on the chain past the fall threshold, ramp back at 0.3 s.
**Sources.** https://www.rose-hulman.edu/Class/csse/csse451/assignments/papers/yeomanms.pdf ·
http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter11_You_had_me_at_AAAAHHH_On_the_importance_of_reactions_in_game_AI.pdf

### 59. Character controller: capsule sweep with slopes and steps — 6 d
**What.** Sweep the character volume instead of teleporting: continuous ellipsoid-vs-triangle sweep, penetration
resolved by projecting velocity onto the contact plane and iterating the slide 3–4 times, step-up under knee height,
a slope limit separating walkable from wall, and ground snap on descents.
**Lack.** Movement is a root channel along a nav path: no capsule, no sweep, no contact query — and the renderer
keeps no reusable spatial index, so there is no geometry to sweep against even if a capsule existed.
**CPU.** Static BVH (or uniform grid) over scene triangles at load — the same structure the shadow/occlusion pass
wants; sweep in ellipsoid space (Fauerby): scale so the ellipsoid is a unit sphere, Möller–Trumbore plus a radius
test, earliest `t`, back off by epsilon, decompose and drop the normal component, repeat ≤4; step-up as a second
sweep from `p + up·step_h`; slope from `n.y` vs `cos(max_slope)`.
**Sources.** http://www.peroxide.dk/papers/collision/collision.pdf · https://arxiv.org/abs/1211.0059

### 60. Deterministic fixed-step replay for animation sync — 3 d
**What.** Advance all character simulation in fixed ticks decoupled from render, log
`{tick, inputs, impulses, seed}` so a shot re-simulates to the identical pose, plus the hygiene that makes it true:
fixed constraint order, no pointer-order iteration, no fast-math, single-threaded or deterministically partitioned,
state hash every N ticks.
**Lack.** `anim_tick` adds whatever `dt` the frame gives it — harmless while poses are functions of `t`, a bug the
moment a ragdoll exists. Nothing is logged, so the requirement has never been visible.
**CPU.** Accumulator with ≤4 substeps, remainder as `alpha`; binary event log `{u32 tick, u8 type, payload}`;
islands and rows sorted by index; hash positions/orientations/velocities every 64 ticks so divergence is caught in
the same run rather than in a re-render.
**Sources.** https://gafferongames.com/post/fix_your_timestep/ · https://gafferongames.com/post/networked_physics_2004/


---

## 61–70 · Stylized rendering

### 61. Banded cel ramp with per-band hue/saturation shift — 3 d
**What.** Replace continuous `N·L` with an authored 1D ramp: tone bands separated by hard thresholds, each band
carrying its own albedo multiplier so shadow bands shift *hue and saturation*, not just value (warm lit, cool
shadow), plus an optional "hot" specular band. Band count, threshold positions and colours are art parameters.
**Lack.** `wu_brdf` gives Lambert/GGX — continuous, monotone, one albedo. There is no band index, nowhere to store a
per-band tint, and no hand-placed terminator. Quantising *after* shading yields grey bands with wrong hues, because
the hue shift has to happen before energy is scaled.
**CPU.** 256-entry `float4` ramp LUT per material (rgb premultiplied by band albedo, a = band id); optional
half-lambert warp LUT before indexing; bilinear between entries so band edges are ~1 px soft; a separate subtractive
shadow tint below the first threshold so shadow hue is an artist colour, not zero.
**Sources.** https://danielilett.com/2019-06-08-tut2-2-cel-shading/ ·
https://prideout.net/blog/old/blog/index.html@tag=toon-shader.html

### 62. Two-family outlines: hull + depth/normal lines — 4 d
**What.** (a) Inverted hull: rasterise the mesh again with vertices pushed along normals and front faces culled,
width roughly constant in pixels; (b) image-space edge detection on linear depth and view normals, which catches
creases and interior contours where two same-valued surfaces meet and the hull produces nothing.
**Lack.** A PBR renderer produces radiance only: a silhouette against a same-valued background disappears, interior
creases are invisible because diffuse shading is continuous. `post_outline` exists but is only family (b) — there is
no hull pass and no per-material line width/colour.
**CPU.** Hull: `p' = p + n·(w·viewZ/projScale)` so width is in device pixels regardless of distance, reversed winding,
depth bias `+1e-4`, coverage written to a mask. Edges: 3×3 Sobel over linear-Z normalised by centre Z (view-invariant
threshold) plus a `1−cos` angle test on diagonally opposite normals; 3×3 max (dilate) so lines are never sub-pixel;
composite before `wu_post`.
**Sources.** https://github.com/Delt06/toon-rp/wiki/Inverted-Hull-Outline ·
https://www.cg.tuwien.ac.at/courses/Seminar/WS2007/comicstyle.pdf

### 63. Tonal-art-map hatching and cross-hatching — 5 d
**What.** Tone drawn with stroke textures: a stack of hatch layers (single direction, then two and three crossed)
blended by tone, so mid-tones get sparse parallel strokes and darks get dense cross-hatch, at near-constant screen
width, following surface direction.
**Lack.** Albedo and normal maps only: no tone-indexed texture stack, no layer interpolation by luminance, no stroke
space. Multiplying a hatch texture onto diffuse gives static lines that ignore tone; mips alone make stroke width die
and layers cross-dissolve.
**CPU.** 6 tone levels × 512² tileable stroke images generated in C by integrating a per-level direction field
(L levels at 30° spacing) along jittered 1D noise so ends taper, packed in one 8-bit atlas; runtime blend
`floor/ceil` by tone in *coverage* space (`1−(1−a)(1−b)`) rather than a linear lerp, with UV density from
`dUV/dworld` so stroke width is constant in screen space; per-face box projection avoids needing a chart packer.
**Sources.** https://gfx.cs.princeton.edu/proj/hatching/ · https://www.hhoppe.com/finetone.pdf

### 64. Screentone / halftone at fixed pitch and angle — 3 d
**What.** Shading value controls dot radius inside a fixed-pitch screen rotated to a fixed angle per ink channel, so
tone reads as printed/manga texture; posterise to 2–4 printable levels before generating the dot field.
**Lack.** `wu_post` has bloom, ACES and sRGB but no quantise-plus-pattern stage; error-diffusion dithering produces
noise, not a rotating screen. No screen angle, no cell-space lookup, no printable levels.
**CPU.** Rotate `(x,y)` by `θ_c`, `cell = floor(p/pitch)`, `f = frac(p/pitch) − 0.5`,
`r = √clamp(1−tone)·0.45`, `coverage = clamp((r − |f|)/w + 0.5, 0, 1)` gives analytic 1 px AA on dot edges without
supersampling; or an 8×8 Bayer matrix rotated once at init (two table reads). Restrict to the shadow/mid bands and
leave the lit band flat — that is what reads as printed rather than filtered.
**Sources.** https://blog.maximeheckel.com/posts/shades-of-halftone/ ·
https://www.cs.princeton.edu/courses/archive/fall00/cs426/lectures/dither/dither.pdf

### 65. Watercolor: Kubelka–Munk pigment, edge darkening, granulation — 7 d
**What.** Treat radiance as layered translucent pigment: glazes composited in absorbance space not additive light,
pigment accumulating at region boundaries (edge darkening), granulation from a paper height field, brush direction
from the structure tensor, optional quantisation to a hand-mixed palette.
**Lack.** `wu_brdf` and `wu_post` are radiometric — light adds, bloom blurs, ACES compresses. Watercolour is
subtractive and non-local: pigment density at a boundary is a function of the flow that deposited it, and mixing two
pigments is not a lerp of their sRGB colours. Any attempt degenerates into blur-plus-noise.
**CPU.** Sobel luminance → half-res structure tensor smoothed by separable boxes → orientation
`½atan2(2Jxy, Jxx−Jyy)`; warp colour and a 256² paper tile along the orientation; edge factor from
`|Sobel(blur(colour))|`; 256-entry sRGB↔K/S LUTs so glazes multiply in absorbance and convert back through
`(1−S)²/(2S)`; palette in Lab with error diffused only along the stroke orientation; joint-bilateral upsample guided
by depth so edges do not smear.
**Sources.** https://grail.cs.washington.edu/projects/watercolor/ ·
https://www.kyprianidis.com/p/tvcg2013/jkyprian-tvcg2013.pdf

### 66. Deformable stylized specular and masked rim light — 3 d
**What.** The highlight is a shape, not a lobe: project the half-vector into the tangent frame, warp it affinely
(rotate, elongate, offset), split into one or two islands, and clip the core to an artist colour. Rim is a separate
additive term masked by `(1−N·V)^p`, shadow state and material, so silhouettes glow on the dark side only.
**Lack.** GGX is a fixed analytic lobe with one roughness: no artist matrix to stretch/rotate/duplicate it, and
clipping only happens at tonemap. There is no rim channel at all — fresnel is specular reflectance tied to F0, and
cannot be masked by shadow state with its own colour.
**CPU.** `h = normalize(l+v)`, project to `(dot(h,t), dot(h,b))`, apply `R(θ)·diag(1/a_x,1/a_y)` plus an offset,
`spec = pow(saturate(1 − r/r0), e)` then run through a 2-entry specular ramp (inner/outer colour) instead of scaling
to white; a second lobe via `max()` for a split highlight. Rim:
`pow(1−saturate(dot(n,v)), rimPow)·step(0, shadow−0.5)·rimStrength` added into HDR before `wu_post` so bloom picks
it up. ~40 flops, tangent frame already needed for normal mapping.
**Sources.** https://wiki.teamfortress.com/wiki/Illustrative_Rendering_in_Team_Fortress_2 ·
http://ivizlab.sfu.ca/arya/Papers/IEEE/C%20G%20%26%20A/2003/July/Stylized%20Highlights%20for%20Cartoon%20Rendering.pdf

### 67. Two-axis toon ramp indexed by warped N·L and depth — 4 d
**What.** A 2D ramp: `u` is a *warped* `N·L` (the light direction itself is bent so the terminator falls where the
artist wants), `v` is normalised depth within the object or `N·V`. One material can then darken and cool toward the
far side, and each light gets its own band boundaries.
**Lack.** PBR shades from the true light vector and true distance: the terminator sits wherever the cosine puts it and
there is no second axis, so artistic tone shifts and per-light terminator displacement have nowhere to live.
**CPU.** 64×64 RGBA ramp tile in a 512² atlas per material per light; per-object `zMin/zMax` from the bounding
sphere; `u = warpLUT[(int)(0.5·ndl+0.5)·255]` (monotone remap so shadows can be pushed up or down independently of
light angle), `v = (viewZ − zMin)/(zMax − zMin)` optionally blended with `N·V`; multiply albedo, accumulate per light
in linear HDR, one shared ambient/rim term, then `wu_post`.
**Sources.** https://panthavma.com/articles/shading/toonshading/ ·
https://research.google/pubs/tweakable-light-and-shade-for-cartoon-animation/

### 68. Stylized shadows: inflate, tint, soften, abstract — 5 d
**What.** Treat the shadow map as an editable graphic: inflate (dilate so it reads past the caster), brightness
(lift toward a chosen tint instead of black), softness (controlled blur), abstraction (drop small features, quantise
the penumbra into flat steps). Variants: offset drop shadow, hatched shadow interiors.
**Lack.** The shadow term exists to attenuate light physically: penumbra follows light size and blocker distance,
shadow colour follows ambient, and small detail is preserved because it is "correct" — there is no
dilate/blur/quantise stage and no way to replace the shadow with a flat design colour.
**CPU.** Half-res mask → separable 1D max filter (monotone deque, radius ≤16) for inflation → two box passes for
softness → quantise to N levels and morphological open+close with a 3×3 element to delete thin features → quantise
again (this step is what makes shadows read as shapes) → `out = lerp(shadowTint, lit, m)` with a hue-shifted,
non-zero tint → optional hatching from the tonal art map at tone `1−m`; joint-bilateral upsample guided by full-res
depth to avoid halos.
**Sources.** https://gfx.cs.princeton.edu/pubs/DeCoro_2007_SS/index.php ·
https://gfx.cs.princeton.edu/pubs/DeCoro_2007_SS/styleshadows.pdf

### 69. Matcap (lit-sphere) shading — 1.5 d
**What.** Colour looked up from a painted sphere by the view-space normal's `xy`: an entire environment, material and
highlight shape encoded in one image, with zero lights evaluated.
**Lack.** `wu_shade` always integrates real lights against a BRDF; a matcap is by construction light-independent and
non-physical — painted gradients, deliberately misplaced highlights, a terminator that corresponds to no light. No
code path can produce it, and there is no normal-indexed image slot.
**CPU.** `nView = normalize(M_view3x3·n)`, `u = 0.5+0.5nView.x`, `v = 0.5−0.5nView.y`, bilinear into a 256² matcap
decoded once to linear float4; optional two-matcap blend for a cheap lit/unlit transition and a per-pixel tint for
palette variants; shares the G-buffer the outline pass already needs. Cheaper than any BRDF path.
**Sources.** https://threejs.org/docs/pages/MeshMatcapMaterial.html ·
https://www.sidefx.com/docs/houdini/nodes/vop/matcapshader.html

### 70. Filtering shading discontinuities (band-aware AA) — 4 d
**What.** Cel band edges are discontinuities in the *shading function*, not the geometry, so MSAA never sees them.
Correct handling needs analytic coverage from the screen-space derivative of the shading term, and adaptive
supersampling that averages **before** quantisation — averaging after quantisation reproduces the hard edge.
**Lack.** `wu_aa` was built for a smooth image (analytic coverage, FXAA, TAA); MSAA samples geometry, so a quantised
ramp still stair-steps along its terminator no matter how many geometry samples. There is no shaded-value buffer to
take derivatives from.
**CPU.** Write `N·L` to a half-res float buffer; for threshold `t_k`,
`coverage = clamp((t−t_k)/w + 0.5, 0, 1)` with `w = ½·max(|∂t/∂x|, |∂t/∂y|)` from cached neighbour taps — exactly
1 px of soft edge at any zoom, crisp when flat. Adaptive path: where `w` exceeds a threshold, run 4–8 jittered
sub-samples of the *shade function only* (no extra raster), average, then quantise once. Ink edges: 2–3 px signed
distance via a two-pass 3-4 chamfer transform, `coverage = clamp(0.5 − d, 0, 1)`.
**Sources.** http://www.numb3r23.net/2015/08/17/using-fwidth-for-distance-based-anti-aliasing/ ·
https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-22-fast-prefiltered-lines

---

## 71–80 · Material shading models

### 71. Kajiya–Kay strand specular — 1.5 d
**What.** A strand is a cylinder with tangent `T`: diffuse `K_d√(1−(T·L)²)` (the lit fraction of the cross-section),
specular `K_s·max(0, sin(T,L)sin(T,V) − cos(T,L)cos(T,V))^n`. No NDF, no Fresnel — the highlight is a band running
perpendicular to the strands that survives at grazing angles where a normal-based lobe collapses.
**Lack.** `wu_brdf` evaluates only functions of `N, L, V, H`, and nothing carries a tangent — hair, fur, brushed
fibre and grass all render as smooth plastic tubes with a round highlight.
**CPU.** `brdf_strand_spec(T, L, V, n)`; build `T` from UV derivatives or a mesh attribute, orthonormalise,
`s = pow(max(0, sinTL·sinTV − TdotL·TdotV), n)`; a per-material tangent-space direction plus a `strand` flag in the
material struct; ~40 lines and a debug AOV.
**Sources.** https://web.engr.oregonstate.edu/~mjb/cs519/Projects/Papers/HairRendering.pdf ·
https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-23-hair-animation-and-rendering-nalu-demo

### 72. Marschner R / TT / TRT fibre scattering — 3 d
**What.** `S = Σ_p M_p(θᵢ,θᵣ)·N_p(φᵢ,φᵣ)/cos²θ_d` for `p ∈ {R, TT, TRT}`: `M_p` a Gaussian in `θ_h` offset by a
per-lobe tilt (R toward the root, TRT away), `N_p` an azimuthal Fresnel series in `cos(nφ_d)` from the fibre's
Bessel coefficients, with TT/TRT attenuated by Beer–Lambert absorption through the fibre — which is what tints the
second highlight.
**Lack.** GGX+Lambert has exactly one lobe indexed by `N·H`. Marschner needs the angle between `H` and `T` split into
longitudinal and azimuthal components plus three lobes with separate widths, shifts and tints — so the white primary
+ coloured secondary pair cannot be produced at any roughness.
**CPU.** Three evaluations per hit: `θ_h = asin(clamp(dot(T,H)))`, Gaussian per lobe, a 4-term cosine series with
Bessel coefficients precomputed for η≈1.55, `exp(−σ_a·path)` for absorption; reuse `wu_shade`'s exp LUT; ~70 lines.
**Sources.** https://www.cs.cornell.edu/~srm/publications/SG03-hair.pdf ·
https://www.cs.cornell.edu/~srm/publications/SG03-hair-lr.pdf

### 73. Dual-lobe game hair (shifted tangents) — 1 d
**What.** Two Kajiya–Kay lobes against tangents displaced in the normal plane:
`T₁ = normalize(T + shift₁·N)`, `T₂ = normalize(T − shift₂·N)`. Primary white and tight, secondary tinted, wide, and
graded root-to-tip — the game-cheap approximation of Marschner's lobe separation.
**Lack.** One specular evaluation per hit, no tangent shift, no per-material secondary lobe, and no per-strand colour
to tint with.
**CPU.** One function called twice: `brdf_hair_lobe(T, N, L, V, shift, exp, tint)`; shift is 3 mad + 1 normalize;
`k1/k2/e1/e2/shift` from the material; gradient from vertex colour or `V`; self-shadowing as a 1D ramp
`pow(1−strand_t, k)` along the strand instead of a shadow map; ~50 lines.
**Sources.** https://blog.selfshadow.com/publications/s2016-shading-course/karis/s2016_pbs_epic_hair.pdf ·
https://docs.marmoset.co/docs/hair/

### 74. Pre-integrated skin plus separable screen-space SSS — 4 d
**What.** Two pieces. (a) Penner: diffuse over a curved surface from a 2D table
`D = LUT(N·L·0.5+0.5, curvature)`, so the terminator bends around the nose and ears. (b) Jimenez separable SSS:
blur only the diffuse irradiance with a 6-tap kernel from a diffusion profile
`R_d(r) = (e^{−r/d} + e^{−r/3d})/(8πdr)`, taps scaled by a thickness buffer.
**Lack.** `shade_wrap` is a scalar wrap of `N·L` and `shade_sss_tint` a back-light term gated on `N·L<0`: both are
per-point albedo hacks that never move light to neighbouring pixels, so a terminator stays a hard line and a thin
ear cannot transmit.
**CPU.** (a) Build the 128×64 table once at init (analytic cap integral or 512 cosine-weighted samples), sample
bilinearly. (b) Two 1D passes over the lit buffer with weights (0.0064, 0.0484, 0.187, 0.567, 1.99, 7.41)
normalised, rejecting taps whose depth delta exceeds a threshold. ~140 lines across `wu_brdf`/`wu_post`.
**Sources.** https://advances.realtimerendering.com/s2011/Penner%20-%20Pre-Integrated%20Skin%20Rendering%20(Siggraph%202011%20Advances%20in%20Real-Time%20Rendering%20Course).pptx ·
https://www.iryoku.com/separable-sss/downloads/Separable-Subsurface-Scattering.pdf

### 75. Cloth sheen as a microfacet lobe (Charlie) — 1 d
**What.** `D(h) = (2 + 1/m)·sin(θ_h)^{1/m}/(2π)` with `m = α²`, height-correlated visibility, and a Fresnel-free
`sheenColor·D·V` tint. Because `D` blows up near `θ_h = 90°`, the lobe is a broad soft halo that brightens at
grazing angles and at the silhouette — velvet versus satin by roughness.
**Lack.** `brdf_sheen(float ndotv, float roughness, float amount)` is a scalar rim function of `N·V` alone: no `L`
direction, no half-vector, no tint — it is not a BRDF, does not integrate correctly over the hemisphere, and cannot
respond to where the light is.
**CPU.** Replace with `brdf_sheen_charlie(h, n, l, v, α, tint)` returning a `V3`; `D` as above with `α ≥ 0.07` to
keep the exponent finite; subtract the sheen energy from the diffuse weight; keep the old rim term behind a
compatibility flag. ~30 lines.
**Sources.** https://blog.selfshadow.com/publications/s2017-shading-course/imageworks/s2017_pbs_imageworks_sheen.pdf ·
https://google.github.io/filament/Filament.md.html

### 76. Anisotropic GGX / Ward for brushed metal — 2 d
**What.** `D(h) = 1/(πα_tα_b)·1/((t·h/α_t)² + (b·h/α_b)² + (n·h)²)²` with `α_t = α/aspect`, `α_b = α·aspect` from a
2-channel map; Ward's exponential lobe as the alternative. The highlight stretches along the tangent — a long streak
for brushed aluminium, a dot for polished.
**Lack.** One roughness scalar means a rotationally symmetric NDF, so the highlight can only be round; there is no
tangent/bitangent pair in the hit record and no second roughness channel — "brushed" and "polished" differ only in
highlight size.
**CPU.** Extend the hit record with `T`, `B` from UV derivatives and the material with `roughness, anisotropy,
rotation`; evaluate `D` with `dot(T,H)`/`dot(B,H)`; keep the existing `G` and Fresnel; ~35 lines, pure evaluation since
a CPU ray tracer needs no importance sampling.
**Sources.** https://google.github.io/filament/Filament.md.html ·
https://blog.selfshadow.com/publications/s2012-shading-course/burley/s2012_pbs_disney_brdf_notes_v3.pdf

### 77. Thin-film iridescence (Airy reflectance) — 2.5 d
**What.** For film thickness `d` and indices `n_f` over `n_b`, interference gives
`R(λ) = (R₁₂ + R₂₃ + 2√(R₁₂R₂₃)cos2β)/(1 + R₁₂R₂₃ + 2√(R₁₂R₂₃)cos2β)` with `β = 2πn_fd·cosθ_t/λ`; integrated
against colour matching functions (or three wavelengths near 610/550/465 nm) it becomes a coloured Fresnel that
modulates `F0`, so the highlight itself shifts hue with view angle and thickness.
**Lack.** Fresnel is a scalar `F0` with a Schlick power — one float, one exponent, no wavelength. The specular path
has no spectral dimension, so no roughness or tint produces a view-dependent hue shift.
**CPU.** Precompute a 64×32 `V3` table indexed by `(cosθ, d ∈ [0,1200] nm)` at init (microseconds), sample
bilinearly per hit, multiply into the specular Fresnel; `d = 0` falls back to plain Fresnel.
**Sources.** https://hal.science/hal-01518344/document

### 78. Retro-reflective materials — 0.5 d
**What.** The minimal retroreflective microfacet model: evaluate any existing microfacet BSDF with the view direction
replaced by its reflection about the normal, `f_retro(wᵢ,wₒ) = f_base(wᵢ, reflect(wₒ,n))`, blended by a retro
weight. The substitute direction reverses the half-vector geometry, so the lobe peaks where `wₒ ≈ −wᵢ` — prismatic
sheeting, road paint, cat's eyes, hi-vis.
**Lack.** Every term is built on `H = normalize(L+V)`, which encodes one mirror bounce off a microsurface facing the
viewer. A retroreflector needs a second, opposing path; without it, sheeting falls back to diffuse plus a GGX
highlight that vanishes exactly where the real material flares.
**CPU.** One extra call to the existing specular evaluator with `V' = 2·dot(V,N)·N − V`, weighted by a retro mask,
added before diffuse, with `(1 − retro)` on the base lobe to keep energy sane; ~15 lines.
**Sources.** https://jcgt.org/published/0015/01/04/paper.pdf

### 79. Toon ramp-lit material path — 1 d
**What.** Replace the continuous `N·L` response with a ramp lookup — 256-entry authored LUT, or
`smoothstep(e₀, e₀+w, N·L)` for explicit band edges with softness `w` — plus a half-lambert wrap for the shadow side
and a thresholded Blinn highlight, `step(cut, pow(N·H, e))·mask`. X-Toon extends it to a 2D ramp indexed by an
artist depth parameter.
**Lack.** `shade_pixel`'s response is analytic and continuous: roughness and wrap change the slope but never create a
hard step. `wu_cartoon.c` is animation easing, not shading, and the material struct has no LUT handle — so the crisp
two-tone terminator that makes a blocky avatar read as authored cannot be expressed.
**CPU.** `wu_lut` already exists as a LUT container: add a toon mode that builds a 256-entry float ramp at load and
indexes it with `(int)(ndl·127.5+127.5)`; keep the ramp in the material so each character can have its own bands;
band-softness scalar for AA edges; force the specular through the same quantiser. ~40 lines plus one material field.
**Sources.** https://inria.hal.science/inria-00362888/document · https://inria.hal.science/inria-00362888v1

### 80. Parallax-corrected / height-mapped surface detail — 3 d
**What.** March the view ray in tangent space against a height field instead of sampling at the geometric hit:
`p = p₀ + t·(V_t.xy/−V_t.z)`, compare `p.z` to `H(uv)·scale`, stop at the first crossing, refine with 5 bisections.
Cone-step variants jump as far as the field provably allows. The corrected `uv` then feeds albedo, normal, shadow-ray
origin and AO — the last two are what a normal-map-only path gets wrong.
**Lack.** Material is evaluated at the geometric intersection, so detail is shading-only: normals tilt but geometry
never occludes itself, so bricks slide under the camera at grazing angles, contact shadows are missing, and the
silhouette stays flat.
**CPU.** Transform the ray into the tangent frame, 8–16 fixed steps scaled by `heightScale`, then 5 bisections; a
per-tile max-height pyramid lets whole blocks be skipped for near-log cost; use the corrected `uv` for all lookups and
offset the shadow-ray origin along `N`; ~120 lines.
**Sources.** https://advances.realtimerendering.com/s2006/Tatarchuk-POM.pdf ·
https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-18-relaxed-cone-stepping-relief-mapping


---

## 81–90 · Cinematic post and camera

### 81. Physically-based bloom (mip chain + Karis average) — 3 d
**What.** Bloom as a pyramid of progressively blurred, downsampled HDR levels recombined additively with a 9-tap
tent upsample; the bright-pass becomes a soft knee, and each downsample is weighted by `1/(1+luma)` so one firefly
pixel cannot strobe across mips. Energy is conserved across levels, so the glow width reads as lens scatter.
**Lack.** `post_process` does one Gaussian of a hard-thresholded copy and adds it back: the threshold clips highlight
gradients (banding, jaggies in darks), one radius gives a single glow width that looks like fog, and a box downsample
lets a 1000-nit pixel dominate a mip.
**CPU.** 6 half-float mips at 1/2…1/64; 13-tap Jimenez downsample with a Karis-weighted 2×2 pre-average; optional
clamp at 8× local mip max; 9-tap tent upsample additively into the coarser level in linear HDR; one composite before
tonemap with intensity in linear units. Row-major `float*`, no SIMD needed at 1080×1920 offline.
**Sources.** https://learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom ·
https://www.froyok.fr/blog/2021-12-ue4-custom-bloom/

### 82. Scatter-as-gather DOF with hexagonal bokeh — 5 d
**What.** Per-pixel circle of confusion from the thin-lens model and pixel depth, a tile-bounded max CoC so the
gather radius is finite, and a kernel whose samples lie inside the *aperture polygon* (6-bladed iris) rather than a
disc — hexagonal highlights, no onion ringing.
**Lack.** `wu_dof` exists but a basic post chain has no depth-aware blur or a fixed-radius Gaussian of the whole
frame: without per-pixel CoC the focal plane cannot stay sharp, and a disc gather silently bakes in a circular
aperture.
**CPU.** CoC = `aperture·focal·|z−focus|/(z·(focus−focal))·px_per_mm` clamped to max radius; 16×16 tile pass storing
max CoC (near/far separately, as UE does) to bound loops; a 64-sample golden-angle spiral precomputed once, each
sample clipped against six hexagon half-planes; half-res render with a joint-bilateral upsample guided by depth; the
foreground/background split so sharp background does not bleed over a near subject.
**Sources.** http://ivizlab.sfu.ca/papers/cgf2012.pdf · https://graphics.stanford.edu/papers/camera/

### 83. Motion-vector motion blur — 4 d
**What.** Post-reconstructed camera and object motion blur: per-pixel 2D velocity from reprojected world positions
at `t` and `t+shutter`, a per-tile max-velocity pass that bounds blur length, and a jittered gather along the
segment with a cubic reconstruction filter so the blur has a soft head and tail.
**Lack.** There is no motion blur at all: 24 fps-equivalent shutter feel is absent, and a naive fixed-8-tap line blur
strobes, bands, and explodes when a fast object crosses a slow tile (no per-tile clamp).
**CPU.** Store the previous view-projection; velocity `= (clip_prev·inv_clip_curr·pos − ndc)·0.5·shutter`, in pixels;
camera-only variant from depth reprojection (1 matrix multiply + divide). 16×16 tile neighbour-max; `n = clamp(len/2,
2, 32)` samples with a cubic weight dropping the endpoints; per-pixel blue-noise jitter converts banding into noise
for TAA to resolve.
**Sources.** https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-27-motion-blur-post-processing-effect ·
https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@14.0/manual/Post-Processing-Motion-Blur.html

### 84. TAA: jitter, reprojection, variance clipping, disocclusion — 6 d
**What.** Halton(2,3) sub-pixel jitter of the projection, reprojection of the resolved history through the previous
view-projection, variance clipping of the history sample in YCoCg to suppress ghosting, and depth/normal rejection on
disocclusion — a CPU-resolvable TAA at one sample per pixel per frame.
**Lack.** `wu_aa`'s TAA is a clamp-based history lerp: no view jitter, no reprojection, no variance clipping, no
disocclusion test — so a camera move smears and thin geometry still crawls.
**CPU.** Accumulate into a `float3` history; jitter projection `x/y` by `Halton(2,3)[frame%8] − 0.5` in NDC;
reconstruct world pos from depth + `inv VP`, clip with the previous VP; clip the history to the 3×3 neighbourhood mean
± `k·σ` in YCoCg (`k ≈ 1.25`), blend 0.9/0.1; reject when `|Δz|/z > 0.02` or `dot(n_prev,n_curr) < 0.9`; reset the
frame counter on a cut — `wu_cut` can flag it.
**Sources.** https://de45xmedrsdbp.cloudfront.net/Resources/files/TemporalAA_small-59732822.pdf ·
https://www.elopezr.com/temporal-aa-and-the-quest-for-the-holy-trail/

### 85. Edge-adaptive upscaling + contrast-adaptive sharpening — 5 d
**What.** Render below output resolution and reconstruct with an EASU-style 12-tap directional kernel that fits the
local gradient and re-evaluates along the edge, then CAS/RCAS sharpening clamped by the local min/max so it cannot
ring. With jitter, this becomes a temporal super-resolution.
**Lack.** Native-resolution rendering only: a pure CPU renderer can never hit a frame budget that way, and bilinear
upscaling softens exactly the edges that matter while unsharp masking amplifies the dither noise the grain pass added.
**CPU.** 12 bilinear taps in a 4×4 footprint, fit `(dx,dy)` from the taps, rotate the kernel along the gradient,
vary lobe length by local contrast, work in perceptual space; RCAS computes `c = (env−min)/(max−min)` over a 3×3 and
clamps the sharpened value to `[min,max]`. Time-boxed variant: Catmull-Rom + CAS.
**Sources.** https://gpuopen.com/manuals/fidelityfx_sdk/techniques/super-resolution-spatial/ ·
https://github.com/GPUOpen-Effects/FidelityFX-CAS

### 86. Scene-linear grading: AgX/ACES, CDL, tetrahedral 3D LUT — 6 d
**What.** Everything in scene-linear float until a chosen display transform (AgX — log2 encode, inset 3×3, sigmoid,
outset; or an ACES RRT+ODT fit; or Filmic), with ASC CDL (slope/offset/power) for shot matching, lift-gamma-gain as
the gamma-space equivalent, and a 33³ `.cube` applied by *tetrahedral* interpolation.
**Lack.** A per-channel Reinhard plus per-channel gamma desaturates and hue-shifts highlights — the failure AgX was
built to fix — with no way to match two shots; and a 3D LUT sampled trilinearly shows seams and hue twists in
saturated regions.
**CPU.** Exposure and white balance first; CDL `out = pow(clamp(in·slope + offset), power)` before the display
transform; AgX as its 6-step chain with `base contrast`/`punchy` parameter sets; `.cube` parsed into `float3[33³]` and
sampled by the 6-case tetrahedral split (4 corner weights, one add chain) — ~40 lines, removes trilinear's diagonal
error. We already ship `post_aces`, so this is an addition rather than a replacement.
**Sources.** https://docs.blender.org/manual/en/4.5/render/color_management.html · https://github.com/sobotka/AgX

### 87. Film grain plus blue-noise dithering — 3 d
**What.** Two separate mechanisms: **dither**, a TPDF or blue-noise offset of ±1 LSB immediately before 8-bit
quantisation, which randomises rounding and destroys contour banding in smooth gradients; and **grain**,
signal-dependent noise modelled on silver-halide clumping — amplitude falling with `√luma`, temporally decorrelated,
applied *before* the display transform so it interacts with the tonemap.
**Lack.** `post_encode` rounds float to `uint8` with no dither, so every smooth falloff (vignette, bloom, flare, fog)
prints as concentric rings — the single most common amateur tell in an 8-bit deliverable. And uniform fixed-amplitude
white noise is not grain: invisible in highlights, destructive in shadows.
**CPU.** 64×64 blue-noise tile generated at startup (void-and-cluster or an expanded Bayer high-pass), offset per
channel by `(noise−0.5)/255` in display space right before the `uint8` write, plus a 0.5 LSB TPDF term for 10-bit
intermediates. Grain: hash the coord with a frame-seeded wang hash, scale by `amount·(1 − 0.7·luma)`, add in linear
before the transform, animate the seed at 24 Hz rather than the render rate. Verify survival through H.264 with a
flat-field frame at 3–5% amplitude.
**Sources.** https://bartwronski.com/2016/10/30/dithering-part-three-real-world-2d-quantization-dithering/ ·
https://aomediacodec.github.io/av1-spec/

### 88. Radial lens model: lateral + axial CA, cos⁴ vignette — 3 d
**What.** Lateral CA: magnification differs per wavelength, so R/G/B sample at slightly different radial scales
(error growing ~`r³`), fringing toward the edges. Axial CA: focus differs per wavelength, so the fringe follows
*defocus*, not radius — out-of-focus highlights get green/magenta edges. Natural vignetting: `cos⁴θ` off-axis
irradiance, not a hand-authored ramp.
**Lack.** `post_caustic`/`post_lens_flare` exist but there is no lens model: no per-channel scale, no axial term, and
the vignette (in the Python finish path) is a fixed radial `1 − 0.34r^2.4` about the frame centre multiplied in
display space, which flattens corner contrast instead of darkening in linear light.
**CPU.** One pass, three bilinear taps in linear light: `uv_r = c + (uv−c)(1+k₁r²)`, `uv_b = (1−k₁r²)` with
`k₁ ≈ 1e-3…5e-3`; axial term scales each channel by its CoC (reuse the DOF CoC buffer) so only defocused regions
fringe; vignette `cos⁴(atan(r·tan(fov/2)))` optionally with a mechanical `1/(1+k r²)²`, applied in linear before the
display transform; fade all terms to zero at the frame border to avoid out-of-image sampling.
**Sources.** https://en.wikipedia.org/wiki/Chromatic_aberration · https://en.wikipedia.org/wiki/Vignetting

### 89. Handheld shake as layered rotational noise — 2 d
**What.** Procedural handheld motion from several octaves of smooth noise at 0.3–3 Hz body sway plus 5–12 Hz
micro-tremor, applied dominantly to yaw/pitch/roll with tiny translation, plus an independent slow breathing
frequency; amplitude in degrees, per-shot seed so takes differ but reproduce.
**Lack.** Either a locked-off camera (which reads as CG instantly in a vertical short) or a sine/random per-frame
offset — which produces artificial vibration and, worse, translation-driven parallax that makes near objects swim.
Real handheld shake is rotation-dominated.
**CPU.** 3D value noise with a wang-hash lattice and quintic fade; 5 octaves at 0.4/1.1/2.6/6.0/11.0 Hz with
amplitudes 0.10/0.06/0.03/0.012/0.005 degrees, separate seeds per axis so the axes decorrelate; apply as an
axis-angle quaternion post-multiplied onto `wu_camera`'s view rotation with translation < 2 cm; evaluate at absolute
time so amplitude is framerate-independent; a settle envelope so a cut lands with a decaying 0.3 s impulse.
**Sources.** https://docs.unity3d.com/Packages/com.unity.cinemachine@2.9/manual/CinemachineNoiseProfiles.html ·
https://en.wikipedia.org/wiki/Perlin_noise

### 90. Image-driven lens flare with ghosts, streak and dirt — 4 d
**What.** A flare driven by the rendered image rather than hand-placed sprites: soft-knee bright-pass, ghost samples
along the vector from source through centre (mirrored, per-ghost chromatic scale), an anamorphic streak from a wide
horizontal blur, and a dirt layer multiplied against the bright-pass — so the flare disappears automatically when the
light is occluded.
**Lack.** `post_lens_flare` already thresholds and mirrors ghosts (measured: 1 source, opposite ghost 30 → 75), but
it has no chromatic ghost scale, no anamorphic streak and no dirt, so bright practicals read as pasted-on.
**CPU.** Bright-pass with `t = k(x−knee)²` for `x > knee`, downsample to 1/4; 4–6 ghosts sampled at
`uv + (centre−uv)·g·2` with a per-channel scale and radial falloff; streak as a separable 1/8-width horizontal
Gaussian on the thresholded buffer, tinted; dirt as `0.2 + 0.8·fbm(uv·6)` or a loaded PNG in linear; add a
depth-aware gate from `wu_depth` so flares behind near geometry are killed. Occlusion is free because the source is
the image.
**Sources.** https://john-chapman.github.io/2017/11/05/pseudo-lens-flare.html ·
https://cseweb.ucsd.edu/~ravir/dirtylens.pdf

---

## 91–100 · Anime and 2D-hybrid craft

### 91. Hit-locked impact frames — 1.5 d
**What.** One to four frames at the moment of contact replaced by a deliberately off-model image: luma threshold to
pure black/white, two-colour duotone, invert, or a strike overlay along the attack vector. It reads because the
transient channel fires on the onset discontinuity; the frame is barely legible when played, which is what makes it
register as shock. Working rules: on the contact frame, never anticipation; 1–3 frames at 24 fps (41–125 ms); at most
once per ~10 s.
**Lack.** `PostParams` is one struct applied uniformly for the whole run and `post_process` takes no frame index, no
beat and no hit. There is no visual event track, and the animation system has no contact callback — nowhere to say
"frame 271 is a hit".
**CPU.** `typedef struct { int frame, hold, kind; float amount; } FxEvent;` plus
`fx_impact(float *rgb, int w, int h, int kind, float amt)` on the same linear buffer immediately after ACES and
before lens: kind 0 = threshold (`t ≈ 0.45` reads well on an ACES image), 1 = invert, 2 = duotone remap of the
lit/unlit split. ~10 flops/px at 410k px, well under a millisecond, no extra allocation. The hold is free — the same
buffer writes to consecutive frames — and must be keyed to the same frame as the sound transient.
**Sources.** https://blog.sakugabooru.com/glossary/impact-frames/ · https://gwern.net/doc/anime/2024-tai.pdf

### 92. Smear frames: velocity-extruded prisms — 3 d
**What.** One distorted drawing stands in for the fastest segment between poses: either the elongated inbetween (form
stretched along its path) or the smear trail (streaks extending off the silhouette). It works because a 2-frame
displacement of 40+ px at 24 fps strobes — the eye cannot bind the poses — and a continuous smeared form bridges it.
The smear follows screen-space motion and appears only near peak speed.
**Lack.** `wu_raster` draws each triangle from its current world matrix only: no previous-pose cache, so there is no
pair of positions to extrude between. `wu_vis`/OIT handles premultiplied transparency but there is no trail path, and
post cannot fabricate it because the beauty buffer carries no object id or motion vectors — a whole-frame blur would
smear the background too.
**CPU.** Keep `M4 prev_world` per node, refreshed after each frame, plus `int smear_frames` on the clip. On a flagged
frame, emit a 6-vertex prism per triangle from `prev_world` to `world`, projected with the same camera, filled with
the mesh's flat colour at alpha ramped 0.85 → 0.15, depth-tested with z-write off: a 900-tri character costs 1800
tris for exactly one frame. Cheaper variant: one tapered quad per limb in the silhouette colour, reading as a
dry-brush streak. Timing: the frame before contact, the two after a launch, never on a hold.
**Sources.** https://en.wikipedia.org/wiki/Smear_frame · https://canmom.art/animation/smears

### 93. Volume-preserving squash and stretch along the motion axis — 2 d
**What.** The body compresses at contact and elongates during acceleration, preserving volume, applied along the path
of action rather than world Y: a punch stretches the arm along the punch vector, a landing squashes the torso along
the ground normal. It converts a rigid transform into evidence of force.
**Lack.** `squash_stretch()` exists in `wu_cartoon.c:61` and is **correct, but nothing outside `wu_tests.c` calls
it** — verified. Rig transforms are node scale/rotation with uniform scale, no velocity channel reaches
`draw_mesh`, no contact pivot exists, and applying it as object scale would stretch along the local axis and scale
away from the origin rather than the contact point.
**CPU.** Per-vertex inside `draw_mesh`, before the world matrix: build `R` from the motion axis to the mesh up axis,
then `p' = pivot + R·diag(1/√s_y, s_y, 1/√s_y)·Rᵀ·(p − pivot)` with `s_y` clamped to [0.75, 1.35]; `pivot` is the
contact point in mesh space (foot, fist) from the clip — using the bone origin makes a landing look like sinking
through the floor. Timing per action: 2–3 frames stretch on launch, 1–2 squash on contact, 3–4 frames spring settle.
**Sources.** http://graphics.cs.cmu.edu/nsp/course/15-464/Fall05/papers/lasseter.pdf ·
https://education.siggraph.org/static/HyperGraph/animation/character_animation/principles/squash_and_stretch.htm

### 94. Speed lines and focus lines as a vector layer — 2.5 d
**What.** Two devices with different jobs: speed lines are parallel streaks behind a moving object encoding direction
and velocity; focus lines radiate from the frame edges toward a point and read as attention or pressure. Both leave
the figure untouched, which is why they are cheap and instant.
**Lack.** There is no 2D vector layer: `wu_raster` fills shaded triangles from 3D, `post_outline` is an edge
detector, and the only 2D drawing path is the Anton caption blitter. Nothing can emit an arbitrary tapered line quad
with per-frame jitter or mask lines against the character.
**CPU.** `fx_lines(Frame *f, const LineFx *p)` with
`{mode, vx, vy, count, width, jitter, seed, depth_mask}`: focus mode picks a start on an ellipse outside the frame and
an end at 8–20% of frame height from the projected focus point, tapering to 1 px with coverage AA at alpha 0.55–0.9;
speed mode draws parallel to screen velocity, spaced by `hash_u32(frame*1973u + seed)` jitter so no two drawings
repeat. 150–250 lines × ~200 px is 30–50k blended pixels — cheaper than one 3D pass. Skip any pixel whose `zb` is
nearer than the subject's, so lines never paint over the character. Redraw every 3 frames on threes.
**Sources.** https://www.japanesewithanime.com/2020/04/background-effects.html ·
https://en.wikipedia.org/wiki/Motion_lines

### 95. Exposure-sheet retimer: per-layer ones/twos/threes — 3 d
**What.** The dope sheet decides, per layer, how many frames each drawing is held. Anime runs dialogue and walks on
twos and reserves ones for the cuts that must read as explosive; mixing rates inside one shot is the technique,
because a character on threes against a camera on ones is what reads as hand-made rather than as low frame rate.
**Lack.** `hold_time()` exists (`wu_cartoon.c:49`) but is a single global hold, only the tests call it, the spec
carries one `fps`, there is no per-layer override and no drawing cache — so holding costs the same as animating, and
the encoder writes every frame with no way to render 225 drawings and expose them over 912 frames.
**CPU.** `typedef struct { int layer, hold, offset; } ExposureTrack;` and
`int cell_for(int layer, int frame)` returning `(frame − offset)/hold`; quantise the pose clock **per layer** before
evaluating the rig, so hair can run on ones while the body holds. Cache the resolved pose (or the `(layer, drawing)`
pair) into an LRU of packed frames — 1.2 MB each at 854×480, so 32 frames is ~40 MB — and a held drawing is a memcpy
rather than a re-render. Then expose: write each unique drawing N times, or emit a dope-sheet sidecar.
**Sources.** https://en.wikipedia.org/wiki/Traditional_animation · https://en.wikipedia.org/wiki/Limited_animation

### 96. Layer comp: premultiplied RGBA AOV stack — 4 d
**What.** The shot is assembled from separate images — character, background, foreground occluders, effects — each
with its own alpha, depth and grade, combined with the over operator. Per-layer control is the point: the background
can be defocused and desaturated while the character stays crisp and rim-lit, which is how a composited frame reads
as photographed.
**Lack.** `Frame` holds exactly one `rgb`, one `zb` and one `nbuf`; `post_process` takes one buffer and one
`PostParams`, so every pixel gets the same tonemap, vignette and bloom threshold. OIT accumulates premultiplied but
resolves into that single frame, so it is not a layer stack; `exr_write_passes` emits `B,G,NX,NY,NZ,R,Z` with no id
or motion channel; and there is no over-composite in C at all — the layered matching lives in the Python plate
pipeline, outside the engine.
**CPU.** `typedef struct { float *rgba; float *z; int w, h; uint32_t id; } Layer;` at 854×480 is 6.5 MB each (five
layers, 33 MB); render each with the existing draw path, then `comp_over` premultiplied
`dst = src + dst(1−a)` — 4 mul-add per pixel, sub-millisecond. Per-layer ops before the over: lift/gamma/gain as a
3×4 matrix, `wu_blur` defocus with radius from the layer's `z`, opacity, `z`-sort for interleaved occluders. Emit the
same buffers as AOVs so a grade can be redone without a re-render.
**Sources.** https://keithp.com/~keithp/porterduff/p253-porter.pdf ·
https://docs.blender.org/manual/en/latest/render/layers/passes.html

### 97. 2.5D matte cards with camera-projected parallax — 4 d
**What.** Painted backgrounds projected onto a few planes at different depths, so a camera move produces parallax
instead of a sliding backdrop: near cards translate fast, far cards barely move, and occluders in front of the
character are just nearer cards. Parallax is the strongest depth cue after occlusion — a flat plate behind a moving
character reads as a sticker no matter how well it is lit.
**Lack.** `wu_shade` is flat-colour only: there is no texture sampling anywhere in the raster or shading path and no
image loader except the PPM writer, so the engine can only make geometry, never paint it cheaply. The finish path
composites a single flat plate with no per-pixel depth and cannot parallax at all.
**CPU.** `typedef struct { V3 c[4]; float *tex; int tw, th; float zmin, zmax; } Card;` with bilinear sampling in the
shade path; for each corner store the projector camera's view-projection UV so the card carries perspective-correct
mapping rather than a stretched rectangle; rasterise two triangles through the normal pipeline with `zb` test, so
cards occlude correctly and the existing DOF and fog read them for free. A PPM P6 loader is ~40 lines and matches what
the engine already writes; TGA later for alpha plates. Parallax then needs no code — it falls out of camera
translation and per-card depth.
**Sources.** https://en.wikipedia.org/wiki/Multiplane_camera · https://en.wikipedia.org/wiki/Matte_painting

### 98. Screen-space reflection with stylised vertical smear — 3 d
**What.** Glossy floors reflect by tracing the depth buffer rather than rendering the scene twice. The stylised
version is not a mirror: the reflection is stretched vertically 1.5–3× and faded with distance, which is how
hand-painted wet asphalt is drawn, and the stretch hides missing information at grazing angles. It anchors the
character to the ground — contact shadows say where the feet are, reflections say what the ground is made of.
**Lack.** No reflection pass and no ray marcher: `post_contact_shadow` and `post_outline` read `zb` only for local
neighbourhood tests, never along a ray; there is one camera and one `zb`, so no second view to mirror; and the finish
path works on 8-bit frames with no depth at all. A planar mirror would need a second scene render — the expensive
wrong answer at this engine's cost.
**CPU.** March in view space with McGuire–Mara perspective-correct DDA against `zb`: 16–24 iterations with a thickness
test, accept the first hit, reject on sky or off-frame. Gate candidates cheaply first (`n.y > 0.9`, `z` within the
floor band) — typically 25–35% of the frame, so ~120k px × 20 steps ≈ 2.4M fetches, tens of milliseconds, comfortable
for frames that already cost seconds. Then stretch `y` at the hit, attenuate by `1/(1+k·dx)`, and jitter ±2 px from
`hash_u32(x, y, frame)` so the reflection has the broken edge of a painted puddle.
**Sources.** https://jcgt.org/published/0003/04/04/paper.pdf

### 99. Hit-locked chromatic split and hue slam — 1 d
**What.** On contact, 2–4 frames get a per-channel radial displacement several times the normal lens value plus a
channel gain push (R up, B down) and a saturation slam, decaying back over the hold. The physical read is a lens
pushed past its correction; the perceptual point is a colour transient on the same frame as the sound transient —
two channels agreeing on one instant is what makes a hit feel like a hit.
**Lack.** `PostParams` carries a static `ca` scalar applied after the tonemap with no per-frame curve and no event
source, so the little-and-then-huge pattern cannot be expressed. There is no linear-light channel gain stage either,
and gains applied after ACES compress rather than slam — reading as a tint, not a flash.
**CPU.** `FxEvent{frame, hold, kind=CHROMA, amount}`; **before** ACES apply per-channel gains
(`R *= 1 + 0.6a`, `B *= 1 − 0.35a`) so the highlight shoulder absorbs the push instead of clipping; then the radial
resample with `R` at `r(1+0.006a)` and `B` at `r(1−0.006a)`, green untouched; decay `a` as `1 − (i/hold)²` so the
last frame is nearly clean. Same cost as the existing lens pass plus 3 multiplies per pixel. Keep the permanent lens
`ca` low and let hit frames carry the 3–5× spike, or every frame looks like cheap anamorphic emulation.
**Sources.** https://en.wikipedia.org/wiki/Chromatic_aberration ·
https://www.cipaheritagedocumentation.org/wp-content/uploads/2018/12/Kaufmann-Ladst%C3%A4dter-Elimination-of-color-fringes-in-digital-photographs-caused-by-lateral-chromatic-aberration.pdf

### 100. Vertical matte: animated aspect window plus subject-anchored vignette — 1.5 d
**What.** Instead of one fixed ratio, an aspect track: bars that grow or retreat over 6–10 frames between beats, a
4:5 or 1:1 window inside the 9:16 canvas, full-bleed for the drop. The matte edge is a hard luminance boundary that
stops the eye drifting out of frame, and a ratio change reads as a scale or genre signal before content is parsed.
Paired with a vignette whose ellipse is centred on the *subject*, so darkness falls on dead space rather than the
face when the subject sits on a third.
**Lack.** The finish path hard-disables bars on tall frames —
`bar = int(max(0, (h - w / 2.39) / 2)) if w > h else 0` — with a comment saying cinema bars are for landscape
(verified, `wubu3d.py:1922`). So a vertical short can never use the matte as a device, the C post path has no bar
stage at all, and the vignette is a fixed radial about the frame centre, which is exactly wrong for 9:16.
**CPU.** `MatteParams { float aspect, soft, anim; V2 vig_centre; float vig_radius; }` resolved per frame from a beat
track, applied inside `post_process` after tonemap and before captions. Bars: `bar = (h − w/aspect)/2` with a 1–2 px
ramp for softness, held constant for the duration of a beat — a matte that breathes every frame reads as a bug.
Vignette: elliptical distance from the projected subject point, `1 − k·d²` (no sqrt if squared), radius scaled by the
subject's pixel height so a close-up and a wide shot get the same relative weight. ~6 flops per pixel, no allocation;
the caption blitter already draws after the bar stage, so the ordering is correct — it just has to move into C and
lose the landscape-only guard.

**Sources.** https://en.wikipedia.org/wiki/Letterboxing_(filming) · https://en.wikipedia.org/wiki/Vignetting

---

## What this list is not

- **Not a schedule.** The day estimates are for someone who knows the engine; 100 items at these numbers is roughly
  two person-years, and the ranked twelve at the top is the part that changes how the films look.
- **Not exhaustive.** Ten tracks covered ten domains; audio, physics authoring tools, LOD/streaming, networking and
  tooling were out of scope by instruction.
- **Not a licence to skip the gate.** Every item here is a claim that we lack something. Before implementing one,
  grep `docs/ENGINE_INVENTORY.md` and the headers: three times on this project a "missing" feature already existed
  under another name (OIT, depth of field, dual-quaternion skinning), and the fourth time it will too.

*Citation check: `python3 tools/verify_sources.py docs/RESEARCH_100.md` — every URL above must answer with a live
HTTP status before this document is considered finished.*
