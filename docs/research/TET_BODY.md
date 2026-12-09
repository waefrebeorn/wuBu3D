# Tet body (F17-proper volumetric) — design derivation

The one NeDO form not yet built: volumetric tetrahedral elastic bodies
(project page: 5,863 Stable Neo-Hookean tets, E=100 kPa, dt=1/300 s in the
WebGPU demo). Our `volume_keep` is the surface form (divergence theorem
over cloth cells); this is the proper tet form.

Sources (researched 2026-12-08):
- Mller, Macklin, Kim, Jeschke, Kim (2019), "A Constraint-based Formulation
  of Stable Neo-Hookean Materials" (mmacklin.com/neohookean.pdf): the
  Neo-Hookean energy split into two compliant XPBD constraints per tet —
  hydrostatic (volume) and deviatoric (shape) — solved local Gauss-Seidel.
- Macklin et al. (2016), XPBD: compliance alpha-tilde = alpha/dt^2 gives
  iteration-count-independent stiffness.

## Model

Particles on a regular lattice (nx*ny*nz), each cell split into 5 tets
(alternating parity to avoid bias) or 6 tets. Per tet: rest positions
X0..X3, Dm = [X1-X0 X2-X3... ] (3x3 edge matrix), DmInv, rest volume V0,
mass split 1/4 per tet corner.

Per solve, per tet:
- Ds = [x1-x0 x2-x0 x3-x0]; F = Ds * DmInv.
- Hydrostatic: C_v = det(F) - 1. Gradient wrt corners from cofactor rows:
  dC/dx1 = (column-1 cofactors)/V0-scaled... (standard: grad_xi det(F) =
  DmInv^T * cof(col i)); implemented via cofactor matrix of Ds times DmInv^T.
- Deviatoric: C_d = ||F||_F^2 / det(F)^(2/3) - 3 (isochoric, >= 0 by AM>=GM,
  zero iff pure rotation+uniform scale). Gradient from dC/dF contracted
  with DmInv^T rows.
- XPBD update per constraint: dlambda = (-C - alpha_tilde*lambda) /
  (sum w_i |grad_i|^2 + alpha_tilde); dx_i = w_i grad_i dlambda; compliance
  from Lame: alpha_v = 1/(bulk) hydrostatic, alpha_d = 1/(2*mu + ...) per
  Mller eq. (hydrostatic alpha ~ 1/(kappa*V0) scaled, deviatoric ~ 1/(2 mu V0))
  — constants folded into one `mu`, `lambda` pair on the body, documented.

Ground truncation interleaved per iteration (same as cloth), plus a
`ground_y` plane. Fixed dt substeps caller-side (1/300 recommended, tests
use it too).

## API (src/wu_tet.h/.c, new module)

```c
typedef struct { V3 x, prev; float inv_mass; } TetParticle; (reuse ClothPoint shape? separate for clarity)
typedef struct { int v[4]; float rest_vol; float dminv[9]; } Tet;
typedef struct TetBody {
    TetParticle *p; int n;
    Tet *t; int nt;
    float mu, lambda; float ground_y; int ground_on;
    /* XPBD lambda state per tet per constraint */
    float *lam_v, *lam_d;
} TetBody;
int  tet_body_init(TetBody *b, int nx, int ny, int nz, float spacing, float mu, float lambda);
void tet_body_step(TetBody *b, float dt, V3 gravity, float damping, int iters);
int  tet_to_mesh(const TetBody *b, Mesh *m, uint8_t r, uint8_t g, uint8_t b); /* boundary faces */
void tet_body_free(TetBody *b);
```

Boundary faces: faces (triples) occurring exactly once across tets, oriented
outward by rest-volume sign; emitted as double-sided quads? Mesh is quads —
emit each boundary triangle as a degenerate quad (D,C,C pattern avoided:
riffle via splitting is ugly) — instead emit triangles as quads with the
fourth vertex = third (zero-area half) -- rasteriser handles degenerate
half? Safer: two triangles per quad slot is wrong. Check mesh/raster: many
meshes already emit triangle pairs as quads (mk_rbox faces are quads).
Pragmatic: emit boundary face as quad (a,b,c,c) and verify visually in the
probe render; if degenerate half breaks, switch to emitting pairs.

## Tests (wu_tests_tet, wired like cloth_3)

1. Drop: 3x3x3 block from y=2 onto ground plane y=0, mu=50, lambda=200,
   dt=1/300, 240 steps: all finite; min y >= -1e-4 (no tunneling); final
   block roughly rests (centroid y in [0.3, 1.5] spacing units... assert
   bounded), total volume within 15% of rest after settling vs a
   no-hydrostatic control squashes far more (negative control that can fail).
