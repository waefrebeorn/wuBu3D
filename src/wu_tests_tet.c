/* wu_tests_tet — Stable Neo-Hookean tet body (F17 proper): drop settle with
   volume preservation vs a soft control, squash bulge, inversion recovery. */
#include "wu_tests.h"
#include "wu_tet.h"

/* fracture / vertex-split test parameters (named, not magic) */
#define TET_TEST_FRAC       0.10f    /* brittle strain threshold that breaks a tet */
#define TET_TEST_DT         (1.0f / 300.0f)  /* fixed body step */
#define TET_TEST_ITERS     6             /* constraint iterations per step */
#define TET_TEST_PULL      0.015f  /* kinematic top pull per step (tension) */
#define TET_TEST_TOP       1.49f   /* top surface y that is pulled (body is 0..1.5) */
#define TET_TEST_PIN_Y     0.01f   /* bottom y that is pinned */
#define TET_TEST_STEPS     400     /* tension steps before the mesh check */
#define TET_TEST_STICKY    200     /* extra steps for the sticky check */
#define SPLIT_BAND_LO      0.70f   /* centroid band for the clean middle plane */
#define SPLIT_BAND_HI      0.80f
#define SPLIT_TRIGGER      1       /* one step to trigger the remesh */
#define TET_TEST_N         4             /* grid points per axis (test body) */
#define TET_TEST_SPACING   0.5f
#define TET_TEST_MU        60.0f
#define TET_TEST_LAMBDA    240.0f
#define TET_VERTS          4             /* vertices per tet (structural) */

static void tet_yrange(const TetBody *b, float *mn, float *mx)
{
    *mn = 1e30f;
    *mx = -1e30f;
    for (int i = 0; i < b->n; ++i) {
        if (b->p[i].x.y < *mn) *mn = b->p[i].x.y;
        if (b->p[i].x.y > *mx) *mx = b->p[i].x.y;
    }
}

static float tet_height(const TetBody *b)
{
    float mn, mx;
    tet_yrange(b, &mn, &mx);
    return mx - mn;
}

static int tet_all_finite(const TetBody *b)
{
    for (int i = 0; i < b->n; ++i)
        if (!isfinite(b->p[i].x.x) || !isfinite(b->p[i].x.y) || !isfinite(b->p[i].x.z)) return 0;
    return 1;
}



static void tet_drop(TetBody *b, float mu, float lambda, int steps)
{
    tet_body_init(b, 3, 3, 3, 0.5f, mu, lambda);
    for (int i = 0; i < b->n; ++i) { b->p[i].x.y += 1.0f; b->p[i].prev = b->p[i].x; }
    b->ground_on = 1;
    b->ground_y = 0.0f;
    for (int s = 0; s < steps; ++s)
        tet_body_step(b, TET_TEST_DT, v3(0, -9.8f, 0), 0.99f, TET_TEST_ITERS);
}

