/* Contiguous run 3 of 3 carved out of one 900-line function. Cut at top-level block boundaries only; the block order is the original order. */

/* wu_tests_y4m_7 — test blocks 8..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_y4m_7_c(void)
{
    {
        /* ---- exposure belongs to the shot ----
           One albedo cannot serve two shots that see the same floor from different angles: brightening it until a
           shadow read in the props shot blew out the establishing shot. So the record carries the light, and this gate
           says the record is what decides: two shots of one film, different strengths, and the lit value follows the
           SHOT, not a constant. */
        FilmShot a, b;
        memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
        a.fov_deg = b.fov_deg = 55.0f;
        a.light.strength = 0.34f; a.light.dist = 14.0f;
        b.light.strength = 0.75f; b.light.dist = 9.0f;
        WuFilm *lf2 = film_new(4, 24.0f);
        film_add(lf2, 1.0f, 1, &a);
        film_add(lf2, 1.0f, 1, &b);

        float s0, d0, s1, d1, k0[3], f0[3], r0[3], k1[3], f1[3], r1[3];
        film_shot_light(lf2, 0, &s0, &d0, k0, f0, r0);
        film_shot_light(lf2, 1, &s1, &d1, k1, f1, r1);
        WuRig *ra = rig_new(4), *rb = rig_new(4);
        V3 subj = v3(0, 0.9f, -1.0f), face = v3(0, 0, 1);
        rig_three_point(ra, subj, d0, s0, v3(k0[0], k0[1], k0[2]), v3(f0[0], f0[1], f0[2]), v3(r0[0], r0[1], r0[2]));
        rig_three_point(rb, subj, d1, s1, v3(k1[0], k1[1], k1[2]), v3(f1[0], f1[1], f1[2]), v3(r1[0], r1[1], r1[2]));
        float la = rig_lit_value(ra, subj, face), lb = rig_lit_value(rb, subj, face);

        /* a shot that never set a light gets the default, so every film written before this field is unchanged */
        memset(&b.light, 0, sizeof b.light);
        WuFilm *lf3 = film_new(2, 24.0f);
        film_add(lf3, 1.0f, 1, &b);
        float sd, dd, kd[3], fd[3], rd[3];
        film_shot_light(lf3, 0, &sd, &dd, kd, fd, rd);
        /* 0.75/0.34 is 2.2× the strength but only 1.77× the lit value: ambient is a constant 0.22 added to every
           surface, so it compresses the ratio, and the two rigs sit at 14 m and 9 m. The gate asserts the ratio is
           clearly more than the 1.0 a constant would give, not the 2.2 the strengths would suggest — the difference
           between those two numbers is what ambient does, and pretending otherwise would hide it. */
        CHECK(fabsf(s0 - 0.34f) < 1e-6f && fabsf(s1 - 0.75f) < 1e-6f && lb > la * 1.7f &&
              fabsf(sd - 0.55f) < 1e-6f && fabsf(dd - 8.0f) < 1e-6f,
              "film: exposure comes from the shot -> 0.34 lights to %.2f, 0.75 to %.2f; an unset shot defaults to "
              "%.2f at %.0f m", (double)la, (double)lb, (double)sd, (double)dd);
        rig_free(ra); rig_free(rb); film_free(lf2); film_free(lf3);
    }
    {
        /* ---- a light with a size has a penumbra, and it widens with the blocker's distance ----
           The two defects left in the props shot — acne and a hard stair-stepped edge — are both "the light has no
           size". PCSS-lite: find the nearest blocker, widen the tap spacing by (gap / zblocker) · radius. The gate
           walks a line of floor points across the shadow edge and counts the samples that are PARTLY lit: with a
           point light (radius 0) the edge is binary, with a radius it is a ramp, and a blocker twice as far from the
           floor gives a wider ramp than one hugging it. */
        float soft_near = 0.0f, soft_far = 0.0f, soft_point = 0.0f;
        for (int which = 0; which < 3; ++which) {
            Frame pf;
            frame_alloc(&pf, 32, 24, 1);
            pf.lights[0] = v3(0.0f, 8.0f, 4.0f);
            pf.lint[0] = 60.0f;
            pf.shadow.pcf = 3;
            pf.shadow.pcf_texels = 1.0f;
            pf.shadow_radius = (which == 0) ? 0.0f : 0.55f;
            /* 0.8 m and 2.6 m above the floor, both well clear of it: at 0.25 m with a 0.25 m half-height the box sat
               ON the floor, the sampled line ran underneath it, and every sample was fully shadowed — no edge, so no
               penumbra to measure, and the first version of this test reported 0 for the near case. */
            float by = (which == 1) ? 0.8f : 2.6f;
            Scene ss;
            ss.root = node_new("root", v3(0, 0, 0));
            ss.count = 0;
            Node *blk = node_new("blk", v3(0.0f, by, -0.47f));
            if (blk) {
                blk->has_mesh = 1;
                mesh_init(&blk->mesh);
                mk_box(&blk->mesh, v3(0, 0, 0), v3(0.6f, 0.3f, 0.6f), 10, 10, 10);
                node_add(ss.root, blk);
            }
            scene_update(&ss);
            shadow_build(&pf, &ss, pf.lights[0], v3(0.0f, 1.0f, -1.5f), 192, 70.0f, 0.02f);
            node_free(ss.root);
            int partial = 0;
            for (int i = 0; i <= 120; ++i) {
                float t = (float)i / 120.0f;
                V3 pt = v3(-2.0f + 4.0f * t, 0.0f, -1.5f);   /* a line across the floor, through the shadow */
                float s = shadow_at_taps(&pf, pt, 3, 1.0f);
                if (s > 0.05f && s < 0.95f) partial++;
            }
            if (which == 0) soft_point = (float)partial;
            else if (which == 1) soft_near = (float)partial;
            else soft_far = (float)partial;
            frame_release(&pf);
        }
        CHECK(soft_far > soft_near && soft_near > soft_point && soft_far > soft_point + 2.0f,
              "shadow: a light with a radius has a penumbra that widens with the blocker's distance -> point light "
              "%0.f partly-lit samples, near blocker %.0f, far blocker %.0f",
              (double)soft_point, (double)soft_near, (double)soft_far);
    }
    {
        /* ---- motion blur by accumulation: exact where nothing moves, a smear where something does ---- */
        int n180 = shutter_samples(180.0f, 8), n360 = shutter_samples(360.0f, 8);
        int n0 = shutter_samples(0.0f, 8), ncap = shutter_samples(720.0f, 4);
        CHECK(n180 == 4 && n360 == 8 && n0 == 1 && ncap == 4,
              "shutter: 180 deg with a budget of 8 is 4 samples, 360 is 8, a closed shutter is 1, >360 clamps -> "
              "%d/%d/%d/%d", n180, n360, n0, ncap);

        float t1 = shutter_time(1.0f, 24.0f, 180.0f, 0, 1);
        float lo = shutter_time(1.0f, 24.0f, 180.0f, 0, 4);
        float hi = shutter_time(1.0f, 24.0f, 180.0f, 3, 4);
        CHECK(fabsf(t1 - 1.0f) < 1e-6f && lo < 1.0f && hi > 1.0f && fabsf((lo + hi) * 0.5f - 1.0f) < 0.02f,
              "shutter: one sample sits on t (%.4f); four straddle it (%.4f .. %.4f), centred on the frame",
              (double)t1, (double)lo, (double)hi);

        /* THE gate: averaging n copies of one image must return that image bit for bit, or every static shot pays
           for a feature that buys it nothing. */
        uint8_t src[24] = { 0, 17, 128, 255, 1, 2, 3, 200, 45, 90, 135, 180, 255, 0, 7, 33, 66, 99, 132, 165, 198,
                            231, 12, 24 };
        double acc[24];
        uint8_t out[24];
        shutter_clear(acc, 24);
        for (int s = 0; s < 3; ++s) shutter_add(acc, src, 24);
        shutter_resolve(acc, 3, out, 24);
        int exact = memcmp(src, out, 24) == 0;

        uint8_t black[3] = { 0, 0, 0 }, white[3] = { 255, 255, 255 }, mid[3];
        double acc2[3];
        shutter_clear(acc2, 3);
        shutter_add(acc2, black, 3);
        shutter_add(acc2, white, 3);
        shutter_resolve(acc2, 2, mid, 3);
        /* Averaging is not the same as blurring, and the difference is what the feature is FOR: two renders of a box
           at two positions must produce values BETWEEN them — coverage the box never occupied in either frame. This
           renders the same box twice, one metre apart, and looks for pixels that are neither background nor box. */
        Frame fa2, fb2;
        int ok_a = frame_alloc(&fa2, 96, 72, 1);
        int ok_b = frame_alloc(&fb2, 96, 72, 1);
        Mesh bm;
        mesh_init(&bm);
        mk_box(&bm, v3(0, 0, 0), v3(0.45f, 0.45f, 0.45f), 240, 40, 40);
        Cam bc = cam_make(v3(0.0f, 1.2f, 5.0f), v3(0.0f, 0.6f, 0.0f), 50.0f, 96, 72);
        M4 m1 = m4_identity();
        m1.m[3] = -0.9f; m1.m[7] = 0.6f; m1.m[11] = 0.0f;
        M4 m2b = m4_identity();
        m2b.m[3] = 0.9f; m2b.m[7] = 0.6f; m2b.m[11] = 0.0f;
        int between = 0;
        if (ok_a && ok_b) {
            int npx = 96 * 72 * 3;
            double *acc3 = (double *)calloc((size_t)npx, sizeof(double));
            frame_clear(&fa2, 20, 20, 20);
            /* `alb` is malloc'd by frame_alloc and deliberately NOT cleared by frame_clear — it doubles as the ink mask,
               and zeroing it makes the background read as ink. That is right for the engine and wrong for a test that
               averages the whole buffer: averaging uninitialised heap measures the allocator, not the shutter. This
               test's pixel count moved 778 -> 1607 -> 12 while unrelated structs changed size, which is how it was
               found. The fixture owns its background. */
            memset(fa2.alb, 20, (size_t)96 * 72 * 3);
            draw_mesh_deferred(&fa2, &bc, &bm, m1, 0);
            frame_clear(&fb2, 20, 20, 20);
            memset(fb2.alb, 20, (size_t)96 * 72 * 3);
            draw_mesh_deferred(&fb2, &bc, &bm, m2b, 0);
            if (acc3) {
                shutter_clear(acc3, npx);
                shutter_add(acc3, fa2.alb, npx);
                shutter_add(acc3, fb2.alb, npx);
                uint8_t *avg = (uint8_t *)calloc((size_t)npx, 1);
                if (avg) {
                    shutter_resolve(acc3, 2, avg, npx);
                    /* a pixel that is neither the (20,20,20) background nor the (240,40,40) box anywhere in the middle
                       band must have been produced by the average alone */
                    for (int i = 0; i < 96 * 72; ++i) {
                        int r = avg[i * 3], g = avg[i * 3 + 1];
                        if (g > 22 && g < 38 && r > 100 && r < 200) between++;
                    }
                    free(avg);
                }
                free(acc3);
            }
        }
        CHECK(exact && mid[0] == 128 && between > 30,
              "shutter: one image averages back to itself (%d), black+white rounds to 128 not 127 (%d), and two "
              "positions of a box produce %d pixels that are neither", exact, mid[0], between);
        frame_release(&fa2);
        frame_release(&fb2);
        mesh_free(&bm);
    }
}
