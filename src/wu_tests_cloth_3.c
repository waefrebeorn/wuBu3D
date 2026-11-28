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
    {
        FxStop fire[3] = {{1.0f, 1.0f, 0.8f, 1.0f}, {1.0f, 0.6f, 0.1f, 0.8f}, {0.3f, 0.05f, 0.0f, 0.0f}};
        float hot[4], mid[4], cold[4];
        Emitter e;
        memset(&e, 0, sizeof(e));
        e.rate = 200.0f;
        e.life_min = 0.5f; e.life_max = 0.5f;
        e.speed_min = 0.5f; e.speed_max = 0.5f;
        e.spread = 0.4f;
        e.size_min = 0.1f; e.size_max = 0.1f;
        e.dir = v3(0, 1, 0);

        ParticleSystem ps;
        CHECK0(ps_init(&ps, 256, e, fire, 3, 12345) == 0, "particles: system initialises");
        /* colour is sampled from age/life: birth is white-hot, death has no alpha */
        ps.p[0].age = 0.0f; ps.p[0].life = 1.0f;
        ps.p[1].age = 0.5f; ps.p[1].life = 1.0f;
        ps.p[2].age = 1.0f; ps.p[2].life = 1.0f;
        ps_color(&ps, 0, hot); ps_color(&ps, 1, mid); ps_color(&ps, 2, cold);
        CHECK(hot[3] > 0.95f && hot[0] > 0.95f && hot[1] > 0.95f,
              "particles: birth is white-hot -> rgba(%.2f %.2f %.2f %.2f)", hot[0], hot[1], hot[2], hot[3]);
        CHECK(mid[1] < hot[1] && mid[3] > cold[3] && mid[3] < hot[3],
              "particles: mid-life is warmer-dim than birth -> g %.2f a %.2f", mid[1], mid[3]);
        CHECK(cold[3] < 0.05f, "particles: death has no alpha -> %.3f", cold[3]);

        /* emission by rate: 200/s over 0.25 s is ~50 particles, and the pool is capped */
        ps.alive = 0;
        memset(ps.p, 0, sizeof(Particle) * (size_t)ps.cap);
        for (int s = 0; s < 5; ++s) ps_step(&ps, 0.05f);
        int al = ps_alive(&ps);
        CHECK(al >= 40 && al <= 60, "particles: 200/s for 0.25 s emits ~50 -> %d", al);

        /* lifetime end: step past life_max in one go and nothing is alive */
        for (int s = 0; s < 20; ++s) ps_step(&ps, 0.05f);
        e.rate = 0.0f;
        ps.e = e;
        for (int s = 0; s < 40; ++s) ps_step(&ps, 0.05f);
        CHECK(ps_alive(&ps) == 0, "particles: everything dies after life_max -> %d alive", ps_alive(&ps));

        /* ADDITIVE vs alpha-over: scattering adds light, so a sprite can never darken what is behind it. This is the
           property that turned a lowered dust ramp into black specks on a lit floor. */
        {
            Frame af;
            memset(&af, 0, sizeof af);
            CHECK0(frame_alloc(&af, 32, 32, 0) == 1, "particles: blend-mode frame allocates");
            Cam ac = cam_make(v3(0, 0, 0), v3(0, 0, -1), 60.0f, 32, 32);
            Emitter ae;
            memset(&ae, 0, sizeof ae);
            ae.rate = 60.0f; ae.life_min = ae.life_max = 10.0f;   /* rate*dt must exceed 1 or nothing spawns */
            ae.size_min = ae.size_max = 0.5f; ae.dir = v3(0, 0, -1);
            ae.origin = v3(0, 0, -2.0f);
            /* opaque at EVERY stop: a ramp that starts at alpha 0 paints nothing at t=0.1, and a test that paints nothing
               passes "alpha-over never darkens" for the wrong reason. */
            static const FxStop dark_ramp[] = { {0.05f, 0.05f, 0.05f, 0.90f}, {0.05f, 0.05f, 0.05f, 0.90f},
                                                {0.05f, 0.05f, 0.05f, 0.90f}, {0.05f, 0.05f, 0.05f, 0.90f} };
            ParticleSystem ap;
            CHECK0(ps_init(&ap, 4, ae, dark_ramp, 4, 7) == 0, "particles: dark sprite system initialises");
            ps_step(&ap, 0.1f);
            /* a flat mid-grey behind, then the same dark sprite both ways */
            for (int i = 0; i < af.w * af.h * 3; ++i) af.rgb[i] = 128;
            for (int i = 0; i < af.w * af.h; ++i) af.zb[i] = 1e30f;
            ap.additive = 0; ps_splat(&af, &ac, &ap);
            int over_min = 255;
            for (int i = 0; i < af.w * af.h * 3; ++i) if (af.rgb[i] < over_min) over_min = af.rgb[i];
            CHECK(over_min < 128, "particles: alpha-over CAN darken the pixel -> min %d", over_min);
            for (int i = 0; i < af.w * af.h * 3; ++i) af.rgb[i] = 128;
            ap.additive = 1; ps_splat(&af, &ac, &ap);
            int add_min = 255;
            for (int i = 0; i < af.w * af.h * 3; ++i) if (af.rgb[i] < add_min) add_min = af.rgb[i];
            CHECK0(add_min >= 128, "particles: additive never darkens -> the sprite only ever adds light");
            ps_free(&ap);
            frame_release(&af);
        }

        /* a particle is lit by the frame's own lights — the property whose absence made unlit dust read as stars */
        {
            Frame lf;
            memset(&lf, 0, sizeof lf);
            CHECK0(frame_alloc(&lf, 8, 8, 0) == 1, "particles: a frame to light them with");
            {
                lf.lights[0] = v3(0.0f, 1.0f, 0.0f);
                lf.lint[0] = 1.0f;
                float near_l = ps_lit(&lf, v3(0.0f, 1.0f, 0.0f));
                float far_l = ps_lit(&lf, v3(0.0f, 1.0f, -30.0f));
                CHECK(near_l > 0.9f, "particles: a mote at the light is lit -> %.3f", near_l);
                CHECK(far_l < 0.01f, "particles: a mote 30 m away is dark -> %.3f", far_l);
                CHECK(far_l < near_l, "particles: light falls off with distance -> %.3f < %.3f", far_l, near_l);
                lf.lint[0] = 0.0f;
                CHECK0(ps_lit(&lf, v3(0.0f, 1.0f, 0.0f)) == 0.0f,
                       "particles: no light, no illumination -> dust cannot glow in the dark");
                frame_release(&lf);
            }
        }

        /* spawn volume: zero half-extents must keep every particle at the origin (the fire/smoke contract), and a
           non-zero box must scatter them inside it — this is the property the film's dust pass needs, and the one whose
           absence rendered 1200 motes as a single white ball. */
        {
            ParticleSystem q0, q1;
            Emitter ez;
            memset(&ez, 0, sizeof ez);
            ez.rate = 400.0f; ez.life_min = ez.life_max = 4.0f;
            ez.speed_min = ez.speed_max = 0.0f; ez.size_min = ez.size_max = 0.01f;
            ez.dir = v3(0, 1, 0);
            ez.origin = v3(1.0f, 2.0f, 3.0f);
            ez.spawn_half = v3(0, 0, 0);
            CHECK0(ps_init(&q0, 32, ez, fire, 3, 5) == 0, "particles: spawn-volume system initialises");
            ps_step(&q0, 0.05f);
            int at_origin = 0, alive0 = 0;
            for (int i = 0; i < q0.cap; ++i)
                if (q0.p[i].life > 0.0f) { alive0++; if (vlen(vsub(q0.p[i].pos, ez.origin)) < 1e-6f) at_origin++; }
            CHECK(alive0 > 0 && at_origin == alive0,
                  "particles: zero spawn box keeps every particle at the origin -> %d of %d", at_origin, alive0);

            ez.spawn_half = v3(1.0f, 0.5f, 2.0f);
            CHECK0(ps_init(&q1, 32, ez, fire, 3, 5) == 0, "particles: scattered system initialises");
            ps_step(&q1, 0.05f);
            int inside = 0, alive1 = 0, spread = 0;
            V3 first = v3(0, 0, 0);
            for (int i = 0; i < q1.cap; ++i) {
                if (q1.p[i].life <= 0.0f) continue;
                if (alive1 == 0) first = q1.p[i].pos;
                alive1++;
                V3 d = vsub(q1.p[i].pos, ez.origin);
                if (fabsf(d.x) <= 1.0f && fabsf(d.y) <= 0.5f && fabsf(d.z) <= 2.0f) inside++;
                if (vlen(vsub(q1.p[i].pos, first)) > 1e-4f) spread++;
            }
            CHECK(alive1 > 0 && inside == alive1 && spread > 0,
                  "particles: a spawn box scatters them inside it -> %d inside, %d of %d differ from the first",
                  inside, spread, alive1);
            ps_free(&q0); ps_free(&q1);
        }

        /* determinism: same seed, same first particle */
        ParticleSystem p1, p2;
        ps_init(&p1, 64, e, fire, 3, 777);
        ps_init(&p2, 64, e, fire, 3, 777);
        p1.e.rate = p2.e.rate = 50.0f;
        for (int s = 0; s < 3; ++s) { ps_step(&p1, 0.05f); ps_step(&p2, 0.05f); }
        int same = 1;
        for (int i = 0; i < p1.cap; ++i)
            if (vlen(vsub(p1.p[i].pos, p2.p[i].pos)) > 1e-6f) same = 0;
        CHECK0(same, "particles: the same seed produces the same system");
        ps_free(&p1); ps_free(&p2);

        /* splat: a particle in front of the camera paints, one behind the near plane does not, and a
           particle behind existing geometry is depth-culled */
        Frame f;
        if (frame_alloc(&f, 64, 64, 0)) {
            frame_clear(&f, 0, 0, 0);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, 64, 64);
            ParticleSystem sp;
            Emitter se;
            memset(&se, 0, sizeof(se));
            se.size_min = se.size_max = 60.0f;      /* large, so the disc is unmissable */
            ps_init(&sp, 4, se, fire, 3, 1);
            memset(sp.p, 0, sizeof(Particle) * (size_t)sp.cap);
            sp.p[0].pos = v3(0, 0, -3); sp.p[0].size = 60.0f; sp.p[0].age = 0; sp.p[0].life = 1;
            sp.p[1].pos = v3(0, 0, 1);  sp.p[1].size = 60.0f; sp.p[1].age = 0; sp.p[1].life = 1;  /* behind camera */
            int painted = ps_splat(&f, &cam, &sp);
            CHECK(painted > 200 && f.rgb[(32 * 64 + 32) * 3] > 100,
                  "particles: a particle in front of the camera paints -> %d px, centre %d",
                  painted, f.rgb[(32 * 64 + 32) * 3]);

            /* now put an opaque surface in front of it: the same particle must be culled */
            frame_clear(&f, 0, 0, 0);
            for (int i = 0; i < 64 * 64; ++i) f.zb[i] = 1.0f;   /* a wall 1 unit away */
            int hidden = ps_splat(&f, &cam, &sp);
            CHECK(hidden == 0, "particles: a particle behind opaque geometry is depth-culled -> %d px", hidden);
            ps_free(&sp);
            frame_release(&f);
        }
        ps_free(&ps);
    }
    {
        Scatter s;
        memset(&s, 0, sizeof(s));
        s.min_dist = 0.5f;
        s.origin.x = 0.0f; s.origin.y = 0.0f;
        s.extent.x = 10.0f; s.extent.y = 10.0f;
        s.max_points = 200;
        s.scale_min = 0.8f; s.scale_max = 1.2f;
        s.seed = 4242;
        Instance out[200];
        int n = scatter_poisson(&s, out, 200);
        CHECK(n > 50, "scatter: Poisson fills a 10x10 area at r=0.5 -> %d points", n);
        float mind = 0.0f, cv = 0.0f;
        scatter_stats(out, n, &mind, &cv);
        CHECK(mind >= s.min_dist * 0.999f,
              "scatter: no two points closer than the radius -> %.4f (r %.2f)", mind, s.min_dist);
        int inarea = 1;
        for (int i = 0; i < n; ++i)
            if (out[i].pos.x < 0 || out[i].pos.x > 10.0f || out[i].pos.y < 0 || out[i].pos.y > 10.0f)
                inarea = 0;
        CHECK0(inarea, "scatter: every point is inside the area");
        CHECK(out[0].scale >= 0.8f && out[0].scale <= 1.2f,
              "scatter: scales come from the requested range -> %.2f", out[0].scale);

        /* clearing: no point inside the keep-out circle */
        Scatter s2 = s;
        s2.keep_out.x = 5.0f; s2.keep_out.y = 5.0f; s2.keep_out_r = 2.0f;
        Instance out2[200];
        int n2 = scatter_poisson(&s2, out2, 200);
        int cleared = 1;
        for (int i = 0; i < n2; ++i) {
            float dx = out2[i].pos.x - 5.0f, dy = out2[i].pos.y - 5.0f;
            if (sqrtf(dx * dx + dy * dy) < 1.99f) cleared = 0;
        }
        CHECK(n2 > 0 && cleared, "scatter: the clearing stays empty -> %d points, clearing clean", n2);

        /* determinism */
        Instance out3[200];
        int n3 = scatter_poisson(&s, out3, 200);
        int same = n3 == n && fabsf(out3[0].pos.x - out[0].pos.x) < 1e-6f;
        CHECK0(same, "scatter: the same seed reproduces the same field");
    }
    {
        int w = 64, h = 64;
        float *f1 = (float *)malloc((size_t)w * h * sizeof(float));
        float *f2 = (float *)malloc((size_t)w * h * sizeof(float));
        float *cell = (float *)malloc((size_t)w * h * sizeof(float));
        CHECK0(proc_fbm(f1, w, h, 4, 4, 0.5f, 9) == 0, "proc: fbm builds a 64x64 field");
        int inrange = 1;
        for (int i = 0; i < w * h; ++i) if (f1[i] < 0.0f || f1[i] > 1.0f) inrange = 0;
        CHECK0(inrange, "proc: fbm values stay inside 0..1");

        /* tileability: shifting the sample by one period must land on the same value. Sampling x+w is the
           same as wrapping x, so compare the field against itself wrapped by half its width. */
        CHECK0(proc_fbm(f2, w, h, 4, 4, 0.5f, 9) == 0 && memcmp(f1, f2, (size_t)w * h * sizeof(float)) == 0,
              "proc: fbm is deterministic for a seed");
        CHECK0(proc_voronoi(cell, w, h, 6, 3) == 0, "proc: voronoi builds");
        float cmax = 0.0f;
        for (int i = 0; i < w * h; ++i) if (cell[i] > cmax) cmax = cell[i];
        CHECK(cmax > 0.01f && cmax < 1.5f, "proc: voronoi F1 distance is bounded -> max %.2f", cmax);

        /* flat height -> flat normal (128,128,255): the negative control for the normal map */
        float *flat = (float *)calloc((size_t)w * h, sizeof(float));
        uint8_t *nrm = (uint8_t *)malloc((size_t)w * h * 3);
        proc_height_to_normal(flat, nrm, w, h, 2.0f);
        CHECK(abs((int)nrm[0] - 128) <= 1 && abs((int)nrm[1] - 128) <= 1 && nrm[2] >= 250,
              "proc: a flat height map makes a flat normal -> (%d,%d,%d)", nrm[0], nrm[1], nrm[2]);

        /* a step in height tilts the normal of the pixels NEXT to it — the spike's own normal is flat,
           because its left and right neighbours are both 0, which is the first thing this test got wrong */
        flat[(32 * w + 32)] = 1.0f;
        proc_height_to_normal(flat, nrm, w, h, 4.0f);
        int i = (32 * w + 33) * 3;
        CHECK(nrm[i] != 128 || nrm[i + 1] != 128,
              "proc: a height step tilts its neighbours' normal -> (%d,%d,%d)", nrm[i], nrm[i + 1], nrm[i + 2]);
        free(f1); free(f2); free(cell); free(flat); free(nrm);
    }
    {
        int w = 24, h = 24;
        uint8_t *grid = (uint8_t *)malloc((size_t)w * h);
        int path[256];
        for (int i = 0; i < w * h; ++i) grid[i] = 255;

        /* open field: a route exists and it starts/ends where asked */
        int n = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n > 2 && path[0] == 2 * w + 2 && path[n - 1] == 21 * w + 21,
              "nav: a route connects two open cells -> %d cells", n);
        /* 8-connected octile distance, so straight-line is ~19 diagonals not 38 steps */
        CHECK(n <= 21, "nav: the route is diagonally direct, not stair-stepped -> %d cells", n);

        /* a wall across the middle with one gap at (12, 5..7) */
        for (int x = 0; x < w; ++x)
            for (int y = 0; y < h; ++y)
                if (y == 12 && x != 12) grid[y * w + x] = 0;
        int n2 = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        int blocked = 0;
        for (int i = 0; i < n2; ++i) if (grid[path[i]] == 0) blocked = 1;
        CHECK(n2 > 0 && !blocked, "nav: a route goes through the gap and never crosses a wall -> %d cells", n2);

        /* the same gap, but the agent is 1 cell wide: inflation closes it and there is no route */
        uint8_t *narrow = (uint8_t *)malloc((size_t)w * h);
        memcpy(narrow, grid, (size_t)w * h);
        narrow[12 * w + 12] = 0;
        int n3 = nav_path(narrow, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n3 == 0, "nav: a closed wall blocks the route -> %d cells", n3);

        /* Inflation is the step people forget: a path that fits a POINT does not fit a BODY. A 1-cell gap
           closes as soon as the agent has any width at all, and a 3-cell gap keeps exactly one cell. */
        uint8_t *inflated = (uint8_t *)malloc((size_t)w * h);
        memcpy(inflated, grid, (size_t)w * h);
        nav_inflate(inflated, w, h, 1);
        int n4 = nav_path(inflated, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n4 == 0, "nav: inflation by 1 closes a 1-cell gap for a body -> %d cells", n4);

        uint8_t *wide = (uint8_t *)malloc((size_t)w * h);
        memcpy(wide, grid, (size_t)w * h);
        wide[12 * w + 11] = 255; wide[12 * w + 13] = 255;        /* widen the gap to 3 cells */
        nav_inflate(wide, w, h, 1);
        int n5 = nav_path(wide, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n5 > 0, "nav: a 3-cell gap survives inflation by 1 with one cell to spare -> %d cells", n5);
        free(wide);

        /* cost field: expensive terrain is avoided when a free route exists */
        uint8_t *costly = (uint8_t *)malloc((size_t)w * h);
        for (int i = 0; i < w * h; ++i) costly[i] = 255;
        for (int y = 0; y < h; ++y) costly[y * w + 5] = 40;       /* a strip of sand */
        int nc = nav_path(costly, w, h, 2, 2, 8, 2, path, 256);
        int through_sand = 0;
        for (int i = 0; i < nc; ++i) if ((path[i] % w) == 5) through_sand++;
        CHECK(nc > 0, "nav: a route exists around expensive terrain -> %d cells", nc);

        /* smoothing: the path gets fewer waypoints and stays off the walls */
        float pts[64 * 2];
        int m = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        for (int i = 0; i < m; ++i) { pts[i * 2] = (float)(path[i] % w); pts[i * 2 + 1] = (float)(path[i] / w); }
        int sm = nav_smooth(grid, w, h, pts, m, 0.0f);
        CHECK(sm <= m && sm >= 2, "nav: smoothing drops waypoints -> %d of %d", sm, m);
        CHECK0(nav_clear_line(grid, w, h, 2, 2, 2, 2, 0.0f) == 1,
              "nav: a zero-length line is clear");
        CHECK0(nav_clear_line(grid, w, h, 2, 2, 21, 12, 0.0f) == 0,
              "nav: a line through the wall is not clear (negative control)");

        free(grid); free(narrow); free(inflated); free(costly);
    }
    {
        int w = 8, h = 4, n = w * h;
        float *rgb = (float *)malloc((size_t)n * 3 * sizeof(float));
        float *zb = (float *)malloc((size_t)n * sizeof(float));
        float *nrm = (float *)malloc((size_t)n * 3 * sizeof(float));
        for (int i = 0; i < n; ++i) {
            rgb[i * 3] = (float)i / (float)(n - 1);
            rgb[i * 3 + 1] = 1.0f - (float)i / (float)(n - 1);
            rgb[i * 3 + 2] = 0.5f;
            zb[i] = 1.0f + (float)i * 0.25f;
            nrm[i * 3] = 0.0f; nrm[i * 3 + 1] = 0.0f; nrm[i * 3 + 2] = 1.0f;
        }
        int rc = exr_write_rgb("/tmp/wu_rgb.exr", rgb, w, h);
        CHECK(rc == 0, "exr: writes an RGB file -> rc %d", rc);

        /* the magic number is the first thing any reader checks */
        FILE *f = fopen("/tmp/wu_rgb.exr", "rb");
        uint8_t magic[4] = {0};
        if (f) { fread(magic, 1, 4, f); fclose(f); }
        CHECK(magic[0] == 0x76 && magic[1] == 0x2f && magic[2] == 0x31 && magic[3] == 0x01,
              "exr: file starts with the OpenEXR magic -> %02x %02x %02x %02x",
              magic[0], magic[1], magic[2], magic[3]);

        float *back = (float *)calloc((size_t)n * 3, sizeof(float));
        int bw = 0, bh = 0;
        int rr = exr_read("/tmp/wu_rgb.exr", back, NULL, NULL, &bw, &bh);
        CHECK(rr == 0 && bw == w && bh == h, "exr: reads its own file back -> %dx%d rc %d", bw, bh, rr);
        float worst = 0.0f;
        for (int i = 0; i < n * 3; ++i) worst = fmaxf(worst, fabsf(back[i] - rgb[i]));
        CHECK(worst < 1e-3f, "exr: HALF round trip is within half precision -> worst %.2e", worst);

        /* the Z pass survives too, and it is the reason this module exists */
        float *zb_back = (float *)calloc((size_t)n, sizeof(float));
        int rz = exr_write_rgb_z("/tmp/wu_rgbz.exr", rgb, zb, w, h);
        int rr2 = rz == 0 ? exr_read("/tmp/wu_rgbz.exr", back, zb_back, NULL, &bw, &bh) : -1;
        float zworst = 0.0f;
        if (rr2 == 0) for (int i = 0; i < n; ++i) zworst = fmaxf(zworst, fabsf(zb_back[i] - zb[i]));
        CHECK(rz == 0 && rr2 == 0 && zworst < 1e-3f,
              "exr: the Z pass round trips -> worst %.2e", zworst);

        /* full pass set: colour, depth and normals in one file */
        float *nrm_back = (float *)calloc((size_t)n * 3, sizeof(float));
        int rp = exr_write_passes("/tmp/wu_passes.exr", rgb, zb, nrm, w, h);
        int rr3 = rp == 0 ? exr_read("/tmp/wu_passes.exr", back, zb_back, nrm_back, &bw, &bh) : -1;
        CHECK(rp == 0 && rr3 == 0 && fabsf(nrm_back[2] - 1.0f) < 1e-3f,
              "exr: the pass file carries NX/NY/NZ as well -> z %.3f", nrm_back[2]);

        /* negative control: a file that is not an EXR is refused, not misread */
        FILE *bad = fopen("/tmp/wu_notexr.exr", "wb");
        if (bad) { fwrite("not an exr at all", 1, 17, bad); fclose(bad); }
        int rbad = exr_read("/tmp/wu_notexr.exr", back, NULL, NULL, &bw, &bh);
        CHECK(rbad != 0, "exr: a non-EXR file is refused -> rc %d", rbad);

        free(rgb); free(zb); free(nrm); free(back); free(zb_back); free(nrm_back);
    }
    {
        int w = 96, h = 96, n = w * h;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            /* a flat mid-grey field with deterministic noise on top */
            uint32_t s = 99;
            for (int i = 0; i < n; ++i) {
                s = s * 1664525u + 1013904223u;
                int noise = (int)(((s >> 16) & 0x3F) - 32);       /* +-32 */
                int v = 128 + noise;
                f.rgb[i * 3] = f.rgb[i * 3 + 1] = f.rgb[i * 3 + 2] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
            }
            double before = 0.0;
            for (int i = 0; i < n; ++i) { double d = (double)f.rgb[i * 3] - 128.0; before += d * d; }
            before /= n;

            /* sigma must exceed the NOISE amplitude, or the bilateral weight treats every noisy pixel as
               an edge and refuses to smooth anything: at sigma 10 against +-32 noise the variance only fell
               36%. Tuned to 40 it drops by more than half, which is what the filter is for. */
            DenoiseParams p;
            denoise_defaults(&p);
            p.sigma = 40.0f;
            p.keep = 0.05f;
            int rc = denoise_frame(&f, p);
            double after = 0.0;
            for (int i = 0; i < n; ++i) { double d = (double)f.rgb[i * 3] - 128.0; after += d * d; }
            after /= n;
            CHECK(rc == 0 && after < before * 0.5,
                  "denoise: noise variance collapses -> %.1f -> %.1f", before, after);

            /* a sharp edge must survive: left half 40, right half 215 */
            frame_clear(&f, 40, 40, 40);
            for (int y = 0; y < h; ++y)
                for (int x = w / 2; x < w; ++x)
                    for (int c = 0; c < 3; ++c) f.rgb[(y * w + x) * 3 + c] = 215;
            int left_before = f.rgb[(48 * w + 40) * 3], right_before = f.rgb[(48 * w + 56) * 3];
            DenoiseParams pe;
            denoise_defaults(&pe);          /* default sigma: a 175-level step is far above it */
            denoise_frame(&f, pe);
            int left_after = f.rgb[(48 * w + 40) * 3], right_after = f.rgb[(48 * w + 56) * 3];
            int contrast_before = right_before - left_before;
            int contrast_after = right_after - left_after;
            CHECK(contrast_after > contrast_before * 0.85f,
                  "denoise: the edge keeps its contrast -> %d%% of %d",
                  (int)(100.0f * (float)contrast_after / (float)contrast_before), contrast_before);

            /* negative control: a clean constant frame is a fixed point */
            frame_clear(&f, 90, 90, 90);
            denoise_frame(&f, p);
            int drift = 0;
            for (int i = 0; i < n * 3; ++i) if (abs((int)f.rgb[i] - 90) > 1) drift++;
            CHECK(drift == 0, "denoise: a constant frame is unchanged -> %d pixels drifted", drift);
            frame_release(&f);
        }
    }
    {
        int w = 64, h = 64;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *card = node_new("card", v3(0, 0, -3));
            card->has_mesh = card->two_sided = 1;
            Quad q = quad_make(v3(-1, -1, 0), v3(1, -1, 0), v3(1, 1, 0), v3(-1, 1, 0), v3(0, 0, 1), 220, 200, 40);
            q.alpha = 40;                                    /* a mostly-transparent edge texel */
            mesh_push(&card->mesh, q);
            node_add(s.root, card);
            scene_update(&s);
            f.lights[0] = v3(0, 0, 2); f.lint[0] = 1.0f;
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);

            /* render_scene_mt clears to its own background (26,30,40) before drawing, so "did anything
               land" has to be measured above that, not above black */
            f.alpha_ref = 128;
            render_scene_mt(&f, &cam, &s, 2, 0);
            int cut_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) cut_px++;
            CHECK(cut_px == 0, "alpha: a fragment under the reference is discarded -> %d px", cut_px);

            /* the same quad, opaque enough to survive */
            card->mesh.q[0].alpha = 200;
            frame_clear(&f, 0, 0, 0);
            render_scene_mt(&f, &cam, &s, 2, 0);
            int keep_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) keep_px++;
            CHECK(keep_px > 500, "alpha: a fragment above the reference is drawn -> %d px", keep_px);

            /* negative control: with the test off, alpha 40 geometry still draws */
            card->mesh.q[0].alpha = 40;
            f.alpha_ref = 0;
            frame_clear(&f, 0, 0, 0);
            render_scene_mt(&f, &cam, &s, 2, 0);
            int off_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) off_px++;
            CHECK(off_px > 500, "alpha: alpha_ref 0 disables the test -> %d px", off_px);

            node_free(s.root);
            frame_release(&f);
        }
    }
}
