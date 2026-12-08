/* wu_tests_tet — Stable Neo-Hookean tet body (F17 proper): drop settle with
   volume preservation vs a soft control, squash bulge, inversion recovery. */
#include "wu_tests.h"
#include "wu_tet.h"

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
        tet_body_step(b, 1.0f / 300.0f, v3(0, -9.8f, 0), 0.99f, 6);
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
            if (b.p[i].x.y > 1.49f) { b.p[i].inv_mass = 0.0f; top0[ntop++] = b.p[i].x.y; }
        }
        (void)top0; (void)ntop;
        for (int s = 0; s < 240; ++s) {
            if (s < 80) {
                const float f = (float)(s + 1) / 80.0f;
                for (int i = 0; i < b.n; ++i)
                    if (b.p[i].inv_mass <= 0.0f) b.p[i].x.y = 1.5f - 0.45f * f;
            }
            tet_body_step(&b, 1.0f / 300.0f, v3(0, -2.0f, 0), 0.99f, 6);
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
            tet_body_step(&b, 1.0f / 300.0f, v3(0, -9.8f, 0), 0.99f, 6);
        const float vr = tet_body_volume(&b) / (27.0f * 0.125f);
        CHECK(tet_all_finite(&b) && vr > 0.4f && vr < 1.6f,
              "tet: inverted particle recovers -> finite %d vol ratio %.3f", tet_all_finite(&b), vr);
        tet_body_free(&b);
    }
}