2. Squash: press top layer down kinematically (pin top row y -= 0.5):
   middle layer bulges (max lateral spread > rest spread) — volume
   preservation signature.
3. Inverted tet guard: violently invert one tet (swap two corners): solver
   returns finite positions within 300 steps (det sign handling: clamp
   det(F) gradient when det <= 0 by using |det| in deviatoric only).

## Sequencing

Module + tests first (no renderer integration), suite green, publish; mesh
emission second with a probe render eyeballed; film staging third (done --
`toon_tet.c` prop, `make tet_film_gate`, PASS); a shot field to author the prop
is the remaining plumbing.


## Equations (Macklin & Muller 2021, fetched 2026-12-08)

Energy density (Eq. 1):
  Psi_Neo = (lambda/2)(det F - 1)^2 + (mu/2)(tr(F^T F) - 3)
Constraint form (rest-stable, Smith et al. gamma):
  C_H = det(F) - gamma,  gamma = 1 + mu/lambda
  C_D = sqrt(tr(F^T F))
Compliances (per tet, volume-scaled):
  alpha_D = 1/(mu * V_tet),  alpha_H = 1/(lambda * V_tet)
XPBD solve per constraint (local Gauss-Seidel):
  alpha_tilde = alpha / h^2
  dlambda = (-C - alpha_tilde * lambda) / (sum_i w_i |grad_i C|^2 + alpha_tilde)
  dx_i = w_i * grad_i C * dlambda
Gradients via F = Ds * DmInv (Ds = deformed edge matrix):
  dC_H/dDs = cof(Ds) * DmInv^T            (cofactor matrix of Ds)
  dC_D/dDs = (F / ||F||_F) * DmInv^T
  corner 0 gradient = -(g1+g2+g3), corners 1..3 = columns of dC/dDs.
Incompressible limit: lambda -> inf behaves (gamma -> 1, alpha_H -> 0 hard constraint).


## Scale benchmark (tools/tet_scale.c, added 2026-12-08)

Same workload class as NeDO-strix's "Volumetric 6K tets (15 it) = 1.722 ms"
(Radeon 8060S, WMMA, measured 2026-12-08), measured on the CPU:

| body | tets | iters/step | ms/step | tet-iters/s | volume ratio | min y |
|------|-----:|-----------:|--------:|------------:|-------------:|------:|
| 8^3 cells | 3,072 | 15 | 3.59 | 12.9M | 0.9946 | 0.0000 |
| 16^3 cells | 24,576 | 15 | 28.7 | 12.8M | 0.9890 | 0.0000 |

So ~12.8M tet-iters/s on this CPU (one core, -O3 -march=native), volume
held to <1.1% over 300 steps (1.0 s of sim) and the body settles on the
ground with no tunneling. A 24.5K-tet prop is therefore ~29 ms per 15-pass
step -- one core at ~30 Hz, which is the regime a volumetric prop in a
film can live in.

Two things the bench caught:

1. `damping` is a **velocity multiplier**: passing 0.0f zeroes the
   (x - prev) term and the body stops accumulating momentum -- it falls
   0.034 m/s worth of offset instead of free fall. Callers must pass 1.0f
   for a live body (the scale bench used 0.0f by mistake and showed
   miny = 0.9661 after 1 s instead of 0.0000). The F17 tests pass 1.0;
   this is an API footgun, documented here rather than changed, because
   changing the semantics would move the existing tested hashes.
2. NeDO-strix's 1.722 ms for 6K tets x 15 it is 4x fewer tet-iters than
   the 16^3 body above and takes ~1.7 ms on a GPU: ~17x our per-tet rate
   on the same 15-pass workload, before their MLP inference. On CPU the
   volumetric body is realtime only at prop scale (low thousands of tets),
   not at garment scale.

Gate: `tools/tet_scale_gate.sh` (make tet_scale_gate) reruns both sizes and
asserts volume in [0.97, 1.03], miny < 0.01, and the 24.5K step under
100 ms (measured 28.5). Last run: PASS, vol 0.9946/0.9890, miny 0.0000,
28.5 ms.


## Film staging: the volumetric body as a prop (2026-12-08)

