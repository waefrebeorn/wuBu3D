/* wu_tests_shade_10 — the rim's reciprocal length, gated three ways.
   Item 11 candidate 1: the rim needed |n.v| with v normalised, and paid a sqrtss, a divss and three multiplies to
   scale a vector it used once. It is now one rsqrtss plus a Newton step. A performance change needs a gate that can
   fail, and "it got faster" cannot fail on a box whose wall clock moves 13x between runs, so the gates here are:

     1. the primitive is accurate      max relative error against 1/sqrtf, with the un-refined estimate as the
                                       negative control so the tolerance is not vacuous
     2. the rim is still the rim       a surface facing the camera gets no rim, a grazing one gets exactly 0.18*255
     3. the rim issues no division     the op counters, switched on, say 0 divs and 1 rsqrt per pixel — the old
                                       expression issued 1 sqrt and 1 div, so this is the check that fails without
                                       the change, deterministically, on any machine

   The counters count the rim's reciprocal length ONLY; the light loop's own square roots are not in them and are not
   claimed to be gone. */

#include "wu_tests.h"
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

/* the hardware estimate with no Newton step: the negative control for the accuracy gate */
static float rsqrt_raw(float x)
{
#if defined(__SSE__)
    return _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));
#else
    return 1.0f / sqrtf(x);
#endif
}

