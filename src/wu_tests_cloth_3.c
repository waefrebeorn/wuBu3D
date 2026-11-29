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
}