`tools/toon_tet.c` stages a small body as an on-screen prop in the film path
(`tools/toon_props.c` calls `toon_tet_prop` every frame; the function self-gates
on `getenv("WU_TET_TEST")`, so it is off by default and the base programme is
bit-identical without it -- proved by `det_gate` and `regress`, both PASS after
the move). Configuration mirrors the proven F17 config:
`tet_body_init(&tb, 5,5,5, 0.12f, 60.0f, 240.0f)` (216 points on a 6x6x6 lattice,
~750 tets -- small enough to be realtime, unlike the 24.5K-tet scale bench),
`dt = 1/300`, 25 iterations, ground on at y=0. The body is dropped 1.0 m and
released 1.25 m to the side of the lead along the camera-right (`TET_OFFSET` /
`TET_DROP`).

Placement rule (the bug this caught): the body must be moved as a **rigid
translate** of an already-initialised body -- `p[i].x += drop; p[i].prev += drop;`
-- never by re-seating points by index into a grid. The lattice is 6x6x6 (216
points); re-seating into a 5x5x5 grid (125 slots) desynchronised 91 points and
the mesh collapsed (volume 3.2 -> 0.08, prop invisible). The mass `inv_mass`
comes from `tet_body_init`'s own lumping and must NOT be rebuilt per index.
Re-init only on a shot-level anchor jump (> `TET_JUMP`) or a time gap.

`tet_to_mesh(&tb, &tm, 224, 150, 48)` (300 quads) draws it amber (0.80, 0.40, 0.06)
with the ground truncation absorbing impacts.

Proven (`make tet_film_gate`, film2 + `tools/tet_film_gate.sh`): drops
miny 1.000 -> 0.0000, settles vol 0.2147/0.2160 = 0.994 over 61-frame settle runs
(per-frame vol 0.2002-0.2181), no tunneling, present as a compact blob
(present_px 3699, bbox span 60/270 px), and the twin render is byte-identical
(deterministic). Gate prints `rows=91 drop_max=1.000 min_miny=0.0000
best_settle_run=61f vol=[0.2002,0.2181] rest=0.2160 quads=300.0` /
`present_px=3699 bbox_x_span=60/270` / `deterministic (twin render identical)` /
PASS.

A prop at this size (~750 tets) is a few ms per step -- realtime on the same
core as the scale bench's 24.5K-tet (28.7 ms/step) by ~4x.

Shot field (`tet_on`, built 2026-12-09): the call site in `tools/toon_props.c`
stages the prop when `sh->tet_on || getenv("WU_TET_TEST")`, and `filmc` parses
`tet` from the document and emits it as the **last** field of the shot record
(appended last so every older header still zero-fills to 0 and compiles
unchanged). Authorable like the other props: `"tet": 1` on a shot in
`films/threesets.json`. Proven by the threesets A/B -- beat 1 (`tet:1`, set 3
woods, "Then the road gives out.") renders the amber body beside the lead,
while beat 4 (the same set and the same line, `tet:0`) has no prop on the
ground: the flag, not the set, is what stages it. Re-verified `tet_film_gate`
PASS after the call-site change; `det_gate` and `regress` PASS after
regenerating all ten `films/*.json` headers with the new field (their output is
bit-identical -- `tet_on` is 0 on every shot except that one).


## Gradient verification against an independent implementation (2026-12-08)

`NeDO-Web-Sim/src/core/cpu/energyRef.ts::evalTetStableNeoHookean` is a
separate implementation of the same Stable Neo-Hookean energy written by a
different author (its `stretch = J - 1 - mu/lam`,
`density = 0.5*mu*(||F||^2-3) + 0.5*lam*stretch^2 - 0.5*mu^2/lam`,
`P = mu*F + pressure*cof(F)`, `g = V*P*DmInv^T`). `tools/tet_grad_probe.c`
prints our C_H, C_D and the six gradient columns for one skewed rest tet and
one deformed tet; a JS harness recomputes the same six columns from the
reference's formulas.

Verified:
- C_H and C_D values agree to 4e-7 (float32 rounding).
- The three dC_H/dDs columns agree to 5e-8.
- The dC_D direction is verified functionally: one XPBD projection along it
  reduces C_D from 2.195405 to 0.497157 in a single step.
- At rest the probe gives J = 0.9999998, C_H = 1 - gamma = -0.25,
  C_D = sqrt(3) = 1.7320507, i.e. F = I, so the rest matrix convention is
  self-consistent (this also caught a transposed-array bug in my first JS
  harness, not in the solver).

