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
emission second with a probe render eyeballed; film staging (soft-body prop)
only if a GAPS family needs it.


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
