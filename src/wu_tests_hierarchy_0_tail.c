/* wu_tests_hierarchy_0_tail — the tail of wu_test_hierarchy_0, cut at a top-level block boundary in call order. The unit was still over the doctrine's
   ceiling for a test function; the suite's output is unchanged because the parent calls it in the same position. */
#include "wu_tests.h"

void wu_test_hierarchy_0_tail(void)
{
    {
        Mesh m;
        mesh_init(&m);
        mk_sphere(&m, v3(0, 0, 0), 0.75f, 16, 12, 200, 200, 200);
        float lo = 1e9f, hi = 0.0f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                float r = vlen((*mesh_at(&m, i)).v[k]);
                if (r < lo) lo = r;
                if (r > hi) hi = r;
            }
        CHECK(m.n == 16 * 12 && fabsf(lo - 0.75f) < 1e-4f && fabsf(hi - 0.75f) < 1e-4f,
              "model: sphere on radius r -> %d quads, r %.4f..%.4f", m.n, lo, hi);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        mk_capsule(&m, v3(0, 0, 0), 0.4f, 0.9f, 12, 6, 180, 180, 180);
        float top = -1e9f, bot = 1e9f, capmax = 0.0f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = (*mesh_at(&m, i)).v[k];
                if (p.y > top) top = p.y;
                if (p.y < bot) bot = p.y;
                if (p.y > 0.9f + 0.2f) {
                    float r = sqrtf(p.x * p.x + p.z * p.z);
                    if (r > capmax) capmax = r;
                }
            }
        CHECK(fabsf(top - 1.3f) < 1e-4f && fabsf(bot + 1.3f) < 1e-4f,
              "model: capsule height = 2(hh+r) -> %.3f..%.3f", bot, top);
        CHECK(capmax < 0.3999f, "model: capsule cap is hemispherical -> cap r %.3f", capmax);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        mk_torus(&m, v3(0, 0, 0), 0.9f, 0.25f, 16, 10, 190, 190, 190);
        float err = 0.0f, minrho = 1e9f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = (*mesh_at(&m, i)).v[k];
                float rho = sqrtf(p.x * p.x + p.z * p.z);
                float e = fabsf((rho - 0.9f) * (rho - 0.9f) + p.y * p.y - 0.0625f);
                if (e > err) err = e;
                if (rho < minrho) minrho = rho;
            }
        CHECK(err < 1e-3f && minrho > 0.64f, "model: torus tube r everywhere -> dev %.1e, hole %.3f", err, minrho);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        float prof[8] = {0.0f, 0.0f, 0.35f, 0.1f, 0.25f, 0.9f, 0.4f, 1.2f};
        mk_lathe(&m, v3(0, 0, 0), prof, 4, 14, 190, 170, 140);
        float maxr = 0.0f, maxy = -1e9f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = (*mesh_at(&m, i)).v[k];
                float r = sqrtf(p.x * p.x + p.z * p.z);
                if (r > maxr) maxr = r;
                if (p.y > maxy) maxy = p.y;
            }
        CHECK(fabsf(maxr - 0.4f) < 1e-4f && fabsf(maxy - 1.2f) < 1e-4f,
              "model: lathe follows its profile -> r %.3f h %.3f", maxr, maxy);
        mesh_free(&m);
    }
    {
        int kinds[7] = {EASE_LINEAR, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE};
        int ends_ok = 1;
        for (int i = 0; i < 7; ++i) {
            if (fabsf(ease(0.0f, kinds[i])) > 1e-5f || fabsf(ease(1.0f, kinds[i]) - 1.0f) > 1e-5f) ends_ok = 0;
        }
        CHECK0(ends_ok, "ease: all 7 curves hit 0 and 1 exactly");

        /* EASE_IN must lag linear, EASE_OUT must lead it, in the middle of the move */
        CHECK(ease(0.4f, EASE_IN) < 0.4f && ease(0.4f, EASE_OUT) > 0.4f,
              "ease: in lags and out leads -> %.2f / %.2f", ease(0.4f, EASE_IN), ease(0.4f, EASE_OUT));
        float peak = 0.0f;
        for (int i = 0; i <= 100; ++i) { float v = ease((float)i / 100.0f, EASE_BACK); if (v > peak) peak = v; }
        CHECK(peak > 1.02f, "ease: back overshoots for anticipation -> peak %.3f", peak);
        CHECK(fabsf(ease(0.5f, EASE_INOUT) - 0.5f) < 0.02f, "ease: inout is symmetric at the midpoint -> %.3f",
              ease(0.5f, EASE_INOUT));

        /* on twos at 24 fps: 12 poses per second, each held for 2 frames */
        float h0 = hold_time(0.0f, 24.0f, 2), h1 = hold_time(1.0f / 24.0f, 24.0f, 2),
              h2 = hold_time(2.0f / 24.0f, 24.0f, 2), h3 = hold_time(3.0f / 24.0f, 24.0f, 2);
        CHECK(h0 == 0.0f && h1 == 0.0f && fabsf(h2 - 2.0f / 24.0f) < 1e-6f && fabsf(h3 - 2.0f / 24.0f) < 1e-6f,
              "on twos: poses hold for 2 frames -> %.4f %.4f %.4f %.4f", h0, h1, h2, h3);
        {
            int changes = 0;
            float prev = hold_time(0.0f, 24.0f, 2);
            for (int f = 0; f < 24; ++f) {
                float v = hold_time((float)f / 24.0f, 24.0f, 2);
                if (v != prev) changes++;
                prev = v;
            }
            CHECK(changes == 11, "on twos: 12 distinct poses in a second -> %d changes", changes);
        }

        /* squash and stretch must preserve volume at every speed */
        float worst = 0.0f;
        for (int i = 0; i <= 40; ++i) {
            Squash q = squash_stretch((float)i * 0.1f, 0.35f);
            float vol = q.sx * q.sx * q.sy;
            if (fabsf(vol - 1.0f) > worst) worst = fabsf(vol - 1.0f);
        }
        CHECK(worst < 1e-5f, "squash: volume preserved across 0..4 speed -> worst dev %.1e", worst);
        Squash fast = squash_stretch(2.0f, 0.35f);
        CHECK(fast.sy > 1.0f && fast.sx < 1.0f, "squash: fast motion stretches and narrows -> sy %.2f sx %.2f",
              fast.sy, fast.sx);

        /* follow-through: the spring must overshoot, then settle — a dead spring is a bug */
        Spring sp = {0.0f, 0.0f, 1.0f, 120.0f, 9.0f};
        float peak_x = 0.0f;
        for (int i = 0; i < 240; ++i) { spring_step(&sp, 1.0f / 60.0f); if (sp.x > peak_x) peak_x = sp.x; }
        CHECK(peak_x > 1.03f, "spring: overshoots its target -> peak %.3f", peak_x);
        CHECK(fabsf(sp.x - 1.0f) < 0.02f, "spring: settles within 2%% -> %.4f", sp.x);

        /* two-bone IK: a reachable target is hit, an unreachable one clamps to full extension */
        V2f root = {0.0f, 0.0f}, tgt = {1.0f, 0.6f}, elbow;
        V2f end = ik2(root, tgt, 0.8f, 0.7f, 1, &elbow);
        CHECK(fabsf(end.x - tgt.x) < 1e-4f && fabsf(end.y - tgt.y) < 1e-4f,
              "ik: reaches a reachable target -> (%.3f %.3f)", end.x, end.y);
        CHECK(fabsf(sqrtf(elbow.x * elbow.x + elbow.y * elbow.y) - 0.8f) < 1e-4f,
              "ik: elbow sits exactly one bone-length from the root -> %.4f",
              sqrtf(elbow.x * elbow.x + elbow.y * elbow.y));
        V2f far = {5.0f, 0.0f};
        V2f end2 = ik2(root, far, 0.8f, 0.7f, 1, &elbow);
        CHECK(fabsf(sqrtf(end2.x * end2.x + end2.y * end2.y) - 1.5f) < 1e-4f,
              "ik: unreachable target clamps to l1+l2 -> %.4f", sqrtf(end2.x * end2.x + end2.y * end2.y));

        /* line boil: deterministic, different per frame, bounded by the amplitude */
        V3 b1 = boil_offset(7, 42, 0.01f), b2 = boil_offset(7, 42, 0.01f), b3 = boil_offset(8, 42, 0.01f);
        CHECK0(b1.x == b2.x && b1.y == b2.y, "boil: same frame and seed reproduce exactly");
        CHECK(b1.x != b3.x || b1.y != b3.y, "boil: consecutive frames differ -> (%.4f %.4f) vs (%.4f %.4f)",
              b1.x, b1.y, b3.x, b3.y);
        int bounded = 1;
        for (uint32_t f = 0; f < 200; ++f) {
            V3 b = boil_offset(f, 7, 0.02f);
            if (fabsf(b.x) > 0.0201f || fabsf(b.y) > 0.0201f) bounded = 0;
        }
        CHECK0(bounded, "boil: stays inside its amplitude over 200 frames");
    }
}
