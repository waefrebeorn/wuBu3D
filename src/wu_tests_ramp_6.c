/* wu_tests_ramp_6 — test blocks 7..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_ramp_6(void)
{
    {
        /* ---- the tone ramp: a band is a colour decision, and the identity is a pass-through ---- */
        float alb[3] = { 0.80f, 0.52f, 0.40f };      /* warm skin, so the hue shift is measurable */
        float o[3];

        ToneRamp id;
        ramp_identity(&id);
        int same = 1, steps = 0;
        for (int s = 0; s <= 20; ++s) {
            float t = (float)s / 20.0f;
            ramp_shade(&id, t, 0.0f, alb, o);
            steps++;
            if (o[0] != alb[0] || o[1] != alb[1] || o[2] != alb[2]) same = 0;
        }
        CHECK(same && steps == 21,
              "ramp: identity passes the albedo through bitwise at 21 tones -> %d/%d", same, steps);

        /* With banding on, the same tone must NOT come back unchanged: that is the control the identity lacks. */
        ToneRamp r;
        ramp_identity(&r);
        r.n = 0;
        ramp_add(&r, 0.00f, 0.55f, 0.60f, 0.78f);    /* cool shadow */
        ramp_add(&r, 0.42f, 0.90f, 0.78f, 0.66f);    /* mid */
        ramp_add(&r, 0.74f, 1.12f, 1.02f, 0.86f);    /* warm light */
        ramp_shade(&r, 0.10f, 0.0f, alb, o);
        float alb_ratio = alb[1] / alb[2];           /* green over blue */
        float sh_ratio = o[1] / o[2];
        CHECK(r.n == 3 && fabsf(o[0] - 0.44f) < 1e-5f && fabsf(o[1] - 0.312f) < 1e-5f,
              "ramp: the shadow band is a tinted multiply, not a dim -> %.3f %.3f %.3f", o[0], o[1], o[2]);
        CHECK(fabsf(alb_ratio - 1.3f) < 1e-4f && fabsf(sh_ratio - 1.0f) < 1e-4f,
              "ramp: the shadow band shifts hue (g/b %.3f -> %.3f), which a scalar multiply cannot do",
              (double)alb_ratio, (double)sh_ratio);

        /* Half-open boundaries, the same rule wu_cut uses: a tone exactly on a boundary belongs to the band
           starting there, so no tone can ever fall between bands. */
        int b30 = ramp_band_at(&r, 0.30f), b42 = ramp_band_at(&r, 0.42f), b74 = ramp_band_at(&r, 0.74f);
        int b1 = ramp_band_at(&r, 1.0f), bneg = ramp_band_at(&r, -3.0f);
        CHECK(b30 == 0 && b42 == 1 && b74 == 2 && b1 == 2 && bneg == 0,
              "ramp: bands are half-open [at, next) and clamp -> %d/%d/%d/%d/%d", b30, b42, b74, b1, bneg);

        /* The anti-aliasing gate: the SAME tone gives a hard 1.0 on a flat surface and 0.7 when the tone's
           screen-space derivative is known. If width were ignored these two would be equal. */
        float hard = ramp_edge(0.43f, 0.42f, 0.0f, 0.0f);
        float soft = ramp_edge(0.43f, 0.42f, 0.0f, 0.05f);
        float mid_half = ramp_edge(0.42f, 0.42f, 0.0f, 0.05f);
        CHECK(fabsf(hard - 1.0f) < 1e-6f && fabsf(soft - 0.7f) < 1e-6f && fabsf(mid_half - 0.5f) < 1e-6f,
              "ramp: a band edge is 1 px soft from the tone derivative, not from geometry -> hard %.2f, soft %.2f, at-threshold %.2f",
              hard, soft, mid_half);

        /* Half-lambert: one formula, k=0 keeps the terminator at N.L=0 and k=1 moves it to 180 degrees. */
        float w0 = ramp_wrap(-1.0f, 0.0f), w1 = ramp_wrap(0.0f, 1.0f), w2 = ramp_wrap(1.0f, 1.0f);
        float w3 = ramp_wrap(-1.0f, 2.0f);
        int mono = 1;
        float prev = -1.0f;
        for (int s = 0; s <= 10; ++s) {
            float v = ramp_wrap(-1.0f + 0.2f * (float)s, 1.0f);
            if (v < prev) mono = 0;
            prev = v;
        }
        CHECK(fabsf(w0) < 1e-6f && fabsf(w1 - 0.5f) < 1e-6f && fabsf(w2 - 1.0f) < 1e-6f &&
              fabsf(w3 - 0.333333f) < 1e-4f && mono,
              "ramp: wrap k=0/1/2 -> %.3f %.3f %.3f %.3f, monotone %d", w0, w1, w2, (double)w3, mono);

        /* Capacity and ordering are refusals, not silent reordering. */
        ToneRamp full;
        ramp_identity(&full);
        full.n = 0;
        int added = 0;
        for (int k = 0; k < 8; ++k) added += ramp_add(&full, 0.1f * (float)k, 1.0f, 1.0f, 1.0f);
        int ninth = ramp_add(&full, 0.85f, 1.0f, 1.0f, 1.0f);
        int backward = ramp_add(&full, 0.05f, 1.0f, 1.0f, 1.0f);
        CHECK(added == 8 && ninth == 0 && backward == 0 && full.n == 8,
              "ramp: 8 bands fit, a 9th and a backward start are refused -> %d/%d/%d/%d",
              added, ninth, backward, full.n);
    }
    {
        /* ---- strand specular: the highlight of a cylinder, which a surface NDF cannot make ---- */
        V3 T = v3(1, 0, 0), N = v3(0, 1, 0), Vv = v3(0, 1, 0);

        /* Light and eye both perpendicular to the strand: full band. */
        float s1 = brdf_strand_spec(T, v3(0, 1, 0), Vv, 50.0f);
        /* Looking straight down the strand: no band at all. */
        float s2 = brdf_strand_spec(T, v3(1, 0, 0), Vv, 50.0f);
        /* 45 degrees either side: the dark gap that makes real hair read as banded rather than as a blob. */
        float s3 = brdf_strand_spec(T, vnorm(v3(1, 1, 0)), vnorm(v3(1, -1, 0)), 50.0f);
        CHECK(fabsf(s1 - 1.0f) < 1e-6f && s2 == 0.0f && s3 == 0.0f,
              "brdf: strand spec is 1.00 perpendicular and 0 at 0/45 degrees -> %.3f %.3f %.3f",
              s1, s2, s3);

        /* The point of having it: at a light in the surface plane the Lambert term is 0 while the strand term is
           fully lit, which is why hair flares at grazing angles and a normal-based lobe does not. */
        float lam = clampf(vdot(N, v3(0, 0, 1)), 0.0f, 1.0f);
        float s4 = brdf_strand_spec(T, v3(0, 0, 1), Vv, 50.0f);
        CHECK(lam == 0.0f && fabsf(s4 - 1.0f) < 1e-6f,
              "brdf: strand spec is lit (%.2f) where the surface term is dark (%.2f)", s4, lam);

        /* Two lobes on displaced tangents must give two peaks: that is what makes game hair read as layered.
           The single lobe is the control — one peak, and its position must not depend on the sweep. */
        /* Counting local maxima kept lying: a sharp lobe has a plateau of bit-identical samples at its top, and any
           neighbour test either splits the plateau into several peaks or misses it. So the claim is stated as the
           thing that actually matters and cannot depend on float ripple: ONE lobe puts its maximum on one side of
           the strand only, and TWO displaced lobes put a substantial maximum on BOTH sides, far apart. */
        float ang_lo = 0.0f, ang_hi = 0.0f, best_lo = 0.0f, best_hi = 0.0f;
        float one_lo = 0.0f, one_hi = 0.0f;
        for (int i = 0; i <= 180; ++i) {
            float ph = -1.5707963f + 3.1415927f * (float)i / 180.0f;
            V3 L = v3(sinf(ph), cosf(ph), 0.0f);
            float pair = brdf_hair_lobe(T, N, L, Vv, 0.35f, 40.0f) +
                         0.6f * brdf_hair_lobe(T, N, L, Vv, -0.35f, 10.0f);
            float one = brdf_hair_lobe(T, N, L, Vv, 0.35f, 40.0f);
            if (ph < 0.0f) {
                if (pair > best_lo) { best_lo = pair; ang_lo = ph; }
                if (one > one_lo) one_lo = one;
            } else {
                if (pair > best_hi) { best_hi = pair; ang_hi = ph; }
                if (one > one_hi) one_hi = one;
            }
        }
        CHECK(best_lo > 0.05f && best_hi > 0.05f && (ang_hi - ang_lo) > 1.0f && one_hi < 0.01f,
              "brdf: two displaced lobes peak on BOTH sides (%.2f at %.2f, %.2f at %.2f rad, %.0f deg apart) "
              "while one lobe is one-sided (%.3f on the far side)",
              best_lo, (double)ang_lo, best_hi, (double)ang_hi,
              (double)((ang_hi - ang_lo) * 57.2958f), one_hi);

        /* Charlie sheen: a real lobe, so it sees the light. The old scalar sheen is blind to L by construction —
           same value for both lights — which is the comparison that makes this a fix and not a rename. */
        /* Geometry chosen by evaluating the model first, so neither light sits in the degenerate H = N case where
           Charlie's D is legitimately almost zero: 0.148 and 0.067, 55% apart and both firmly lit. */
        V3 Vc = vnorm(v3(0.70f, 0.35f, 0.62f));
        V3 L1 = vnorm(v3(-0.55f, 0.55f, 0.63f));
        V3 L2 = vnorm(v3(0.42f, 0.80f, -0.43f));
        float c1 = brdf_sheen_charlie(N, L1, Vc, vnorm(vadd(L1, Vc)), 0.5f);
        float c2 = brdf_sheen_charlie(N, L2, Vc, vnorm(vadd(L2, Vc)), 0.5f);
        float c1_swapped = brdf_sheen_charlie(N, Vc, L1, vnorm(vadd(L1, Vc)), 0.5f);
        float old_sheen = brdf_sheen(vdot(N, Vc), 0.5f, 1.0f);
        float rel = fabsf(c1 - c2) / (c1 > c2 ? c1 : c2 + 1e-9f);
        CHECK(fabsf(c1 - 0.1479f) < 5e-4f && fabsf(c2 - 0.0671f) < 5e-4f && rel > 0.05f && fabsf(c1 - c1_swapped) < 1e-6f,
              "brdf: charlie sheen sees the light (%.4f vs %.4f, %.0f%% apart) and is reciprocal (%.4f), "
              "where the old sheen is a constant %.4f for both", c1, c2, rel * 100.0f, c1_swapped, old_sheen);
    }
    wu_test_ramp_6_tail();   /* the tail of this unit lives in wu_tests_ramp_6_tail.c */
    wu_test_ramp_6_b();   /* the tail of this unit lives in wu_tests_ramp_6_b.c */
}