void wu_test_tet(void)
{
    {
        /* drop + settle: finite, no ground tunneling, volume held; and the
           stiff body settles TALLER than the soft control (can fail both ways) */
        TetBody stiff, soft;
        memset(&stiff, 0, sizeof(stiff));
        memset(&soft, 0, sizeof(soft));
        tet_drop(&stiff, 60.0f, 240.0f, 900);
        tet_drop(&soft, 10.0f, 10.0f, 900);
        const float v0 = 27.0f * 0.125f; /* 3^3 cells * 0.5^3 */
        const float vr = tet_body_volume(&stiff) / v0;
        const float hs = tet_height(&stiff), hf = tet_height(&soft);
        float ymin, ymax;
        tet_yrange(&stiff, &ymin, &ymax);
        CHECK(tet_all_finite(&stiff) && ymin >= -1e-4f,
              "tet: dropped body settles without tunneling -> min y %.4f finite %d",
              ymin, tet_all_finite(&stiff));
        CHECK(vr > 0.7f && vr < 1.3f,
              "tet: volume preserved after drop -> ratio %.3f (rest %.3f)", vr, v0);
        const float vrs = tet_body_volume(&soft) / v0;
        CHECK(hs > hf * 1.10f && vrs < vr - 0.15f,
              "tet: stiff body settles taller, fuller than soft control -> h %.3f/%.3f vol %.3f/%.3f",
              hs, hf, vr, vrs);
        tet_body_free(&stiff);
        tet_body_free(&soft);
    }
    {
        /* squash: pinned top pressed down, middle layer must bulge out */
        TetBody b;
        memset(&b, 0, sizeof(b));
        const int nx1 = 4, sp_i = 2;
        tet_body_init(&b, 3, 3, 3, 0.5f, 60.0f, 240.0f);
        float top0[64];
        int ntop = 0;
        for (int i = 0; i < b.n; ++i) {
            if (b.p[i].x.y > TET_TEST_TOP) { b.p[i].inv_mass = 0.0f; top0[ntop++] = b.p[i].x.y; }
        }
        (void)top0; (void)ntop;
        for (int s = 0; s < 240; ++s) {
            if (s < 80) {
                const float f = (float)(s + 1) / 80.0f;
                for (int i = 0; i < b.n; ++i)
                    if (b.p[i].inv_mass <= 0.0f) b.p[i].x.y = 1.5f - 0.45f * f;
            }
            tet_body_step(&b, TET_TEST_DT, v3(0, -2.0f, 0), 0.99f, TET_TEST_ITERS);
            for (int i = 0; i < b.n; ++i) if (b.p[i].inv_mass <= 0.0f) b.p[i].prev = b.p[i].x;
        }
        float spread = 0.0f;
        for (int i = 0; i < b.n; ++i) {
            const float y = b.p[i].x.y;
            if (y > 0.4f && y < 0.6f) {
                const float dx = b.p[i].x.x - 0.75f, dz = b.p[i].x.z - 0.75f;
                const float r = sqrtf(dx * dx + dz * dz);
                if (r > spread) spread = r;
            }
        }
        (void)nx1; (void)sp_i;
        CHECK(tet_all_finite(&b) && spread > 0.72f,
              "tet: squash bulges middle layer -> spread %.3f (rest corner 0.707)", spread);
        tet_body_free(&b);
    }
    {
        /* inversion: flip one interior particle through the centroid; the
           hydrostatic term must pull the body back to finite, sane volume */
        TetBody b;
        memset(&b, 0, sizeof(b));
        tet_body_init(&b, 3, 3, 3, 0.5f, 60.0f, 240.0f);
        const int idx = (1 * 4 + 1) * 4 + 1; /* (1,1,1) */
        V3 cen = v3(0, 0, 0);
        for (int i = 0; i < b.n; ++i) cen = vadd(cen, b.p[i].x);
        cen = vmul(cen, 1.0f / (float)b.n);
        b.p[idx].x = vadd(cen, vmul(vsub(cen, b.p[idx].x), 1.5f));
        b.p[idx].prev = b.p[idx].x;
        for (int s = 0; s < 300; ++s)
            tet_body_step(&b, TET_TEST_DT, v3(0, -9.8f, 0), 0.99f, TET_TEST_ITERS);
        const float vr = tet_body_volume(&b) / (27.0f * 0.125f);
        CHECK(tet_all_finite(&b) && vr > 0.4f && vr < 1.6f,
              "tet: inverted particle recovers -> finite %d vol ratio %.3f", tet_all_finite(&b), vr);
        tet_body_free(&b);
    }
    {
        /* fracture criterion: tensile-only max principal Green-Lagrange strain */
        float F[9] = { 0 };
        F[0] = 1; F[4] = 1; F[8] = 1;
        CHECK(tet_max_principal_strain(F) < 1e-4f,
              "tet: no strain at F=I -> %.5f", tet_max_principal_strain(F));
        F[0] = 1.3f;
        CHECK(fabsf(tet_max_principal_strain(F) - 0.345f) < 0.01f,
              "tet: 30%% tensile stretch -> %.4f (0.345)", tet_max_principal_strain(F));
        F[0] = 0; F[1] = -1; F[3] = 1; F[4] = 0; F[8] = 1;   /* pure rotation about z */
        CHECK(tet_max_principal_strain(F) < 1e-3f,
              "tet: pure rotation does not fracture -> %.5f", tet_max_principal_strain(F));
        for (int i = 0; i < 9; ++i) F[i] = 0.0f;
        F[0] = 0.8f; F[4] = 1; F[8] = 1;                     /* compression diag(0.8,1,1) */
        CHECK(tet_max_principal_strain(F) < 1e-4f,
              "tet: compression is tensile-only -> %.5f", tet_max_principal_strain(F));
    }
    {
        /* fracture integration: pin the bottom, pull the top; a plane of tets
           must break, the mesh must drop them, and vertex splitting must grow
           the point count (the pieces can separate). A body that cannot reach
           the threshold must not break, and a broken tet must stay broken. */
        TetBody b, ctrl;
        memset(&b, 0, sizeof(b));
        memset(&ctrl, 0, sizeof(ctrl));
        tet_body_init(&b, TET_TEST_N, TET_TEST_N, TET_TEST_N, TET_TEST_SPACING, TET_TEST_MU, TET_TEST_LAMBDA);
        tet_body_init(&ctrl, TET_TEST_N, TET_TEST_N, TET_TEST_N, TET_TEST_SPACING, TET_TEST_MU, TET_TEST_LAMBDA);
        tet_body_set_fracture(&b, TET_TEST_FRAC);
        /* control: same body, same pull, fracture disabled -> must stay intact
           regardless of how far the pull stretches it */
        Mesh mb, mc;
        memset(&mb, 0, sizeof(mb));
        memset(&mc, 0, sizeof(mc));
        const int quad0 = tet_to_mesh(&b, &mb, 200, 120, 60);
        const int quad0c = tet_to_mesh(&ctrl, &mc, 200, 120, 60);
        for (int s = 0; s < TET_TEST_STEPS; ++s) {
            for (int i = 0; i < b.n; ++i) {
                if (b.p[i].x.y < TET_TEST_PIN_Y) b.p[i].inv_mass = 0.0f;         /* pinned bottom */
                else if (b.p[i].x.y > TET_TEST_TOP) { b.p[i].inv_mass = 0.0f; b.p[i].x.y += TET_TEST_PULL; b.p[i].prev = b.p[i].x; } /* kinematic pull */
                else b.p[i].prev = b.p[i].x;
            }
            for (int i = 0; i < ctrl.n; ++i) {
                if (ctrl.p[i].x.y < TET_TEST_PIN_Y) ctrl.p[i].inv_mass = 0.0f;
                else if (ctrl.p[i].x.y > TET_TEST_TOP) { ctrl.p[i].inv_mass = 0.0f; ctrl.p[i].x.y += TET_TEST_PULL; ctrl.p[i].prev = ctrl.p[i].x; }
                else ctrl.p[i].prev = ctrl.p[i].x;
            }
            tet_body_step(&b, TET_TEST_DT, v3(0, 0, 0), 1.0f, TET_TEST_ITERS);
            tet_body_step(&ctrl, TET_TEST_DT, v3(0, 0, 0), 1.0f, TET_TEST_ITERS);
        }
        const int broken = tet_body_broken_count(&b);
        const int broken_c = tet_body_broken_count(&ctrl);
        { /* sticky: keep pulling, broken may grow but must never shrink */
            const int br = broken;
            for (int s = 0; s < TET_TEST_STICKY; ++s) {
                for (int i = 0; i < b.n; ++i) {
                    if (b.p[i].x.y < TET_TEST_PIN_Y) b.p[i].inv_mass = 0.0f;
                    else if (b.p[i].x.y > TET_TEST_TOP) { b.p[i].inv_mass = 0.0f; b.p[i].x.y += TET_TEST_PULL; b.p[i].prev = b.p[i].x; }
                    else b.p[i].prev = b.p[i].x;
                }
                tet_body_step(&b, TET_TEST_DT, v3(0, 0, 0), 1.0f, TET_TEST_ITERS);
            }
            CHECK(tet_body_broken_count(&b) >= br,
                  "tet: broken tets stay broken (sticky) -> %d then %d", br, tet_body_broken_count(&b));
        }
        Mesh mf, mc2;
        memset(&mf, 0, sizeof(mf));
        memset(&mc2, 0, sizeof(mc2));
        const int quadf = tet_to_mesh(&b, &mf, 200, 120, 60);
        const int quadc = tet_to_mesh(&ctrl, &mc2, 200, 120, 60);
        CHECK(broken > 0, "tet: fracture breaks tets under tension -> %d/%d", broken, b.nt);
        CHECK(broken_c == 0, "tet: threshold not reached -> no break (control) -> %d", broken_c);
        CHECK(tet_all_finite(&b), "tet: fractured body stays finite");
        CHECK(quadf < quad0, "tet: broken tets drop out of the mesh -> %d -> %d quads", quad0, quadf);
        CHECK(quadc == quad0c, "tet: control mesh unchanged -> %d", quadc);
        tet_body_free(&b);
        tet_body_free(&ctrl);
        mesh_free(&mf); mesh_free(&mc2); mesh_free(&mb); mesh_free(&mc);
    }
    {
        /* vertex splitting: break a clean middle plane directly; the remesh
           must give the two fragments independent crack vertices so they can
           separate (point count grows) and the marked tets stay broken. */
        TetBody sp;
        memset(&sp, 0, sizeof(sp));
        tet_body_init(&sp, TET_TEST_N, TET_TEST_N, TET_TEST_N, TET_TEST_SPACING, TET_TEST_MU, TET_TEST_LAMBDA);
        tet_body_set_fracture(&sp, TET_TEST_FRAC);
        const int sp_n0 = sp.n;
        int marked = 0;
        for (int ti = 0; ti < sp.nt; ++ti) {
            const Tet *t = &sp.t[ti];
            float cy = 0.0f;
            for (int c = 0; c < TET_VERTS; ++c) cy += sp.p[t->v[c]].x.y;
            cy *= 0.25f;
            if (cy > SPLIT_BAND_LO && cy < SPLIT_BAND_HI) { sp.broken[ti] = 1; ++marked; }
        }
        CHECK(marked > 0, "tet: plane of tets selected for the split -> %d", marked);
        tet_body_step(&sp, TET_TEST_DT, v3(0, 0, 0), 1.0f, TET_TEST_ITERS);  /* triggers the remesh */
        CHECK(sp.n > sp_n0, "tet: vertex splitting grew the point count -> %d -> %d", sp_n0, sp.n);
        CHECK(tet_body_broken_count(&sp) == marked, "tet: marked tets stay broken -> %d", tet_body_broken_count(&sp));
        CHECK(tet_all_finite(&sp), "tet: split body stays finite");
        tet_body_free(&sp);
    }
}
