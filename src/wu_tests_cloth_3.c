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
        /* ground truncation: a falling sheet rests ON the plane (never crosses, never floats or
           explodes) -- AND the ground_off control on the identical sheet must fall THROUGH the
           plane, so the gate can fail if gravity, the fall, or the truncation itself is broken
           (the old version only asserted "did not cross 0", which a sheet that never fell also
           satisfied -- the suite printed min y 53.16 for a sheet that starts at y=1.0). */
        Cloth gc, cc;
        cloth_init(&gc, 5, 5, 0.4f); gc.ground_on = 1; gc.ground_y = 0.0f;
        for (int i = 0; i < gc.n; ++i) gc.p[i].x.y += 1.0f;
        for (int i = 0; i < gc.n; ++i) gc.p[i].prev = gc.p[i].x;   /* drop from rest, not from a spurious 1 m velocity */
        for (int s = 0; s < 120; ++s) cloth_step(&gc, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 4);
        float mn = 1e9f, mx = -1e9f;
        for (int i = 0; i < gc.n; ++i) { if (gc.p[i].x.y < mn) mn = gc.p[i].x.y; if (gc.p[i].x.y > mx) mx = gc.p[i].x.y; }
        cloth_init(&cc, 5, 5, 0.4f); cc.ground_on = 0; cc.ground_y = 0.0f;
        for (int i = 0; i < cc.n; ++i) cc.p[i].x.y += 1.0f;
        for (int i = 0; i < cc.n; ++i) cc.p[i].prev = cc.p[i].x;   /* same: drop from rest */
        for (int s = 0; s < 120; ++s) cloth_step(&cc, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 4);
        float cmn = 1e9f;
        for (int i = 0; i < cc.n; ++i) if (cc.p[i].x.y < cmn) cmn = cc.p[i].x.y;
        CHECK(mn >= -1e-4f && mn <= 0.01f && mx <= 0.01f,
              "cloth+NeDO: truncation holds the sheet ON the plane -> min %.4f max %.4f (expect ~0/0)", mn, mx);
        CHECK(cmn < -0.5f, "cloth+NeDO: ground_off control falls through the plane -> min %.4f (expect < -0.5)", cmn);
        cloth_free(&gc); cloth_free(&cc);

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

        /* stitching: two sheets sewn edge to edge hang as one (cross-cloth distance constraint) */
        {
            Cloth sa, sb;
            cloth_init(&sa, 4, 4, 0.5f);
            cloth_init(&sb, 4, 4, 0.5f);
            for (int i = 0; i < sa.n; ++i) sa.p[i].x.y += 2.0f, sa.p[i].prev = sa.p[i].x;
            for (int i = 0; i < sb.n; ++i) sb.p[i].x.y += 0.4f, sb.p[i].prev = sb.p[i].x;
            for (int x = 0; x < 4; ++x) cloth_pin(&sa, x, 1);
            int sok = 0;
            for (int x = 0; x < 4; ++x) sok += cloth_stitch(&sa, &sb, 12 + x, x, 0.2f, 1.0f) == 0;
            for (int s = 0; s < 120; ++s) { cloth_step(&sa, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8); cloth_step(&sb, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8); }
            float worst = 0.0f;
            for (int x = 0; x < 4; ++x) { const float d = vlen(vsub(sa.p[12 + x].x, sb.p[x].x)); if (d > worst) worst = d; }
            CHECK(sok == 4 && worst < 0.35f && sb.p[0].x.y < sa.p[12].x.y,
                  "cloth+NeDO: stitch holds two sheets together -> worst seam %.3f (rest 0.2), lower top %.2f < upper bottom %.2f",
                  worst, sb.p[0].x.y, sa.p[12].x.y);
            cloth_free(&sa);
            cloth_free(&sb);
        }

        /* multi-layer contact: a sheet dropped on a pinned sheet rests at thickness, never through it */
        {
            Cloth lo, hi, freefall;
            cloth_init(&lo, 6, 6, 0.4f);
            cloth_init(&hi, 6, 6, 0.4f);
            cloth_init(&freefall, 6, 6, 0.4f);
            for (int i = 0; i < lo.n; ++i) { lo.p[i].x.y -= 0.5f; lo.p[i].prev = lo.p[i].x; cloth_pin(&lo, i, 1); }
            for (int i = 0; i < hi.n; ++i) { hi.p[i].x.y += 0.53f; hi.p[i].prev = hi.p[i].x; }
            for (int i = 0; i < freefall.n; ++i) { freefall.p[i].x.y += 0.53f; freefall.p[i].prev = freefall.p[i].x; }
            hi.contact = &lo;
            hi.contact_thick = 0.06f;
            for (int s = 0; s < 90; ++s) {
                cloth_step(&hi, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
                cloth_step(&freefall, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);   /* same solver settings, contact off */
            }
            float mind = 1e9f;
            for (int i = 0; i < hi.n; ++i)
                for (int j = 0; j < lo.n; ++j) {
                    const float d = vlen(vsub(hi.p[i].x, lo.p[j].x));
                    if (d < mind) mind = d;
                }
            float cy_hi = 0.0f, cy_ff = 0.0f;
            for (int i = 0; i < hi.n; ++i) cy_hi += hi.p[i].x.y;
            for (int i = 0; i < freefall.n; ++i) cy_ff += freefall.p[i].x.y;
            cy_hi /= (float)hi.n;
            cy_ff /= (float)freefall.n;
            CHECK(mind >= 0.045f && cy_hi > -0.5f && cy_ff < -0.5f,
                  "cloth+NeDO: contact holds sheet at thickness -> min dist %.3f (thick 0.06), centroid %.2f vs freefall %.2f",
                  mind, cy_hi, cy_ff);
            cloth_free(&lo);
            cloth_free(&hi);
            cloth_free(&freefall);
        }

        /* shattering: an over-yanked sheet splits into rigid fragments that fall as units */
        {
            Cloth sh;
            cloth_init(&sh, 6, 6, 0.5f);
            sh.tear_strain = 0.15f;
            sh.shatter_on = 1;
            sh.shatter_strain = 0.6f;
            for (int x = 0; x < 6; ++x) cloth_pin(&sh, x, 1);
            sh.p[14].x.y -= 3.0f;
            sh.p[14].prev = sh.p[14].x;
            for (int s = 0; s < 60; ++s) cloth_step(&sh, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
            float rigid_err = 0.0f;
            if (sh.nfrag > 0) {
                const ClothFrag *fr = &sh.frag[0];
                for (int a = 0; a < fr->npts; ++a)
                    for (int b = a + 1; b < fr->npts; ++b) {
                        const float dn = vlen(vsub(sh.p[fr->pts[a]].x, sh.p[fr->pts[b]].x));
                        const float d0 = vlen(vsub(fr->off[a], fr->off[b]));
                        const float e = fabsf(dn - d0);
                        if (e > rigid_err) rigid_err = e;
                    }
            }
            CHECK(sh.nfrag >= 1 && rigid_err < 0.001f && sh.nfrag > 0 && sh.frag[0].cen.y < -3.0f,
                  "cloth+NeDO: shatter makes rigid falling fragments -> frags %d, rigidity err %.4f, cen y %.2f",
                  sh.nfrag, rigid_err, sh.nfrag > 0 ? sh.frag[0].cen.y : 0.0f);
            cloth_free(&sh);
        }

        /* robustness (NeDO recovery demo): a scrambled sheet re-forms under the solve */
        {
            Cloth rb;
            cloth_init(&rb, 5, 5, 0.5f);
            for (int x = 0; x < 5; ++x) cloth_pin(&rb, x, 1);
            unsigned seed = 12345u;
            for (int i = 5; i < rb.n; ++i) {
                seed = seed * 1664525u + 1013904223u;
                const float rx = ((float)(seed >> 8 & 1023u) / 1023.0f - 0.5f) * 2.4f;
                seed = seed * 1664525u + 1013904223u;
                const float ry = ((float)(seed >> 8 & 1023u) / 1023.0f - 0.5f) * 2.4f;
                seed = seed * 1664525u + 1013904223u;
                const float rz = ((float)(seed >> 8 & 1023u) / 1023.0f - 0.5f) * 2.4f;
                rb.p[i].x = vadd(rb.p[i].x, v3(rx, ry, rz));
                rb.p[i].prev = rb.p[i].x;
            }
            for (int s = 0; s < 300; ++s) cloth_step(&rb, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.98f, 10);
            float maxstrain = 0.0f;
            int finite_ok = 1;
            for (int i = 0; i < rb.n; ++i)
                if (!isfinite(rb.p[i].x.x) || !isfinite(rb.p[i].x.y) || !isfinite(rb.p[i].x.z)) finite_ok = 0;
            for (int k = 0; k < rb.nlinks; ++k) {
                if (rb.link[k].stiff <= 0.0f) continue;
                const float d = vlen(vsub(rb.p[rb.link[k].b].x, rb.p[rb.link[k].a].x));
                const float st = fabsf(d - rb.link[k].rest) / rb.link[k].rest;
                if (st > maxstrain) maxstrain = st;
            }
            CHECK(finite_ok && maxstrain < 0.35f,
                  "cloth+NeDO: scrambled init recovers rest shape -> max strain %.3f (300 steps)", maxstrain);
            cloth_free(&rb);
        }
    }
}