Resolved (2026-12-09): the earlier 0.05 dC_D disagreement was a transpose bug in the JS cross-check, not the solver. `nedo_tet_grad.mjs` computed `DmInv*(F/C_D)` where the correct per-corner gradient is column c of `(F/C_D)*DmInv^T` (= `DmInv*(F/C_D)^T`); the missing transpose on the F factor produced the 0.05 spread. After the one-line fix the JS reproduces the C probe's dC_D columns to 0.00e+00, and the body's `grad_cols` (which feeds M by column, i.e. computes `DmInv*(F/C_D)^T`) is confirmed correct.

Both constraints are now verified against numerical differentiation of the constraint itself (perturb each corner's world position, recompute C, central-difference) -- independent of any implementation:
- dC_H: body `gc[c] = cof(Ds)[c]*det(DmInv)` matches finite-difference d(det F - gamma)/dX[c+1] to 1.1e-10 / 2.2e-10 / 1.2e-10 (corners 1/2/3); its dC_H/dDs columns are exact (0.00e+00 vs the formula).
- dC_D: body `grad_cols` output matches finite-difference dC_D/dX[c+1] to 2.3e-10 / 1.3e-10 / 1.8e-10, and equals the columns of the documented `(F/||F||)*DmInv^T` to 0.00e+00.

So the body's per-corner gradients are the exact analytic gradients of C_H and C_D -- the documented Stable Neo-Hookean constraints -- verified three ways: against the independent JS (exact), against the documented formula (exact), and against finite differences (~1e-10). The functional projection check (C_D 2.195 -> 0.497, 77% in one step) is retained as a sanity gate. The old caveat ("not claiming column-level C_D agreement") no longer applies.

---

## Fracture and vertex splitting (2026-12-09)

Brittle fracture on top of the same solver. Each unbroken tet is tested every step against its **maximum principal Green-Lagrange strain**; above the threshold it breaks, and broken tets stay broken (sticky -- they never heal and never re-tension). The criterion is tensile-only: a pure rotation or a compression gives strain 0 and never breaks (`tet: pure rotation does not fracture -> 0.00000`, `compression is tensile-only -> 0.00000`), while 30% stretch gives 0.3450. A 0.10 threshold broke 216/1296 tets of a 6x6x6 body under a clean plane cut; the control (same pull, fracture off) broke none.

Vertex splitting (`tet_fracture_remesh`) is what lets the two halves actually separate. The broken tets are dropped from the mesh and their vertices are "crack" vertices. The solver unions the unbroken tets into connected components but treats every crack vertex as NOT fusing fragments (a crack vertex shared by unbroken tets on both sides would otherwise keep them welded). Every crack vertex that touches two or more components is duplicated once per component, so the fragments own independent vertices at the crack and can separate without interpenetration. The count of new points is `sum over crack vertices of (components touched - 1)`; if that is 0 the body is already cleanly cut and nothing is duplicated (a full-plane cut produces disjoint fragments -- correct, no duplication needed).

Proof, two ways:

- **Irregular / shared-vertex fracture (the split path).** Break a clean middle plane of a 4x4x4 body (32 tets): the remesh grows 125 -> 367 points (the crack vertices are duplicated), the 32 marked tets stay broken, and the body stays finite. This is the case that *needs* the duplication.
- **Clean full-plane cut (the visual).** A 6x6x6 body cut through one cell layer (216 tets): the 216 are dropped, the fragments are disjoint, `maxygap = 0.5` (exactly the removed layer), 432 -> 384 quads. No vertex duplication is required (the fragments already share no vertex), and `tools/tet_fracture_probe.c` renders it.

`tools/tet_fracture_probe.c` renders the intact reference and the fractured body from the same camera (orthographic 3/4, z-buffered flat shade) to two PPMs. `tools/tet_fracture_gate.sh` requires both the metrics (some broke, the mesh lost quads, finite) **and** the image: fractured vs intact must differ in a contiguous horizontal band (the gap, rows ~254-357, max mean-abs-diff 25.1) while agreeing everywhere else (376/480 rows identical) -- i.e. the same body, actually cut. A non-splitting or unrelated body produces no such band, so the check can fail.

Observed: `broken=216/1296 pts 343->343 quads 432->384 maxygap=0.500 bbox=(0.00..3.00) finite=1`; gate `maxdiff=25.1@row327 band=[254,357] width=104 similar_rows=376/480` -> PASS. The unit-test split (125->367, 32 marked stay broken, finite) is in `wu_tests_tet.c` and is what proves the duplication path; the probe/gate proves the clean-cut fracture renders as a real split. The two cover the whole fracture surface: split-for-shared-vertices (unit test) and clean-cut (probe).
