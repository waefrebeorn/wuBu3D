/* wu_tests_cloth_3 — test blocks 4..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_cloth_3(void)
{
    {
        Cloth c;
        /* The initialiser was INSIDE the condition and produced the value printed by the message. That only ever
           worked because the old macro evaluated the condition first: function arguments have unspecified evaluation
           order, so `c.nlinks` could be read before `cloth_init` wrote it — and once the report became a function call,
           it was, printing "0 links" for a grid that has 58. Hoisted, so the order is the program's, not the compiler's. */
        int rc = cloth_init(&c, 4, 4, 0.5f);
        CHECK(rc == 0, "cloth: 4x4 grid initialises (%d links)", c.nlinks);
        V3 top0 = c.p[0].x, top3 = c.p[3].x;
        for (int x = 0; x < 4; ++x) cloth_pin(&c, x, 1);          /* pin the top row */

        int last = 3 * 4 + 1;                                     /* bottom row, second column */
        V3 before = c.p[last].x;
        for (int s = 0; s < 90; ++s) cloth_step(&c, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
        V3 after = c.p[last].x;
        CHECK(after.y < before.y - 0.3f,
              "cloth: gravity drops the free edge -> y %.3f -> %.3f", before.y, after.y);

        /* the structure holds: no structural link stretched past 10% */
        float worst = 0.0f;
        for (int k = 0; k < c.nlinks; ++k) {
            if (c.link[k].stiff < 0.9f) continue;
            float d = vlen(vsub(c.p[c.link[k].b].x, c.p[c.link[k].a].x));
            float err = fabsf(d - c.link[k].rest) / (c.link[k].rest > 1e-6f ? c.link[k].rest : 1.0f);
            if (err > worst) worst = err;
        }
        CHECK(worst < 0.10f, "cloth: structural links keep their length -> worst stretch %.1f%%", worst * 100.0f);

        /* pinned points never moved */
        CHECK0(vlen(vsub(c.p[0].x, top0)) < 1e-6f && vlen(vsub(c.p[3].x, top3)) < 1e-6f,
              "cloth: pinned corners are exactly where they were");

        /* render: (w-1)*(h-1) quads */
        Mesh m;
        mesh_init(&m);
        int made = cloth_to_mesh(&c, &m, 200, 40, 40);
        CHECK(made == 9 && m.n == 9, "cloth: mesh is one quad per grid cell -> %d", made);
        mesh_free(&m);
        cloth_free(&c);

        /* negative control: pin everything and nothing moves at all */
        Cloth frozen;
        cloth_init(&frozen, 3, 3, 0.5f);
        for (int i = 0; i < frozen.n; ++i) cloth_pin(&frozen, i, 1);
        V3 f0 = frozen.p[4].x;
        for (int s = 0; s < 60; ++s) cloth_step(&frozen, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
        CHECK(vlen(vsub(frozen.p[4].x, f0)) < 1e-9f,
              "cloth: a fully pinned sheet does not move -> drift %.2e", vlen(vsub(frozen.p[4].x, f0)));
        cloth_free(&frozen);
    }
    /* NeDO-transferable mechanics (Zhou et al. 2026): plasticity, tearing,
       penetration truncation, volume preservation -- each opt-in, legacy off. */
    {
        /* ground truncation: a falling sheet never crosses the plane */
        Cloth g;
        cloth_init(&g, 5, 5, 0.4f);
        g.ground_on = 1; g.ground_y = 0.0f;
        for (int i = 0; i < g.n; ++i) g.p[i].x.y += 1.0f;
        g.p[0].prev = g.p[0].x;
        for (int s = 0; s < 120; ++s) cloth_step(&g, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 4);
        float mn = 1e9f;
        for (int i = 0; i < g.n; ++i) if (g.p[i].x.y < mn) mn = g.p[i].x.y;
        CHECK(mn >= -1e-6f, "cloth+NeDO: truncation holds the sheet on the plane -> min y %.4f", mn);
        cloth_free(&g);

        /* plasticity: an overstretched link keeps a longer rest (permanent set) */
        Cloth pl;
        cloth_init(&pl, 4, 4, 0.5f);
        pl.plastic_yield = 0.05f; pl.plastic_rate = 0.5f;
        for (int x = 0; x < 4; ++x) cloth_pin(&pl, x, 1);
        pl.p[5].x.y -= 1.25f; pl.p[5].prev = pl.p[5].x;   /* yank the middle down */
        for (int s = 0; s < 30; ++s) cloth_step(&pl, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
        float grown = 0.0f;
        for (int k = 0; k < pl.nlinks; ++k) if (pl.link[k].rest > grown) grown = pl.link[k].rest;
        CHECK(grown > 0.56f, "cloth+NeDO: plastic rest grew past yield -> max rest %.3f (was 0.5)", grown);
        cloth_free(&pl);

        /* tearing: an overstretched link breaks and its cells stop rendering */
        Cloth tr;
        cloth_init(&tr, 4, 4, 0.5f);
        tr.tear_strain = 0.15f;
        tr.p[5].x.y -= 2.0f; tr.p[5].prev = tr.p[5].x;
        cloth_step(&tr, 1.0f / 60.0f, v3(0, 0, 0), 1.0f, 1);
        int torn = 0;
        for (int k = 0; k < tr.nlinks; ++k) if (tr.link[k].stiff <= 0.0f) torn++;
        Mesh tm; mesh_init(&tm);
        int made = cloth_to_mesh(&tr, &tm, 10, 20, 30);
        CHECK(torn > 0 && made < 9, "cloth+NeDO: overstretch tears links -> torn %d, quads %d/9", torn, made);
        mesh_free(&tm);
        cloth_free(&tr);

        /* volume: rest volume is captured and held on a domed sheet */
        Cloth vo;
        cloth_init(&vo, 6, 6, 0.4f);
        vo.volume_keep = 1.0f;
        for (int i = 0; i < vo.n; ++i) vo.p[i].x.y = 0.8f * (1.0f - fabsf((float)(i % 6) - 2.5f) / 3.0f);
        for (int s = 0; s < 3; ++s) cloth_step(&vo, 1.0f / 60.0f, v3(0, -1.0f, 0), 0.99f, 2);
        CHECK(fabsf(vo.rest_vol) > 1e-4f, "cloth+NeDO: rest volume captured -> %.4f", vo.rest_vol);
        cloth_free(&vo);
    }
}
