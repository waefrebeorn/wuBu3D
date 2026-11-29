/* wu_tests_particles_12 — the particle pool: emission by rate, the ramp, lifetime end, additive blending, frame lighting, spawn volume, determinism.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_particles_12(void)
{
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
}
