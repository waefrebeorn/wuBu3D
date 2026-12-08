# NeDO remainder — shattering, stitching, cloth–cloth, random-init

STATUS (2026-12-08, corrected after header audit): stitching, cloth-cloth
contact and shattering are BUILT + tested in src/wu_cloth.{h,c} +
wu_tests_cloth_3.c (see GAPS \u00a7AZ table); random-init robustness was
verified inline (scrambled sheet recovers). The design derivations below
are kept as the record of how they were built. F17-proper volumetric tetrahedra are also built: `src/wu_tet.{h,c}`
(Stable Neo-Hookean constraint pair, XPBD, ground truncation interleaved) +
`wu_tests_tet` + `tet_gate`, 2026-12-08 (drop volume ratio 0.989, squash
bulge 1.032 vs 0.707 rest). Nothing in the §AZ list is unbuilt; the
derivations below are retained as the record of how each was built.

Design derivation for the four queued §AZ builds (wu_cloth energy-term
mechanics — plasticity/tearing/truncation/volume — already landed and
tested in `src/wu_tests_cloth_3.c`).

Sources (researched 2026-12-08):
- Zhou et al. 2026, "Neural Deformable Optimizer" — project page
  https://zhoujingyu.com/nedo/ and PDF https://zhoujingyu.com/nedo.pdf;
  announcement https://blog.remixt.app/en/p/6909/. Learned iterative solver
  minimising the implicit-Euler incremental potential; penetration
  truncation interleaved with iterations; trained unsupervised (potential =
  loss). Generalisation demos: unseen stitching energy (rumba dress, tiered
  skirt), unseen plasticity, topological changes (high-speed tear, ball
  shattering glass, falling glass), multi-layer garments with self-contact.
- Macklin et al. 2014, "XPBD: Position-Based Simulation of Compliant
  Constrained Dynamics" — compliant constraints give iteration-count-
  independent stiffness; topology change (tearing/fracturing) is constraint
  removal.
- Macklin et al. 2016, "Unified Particle Physics for Real-Time Applications"
  (shape matching) — rigid-fragment reference implementation pattern.

## 1. Stitching (unseen stitching energy)

NeDO adds seam constraints between garment panels at inference time; the
solver never saw them in training. In our PBD cloth this is literally one
more distance link whose endpoints live in different `Cloth` instances.
Design:

```c
typedef struct { int a, ia, b, ib; float rest, stiff; } ClothSeam;
void cloth_step_world(Cloth **cs, int n, const ClothSeam *seams, int nseam,
                      float dt);
```

The world step runs the existing per-cloth iteration loops, then applies
seam distance corrections (weighted by inverse masses) interleaved each
iteration, with the same ground truncation per cloth. XPBD note: seam
stiffness should be iteration-count independent in spirit; our fixed
iteration count makes the plain PBD correction acceptable (documented).

Test: two 4×4 sheets pinned at outer edges, stitched along one shared edge
column; hang both, assert the seam column distance stays near rest and the
pair swings together (centroid distance bounded) vs unstitched control
sheets drift apart.

## 2. Shattering (brittle fracture → rigid fragments)

NeDO demos: ball shattering glass, falling glass — impact splits the body
into scattering fragments. Our tearing already breaks over-strained links;
shattering adds the second half: fragments become rigid bodies.

Design (shape-matching lite, per connected component after a tear event):
1. Union-find over surviving links (stiff>0) → components.
2. Components with >= 4 points become fragments; smaller ones stay
   particle debris (existing sim).
3. Per fragment: store rest offsets about the component centroid at split
   time; integrate centroid ballistically (gravity, ground bounce with
   restitution, friction) and one angular velocity vector (from component
   mean rotational drift at split, damped).
4. Each step, fragment points are placed at `centroid + R(omega*t) * offset`
   (Rodrigues rotation), overriding PBD positions; velocities derived for
   the next split-free step are not needed since placement is kinematic.
5. `cloth_to_mesh` renders fragment cells from the placed points (cells
   fully inside one fragment only — torn cells already skipped).

Test: sheet with `shatter_strain` low, yank centre hard → after steps:
component count >= 2 rigid fragments, fragment centroids separate
monotonically then fall (min y decreases), all points finite.

## 3. Multi-layer cloth–cloth contact

NeDO generalises single-layer training to multi-layer garments with
self-contact. Our equivalent: cross-cloth point repulsion.

Design: uniform grid hash (cell = 2*thickness), rebuilt per iteration;
for point pairs from different cloths within `thickness`, push apart along
the delta by half the penetration each (inverse-mass weighted). Runs inside
the iteration loop alongside truncation, NeDO-style interleaving.

Test: two parallel sheets pressed toward each other over a pinned frame;
after solve, min cross-cloth point distance >= 0.5*thickness (soft contact,
no tunneling through), no NaNs.

## 4. Random-init robustness

NeDO iteration-to-convergence claim implies robustness to perturbed starts.
Test-only build: initialise a sheet with deterministic hash jitter at
several amplitudes/seeds (0.1/0.3/0.5 cell), step 120, assert: all finite,
max point displacement bounded (< 4x sheet size), kinetic proxy decreases
(mean |catch-up delta| last 10 steps < first 10).

## Sequencing

Stitching first (smallest, reuses link machinery) → cloth–cloth (grid,
shared iteration plumbing) → shattering (components + rigid placement) →
random-init tests (test-only, any time). Each lands opt-in (new fields
default 0 = legacy bit-identical cloth) with a `wu_tests_cloth_3` check and
a scoped suite run before publish.