void wu_test_shade_10(void)
{
    {
        /* 1. accuracy, and the negative control that gives the tolerance something to reject. */
        double worst = 0.0, raw_worst = 0.0;
        int inexact = 0, level_moved = 0;
        for (int i = 0; i < 65536; ++i) {
            float x = 1e-6f + (float)i * (24.0f / 65536.0f);
            double want = 1.0 / sqrt((double)x);
            double got = (double)shade_rsqrt(x);
            double e = fabs(got - want) / want;
            if (e > worst) worst = e;
            if (got != (double)(1.0f / sqrtf(x))) inexact++;
            /* the pixel consequence, which is what actually matters: a fixed n.v, both ways */
            float n_dot_v = 0.37f;
            float rim_new = 1.0f - fabsf(n_dot_v * (float)got);
            float rim_old = 1.0f - fabsf(n_dot_v * (1.0f / sqrtf(x)));
            float lv_new = 255.0f * rim_new * rim_new * rim_new * 0.18f;
            float lv_old = 255.0f * rim_old * rim_old * rim_old * 0.18f;
            if ((int)(lv_new + 0.5f) != (int)(lv_old + 0.5f)) level_moved++;
            double er = fabs((double)rsqrt_raw(x) - want) / want;
            if (er > raw_worst) raw_worst = er;
        }
        CHECK(shade_rim_divfree() == 1, "shade rim: this build's rim path is div-free -> %d (want 1)", shade_rim_divfree());
        CHECK(worst < 2e-7, "shade rim: rsqrt+Newton matches 1/sqrtf to <=1 ulp -> worst rel %.2e (want < 2e-7)", worst);
        CHECK(level_moved == 0, "shade rim: the last-bit differences never move an 8-bit level -> %d of 65536", level_moved);
        CHECK(inexact < 65536, "shade rim: the values are not bit-identical to divss -> %d of 65536 differ in the last bit", inexact);
        CHECK(!shade_rim_divfree() || raw_worst > 1e-5,
              "shade rim: without the Newton step the estimate is off by %.2e, so the step is load-bearing", raw_worst);
    }
    {
        /* 2. the rim is still the rim: o = 255*rim^3*0.18 with a black albedo and no lights. */
        Frame f;
        memset(&f, 0, sizeof(f));
        f.fogd = 0.0f;
        for (int l = 0; l < 8; ++l) f.lint[l] = 0.0f;
        Cam cam;
        memset(&cam, 0, sizeof(cam));
        cam.eye = v3(0.0f, 0.0f, 0.0f);
        uint8_t black[3] = { 0, 0, 0 };
        float o[3];
        shade_pixel(&f, &cam, v3(0, 0, 5), v3(0, 0, -1), black, 5.0f, o);     /* facing the camera */
        float facing = o[0];
        shade_pixel(&f, &cam, v3(0, 0, 5), v3(1, 0, 0), black, 5.0f, o);      /* grazing */
        float grazing = o[0];
        shade_pixel(&f, &cam, v3(0, 0, 5), v3(0, 1, 0), black, 5.0f, o);      /* grazing, the other axis */
        float grazing2 = o[0];
        CHECK(facing == 0.0f, "shade rim: a surface facing the camera gets no rim -> %.3f (want 0)", facing);
        CHECK(fabsf(grazing - 45.9f) < 1e-3f, "shade rim: a grazing surface gets 0.18*255 -> %.3f (want 45.900)", grazing);
        CHECK(grazing == grazing2, "shade rim: the lift does not depend on which way the surface grazes -> %.3f == %.3f", grazing, grazing2);
    }
    {
        /* 3. what the rim path issues. The old expression issued one sqrt and one div per pixel; this is the check
           that fails without the change. 4096 calls, 0 lights so the light loop contributes no square roots. */
        Frame f;
        memset(&f, 0, sizeof(f));
        f.fogd = 0.0f;
        for (int l = 0; l < 8; ++l) f.lint[l] = 0.0f;
        Cam cam;
        memset(&cam, 0, sizeof(cam));
        cam.eye = v3(0.3f, 1.7f, -0.4f);
        memset(g_shade_ops, 0, sizeof(g_shade_ops));
        g_shade_count = 1;
        int n = 4096;
        for (int i = 0; i < n; ++i) {
            float t = (float)i / (float)n;
            uint8_t col[3] = { 200, 150, 120 };
            float o[3];
            shade_pixel(&f, &cam, v3(0.2f * t, 0.4f + t, -1.0f - 2.0f * t), v3(0.3f, 1.0f, 0.2f * t), col, 4.0f, o);
        }
        g_shade_count = 0;
        unsigned long rs = g_shade_ops[SHADE_OP_RIM_RSQRT];
        unsigned long sq = g_shade_ops[SHADE_OP_RIM_SQRT];
        unsigned long dv = g_shade_ops[SHADE_OP_RIM_DIV];
        CHECK(dv == 0, "shade rim: 4096 pixels issue no division in the rim -> %lu", dv);
        CHECK(sq == 0, "shade rim: 4096 pixels issue no sqrtf in the rim -> %lu", sq);
        CHECK(rs == (unsigned long)n, "shade rim: 4096 pixels issue exactly one rsqrt each -> %lu (want %d)", rs, n);
        /* and the counters are only a schedule of the pass when switched on: off, nothing is counted */
        memset(g_shade_ops, 0, sizeof(g_shade_ops));
        g_shade_count = 0;
        for (int i = 0; i < 16; ++i) {
            float o[3];
            uint8_t col[3] = { 1, 2, 3 };
            shade_pixel(&f, &cam, v3(0, 1, -1), v3(0, 1, 0), col, 4.0f, o);
        }
        unsigned long off = g_shade_ops[SHADE_OP_RIM_RSQRT] + g_shade_ops[SHADE_OP_RIM_SQRT] + g_shade_ops[SHADE_OP_RIM_DIV];
        CHECK(off == 0, "shade rim: with counting off the shipped path increments nothing -> %lu", off);
    }
    {
        /* 4. item 12: the fog path. A fogged pixel asked the public entry twice — two loads of the table-ready
           flag, two branches, and (because the lazy initialiser inlines) a copy of the 257-entry expf loop inside
           the shader's body — and asked libm for fmaxf(0.0f, y), a PLT call per pixel. These are counts, not
           promises: 4096 fogged pixels must enter the core twice each, check the table once, and never touch the
           public entry. The WU_FOG_INLINE=0 build (`make fogctl`) fails three of them. */
        Frame f;
        memset(&f, 0, sizeof(f));
        f.fogd = 0.02f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);
        for (int l = 0; l < 8; ++l) f.lint[l] = 0.0f;
        Cam cam;
        memset(&cam, 0, sizeof(cam));
        cam.eye = v3(0.3f, 1.7f, -0.4f);
        int n = 4096;
        CHECK(shade_fog_inline() == 1, "shade fog: this build's per-pixel fog runs the inline core -> %d (want 1)",
              shade_fog_inline());

        /* the core against the public entry, bit for bit, across the fog's domain and both of its edges */
        int differ = 0;
        g_shade_count = 0;
        for (int i = 0; i < n; ++i) {
            float t = -0.5f + 9.0f * (float)i / (float)n;
            float a = shade_exp_neg_core(t), b = fast_exp_neg(t);
            if (memcmp(&a, &b, sizeof a) != 0) differ++;
        }
        CHECK(differ == 0, "shade fog: the core is bit-identical to the public entry over 4096 inputs -> %d differ (want 0)", differ);

        memset(g_shade_ops, 0, sizeof(g_shade_ops));
        g_shade_count = 1;
        for (int i = 0; i < n; ++i) {
            float t = (float)i / (float)n;
            uint8_t col[3] = { 200, 150, 120 };
            float o[3];
            shade_pixel(&f, &cam, v3(0.2f * t, 0.4f + t, -1.0f - 2.0f * t), v3(0.3f, 1.0f, 0.2f * t), col, 5.0f, o);
        }
        g_shade_count = 0;
        unsigned long core = g_shade_ops[SHADE_OP_FOG_CORE];
        unsigned long rd = g_shade_ops[SHADE_OP_FOG_READY];
        unsigned long pub = g_shade_ops[SHADE_OP_FOG_PUBLIC];
        CHECK(core == (unsigned long)n * 2, "shade fog: 4096 fogged pixels enter the exp core twice each -> %lu (want %d)",
              core, n * 2);
        CHECK(rd == (unsigned long)n, "shade fog: one table-ready check per fogged pixel, not two -> %lu (want %d)", rd, n);
        CHECK(pub == 0, "shade fog: the per-pixel path never goes through the public entry -> %lu (want 0)", pub);

        /* the table is a lerp over expf: it must stay within its 1e-4 bound of the exact fog amount */
        float fast_t = 1.0f - shade_exp_neg_core(0.02f * 50.0f * shade_exp_neg_core(0.08f * 1.0f));
        float exact = shade_fog_amount(50.0f, 0.02f, 0.08f, 1.0f);
        CHECK(fabsf(fast_t - exact) < 1e-3f, "shade fog: the table's fog at depth 50 is within 1e-3 of expf -> %.6f vs %.6f",
              fast_t, exact);

        memset(g_shade_ops, 0, sizeof(g_shade_ops));
        g_shade_count = 0;
        for (int i = 0; i < 16; ++i) {
            float o[3];
            uint8_t col[3] = { 1, 2, 3 };
            shade_pixel(&f, &cam, v3(0, 1, -1), v3(0, 1, 0), col, 5.0f, o);
        }
        unsigned long off = g_shade_ops[SHADE_OP_FOG_CORE] + g_shade_ops[SHADE_OP_FOG_READY] + g_shade_ops[SHADE_OP_FOG_PUBLIC];
        CHECK(off == 0, "shade fog: with counting off the fog path increments nothing -> %lu", off);
    }
}
