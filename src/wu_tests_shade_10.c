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

#include "wu_tests.h"   /* vnorm_fast reaches this TU via wu_tests.h -> wu_raster.h -> wu_fastmath.h */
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
#if WU_RIM
        CHECK(fabsf(grazing - 45.9f) < 1e-3f, "shade rim: a grazing surface gets 0.18*255 -> %.3f (want 45.900)", grazing);
#else
        /* THE SHIPPED ANSWER IS OFF. The term was multiplied by zero in wu_shade.c after it drew a dotted line along every
           facet join on a capsule; this assertion used to demand 45.9 from a build that could not produce it, and the suite
           had been red on it. What is worth checking is that off means off -- for both grazing axes -- and that the face-on
           case is still zero, so a future WU_RIM 1 has a clean baseline to move from. */
        CHECK(grazing == 0.0f, "shade rim: WU_RIM 0 means no rim at all -> %.3f (want 0)", grazing);
#endif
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
#if WU_RIM
        CHECK(rs == (unsigned long)n, "shade rim: 4096 pixels issue exactly one rsqrt each -> %lu (want %d)", rs, n);
#else
        /* WITH THE RIM OFF THERE IS NO RECIPROCAL LENGTH TO COMPUTE, and the old form of this assertion demanded 4096 of
           them from a build that had already been multiplying the result by zero. Off means the per-pixel rsqrt count is
           zero -- that is the cost that came back when the term was switched off with a number instead of a switch. */
        CHECK(rs == 0, "shade rim: WU_RIM 0 issues no rim rsqrt at all -> %lu (want 0)", rs);
#endif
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

    {
        /* 5. item 13: the shadow sampler. A pixel in a frame with no shadow map used to run shadow_at_n's inlined
              normal-offset prologue — a light-space matrix row, a compare and a DIVIDE by the map size — and then
              call into shadow_at_taps, whose first act is to return 1.0f. These are counts, not promises: 4096
              pixels with no map must issue 0 sampler entries, and the WU_SHADOW_EARLY=0 build (`make shadowctl`)
              reports 4096 instead, so the check can fail. The bit-identity half needs a map the sampler reads but
              which casts nothing (all 1e30: every tap passes), so the value it returns is exactly 1.0f and the
              early-out's substitute can be compared against the arithmetic it replaced, per pixel, over the full
              body — two lights and fog. The last check puts real depth in the map and demands the image MOVE, or
              the comparison above would only prove that two no-op frames agree. */
        Frame a, b, c;
        memset(&a, 0, sizeof a);
        a.fogd = 0.02f; a.fogh = 0.08f; a.fogc = v3(0.42f, 0.48f, 0.58f);
        a.lights[0] = v3(-4.0f, 9.0f, -1.0f); a.lint[0] = 45.0f; a.lcol[0] = v3(1.0f, 0.96f, 0.90f);
        a.lights[1] = v3(6.0f, 4.0f, -4.0f);  a.lint[1] = 15.0f; a.lcol[1] = v3(0.62f, 0.70f, 1.0f);
        b = a; c = a;
        const int S = 64, n = 4096;
        float *empty = (float *)malloc((size_t)S * S * sizeof(float));
        float *deep = (float *)malloc((size_t)S * S * sizeof(float));
        if (!empty || !deep) {
            CHECK(0, "shade shadow: could not allocate two %dx%d maps", S, S);
        } else {
            for (int i = 0; i < S * S; ++i) { empty[i] = 1e30f; deep[i] = 2.0f; }
            b.shadow.smap = empty; c.shadow.smap = deep;
            b.shadow.ssize = c.shadow.ssize = S;
            for (int k = 0; k < 16; ++k) b.shadow.mat[k] = c.shadow.mat[k] = 0.0f;
            /* light frustum: x scaled 4x, y scaled and biased so the pixel band lands inside the 64x64 map at
               every light depth (a band that projects off the map is "lit" for every tap, and a shadow test
               against such a map cannot move) */
            b.shadow.mat[0] = c.shadow.mat[0] = 4.0f;
            b.shadow.mat[5] = c.shadow.mat[5] = 0.25f;
            b.shadow.mat[7] = c.shadow.mat[7] = 0.25f;
            b.shadow.mat[10] = c.shadow.mat[10] = -1.0f;
            b.shadow.tan = c.shadow.tan = 1.0f;
            b.shadow.bias = c.shadow.bias = 0.01f;
            b.shadow.pcf = c.shadow.pcf = 9;
            b.shadow.pcf_texels = c.shadow.pcf_texels = 1.0f;
            Cam cam;
            memset(&cam, 0, sizeof cam);
            cam.eye = v3(0.3f, 1.7f, -0.4f);

            CHECK(shade_shadow_early() == 1,
                  "shade shadow: this build skips the sampler on a frame with no map -> %d (want 1)", shade_shadow_early());

            memset(g_shade_ops, 0, sizeof(g_shade_ops));
            g_shade_count = 1;
            for (int i = 0; i < n; ++i) {
                float t = (float)i / (float)n;
                uint8_t col[3] = { 200, 150, 120 };
                float o[3];
                shade_pixel(&a, &cam, v3(0.2f * t, 0.4f + t, -1.0f - 2.0f * t), v3(0.3f, 1.0f, 0.2f * t), col, 5.0f, o);
            }
            g_shade_count = 0;
            unsigned long none = g_shade_ops[SHADE_OP_SHADOW];
            CHECK(none == 0, "shade shadow: 4096 pixels with no shadow map enter the sampler 0 times -> %lu (want 0)", none);

            memset(g_shade_ops, 0, sizeof(g_shade_ops));
            g_shade_count = 1;
            for (int i = 0; i < n; ++i) {
                float t = (float)i / (float)n;
                uint8_t col[3] = { 200, 150, 120 };
                float o[3];
                shade_pixel(&b, &cam, v3(0.2f * t, 0.4f + t, -1.0f - 2.0f * t), v3(0.3f, 1.0f, 0.2f * t), col, 5.0f, o);
            }
            g_shade_count = 0;
            unsigned long mapped = g_shade_ops[SHADE_OP_SHADOW];
            CHECK(mapped == (unsigned long)n, "shade shadow: with a map every pixel enters the sampler 4096 times -> %lu (want 4096)", mapped);

            /* the early-out's 1.0f against what the sampler itself returns for a map that casts nothing */
            int differ = 0, moved = 0;
            for (int i = 0; i < n; ++i) {
                float t = (float)i / (float)n;
                uint8_t col[3] = { 200, 150, 120 };
                float oa[3], ob[3], oc[3];
                V3 wp = v3(0.2f * t, 0.4f + t, -1.0f - 2.0f * t), nr = v3(0.3f, 1.0f, 0.2f * t);
                shade_pixel(&a, &cam, wp, nr, col, 5.0f, oa);
                shade_pixel(&b, &cam, wp, nr, col, 5.0f, ob);
                shade_pixel(&c, &cam, wp, nr, col, 5.0f, oc);
                differ += memcmp(oa, ob, sizeof oa) != 0;
                moved += memcmp(oa, oc, sizeof oa) != 0;
            }
            CHECK(differ == 0, "shade shadow: the no-map image is bit-identical to the sampler-returns-1 image -> %d of 4096 differ", differ);
            CHECK(moved > 0, "shade shadow: a map with real depth still moves the image -> %d of 4096 pixels differ (want > 0)", moved);

            memset(g_shade_ops, 0, sizeof(g_shade_ops));
            g_shade_count = 0;
            for (int i = 0; i < 16; ++i) {
                uint8_t col[3] = { 1, 2, 3 };
                float o[3];
                shade_pixel(&b, &cam, v3(0, 1, -1), v3(0, 1, 0), col, 5.0f, o);
            }
            unsigned long off = g_shade_ops[SHADE_OP_SHADOW];
            CHECK(off == 0, "shade shadow: with counting off the sampler path increments nothing -> %lu", off);

            free(empty); free(deep);
            b.shadow.smap = NULL; c.shadow.smap = NULL;
        }
    }
    {
        /* vnorm_fast: the fast-math pass's vector form. Gate = accuracy against vnorm (the exact
           sqrt+div) over a sweep including the degenerate contract, so the tolerance has a control. */
        double worst = 0.0; int bad = 0;
        for (int i = 0; i < 65536; ++i) {
            V3 a = v3((float)(i % 251) - 125.0f, (float)((i / 251) % 251) - 125.0f, (float)(i % 97) - 48.0f);
            V3 e = vnorm(a), g = vnorm_fast(a);
            double d = fabs((double)g.x - e.x) + fabs((double)g.y - e.y) + fabs((double)g.z - e.z);
            if (d > worst) worst = d;
            if (!(vdot(g, g) > 0.999f && vdot(g, g) < 1.001f)) bad++;
        }
        V3 z = vnorm_fast(v3(0, 0, 0));
        CHECK(worst < 1e-5, "fastmath: vnorm_fast matches vnorm to ~1 ulp -> worst component err %.2e (want < 1e-5)", worst);
        CHECK(bad == 0, "fastmath: vnorm_fast output is unit length -> %d of 65536 off", bad);
        CHECK(z.x == 0.0f && z.y == 1.0f && z.z == 0.0f, "fastmath: vnorm_fast keeps vnorm's zero-vector -> +Y contract");
        V3 zs = vnorm_safe(v3(0, 0, 0)), zo = vnorm_or(v3(0, 0, 0), v3(0, 0, 1));
        V3 ns = vnorm_safe(v3(3, 4, 0));
        CHECK(zs.x == 0.0f && zs.y == 0.0f && zs.z == 0.0f, "fastmath: vnorm_safe zero -> zero vector (sh4zam semantics, the hole stays visible)");
        CHECK(zo.z == 1.0f && zo.x == 0.0f, "fastmath: vnorm_or zero -> caller alternate");
        CHECK(ns.x == 0.6f && ns.y == 0.8f && ns.z == 0.0f, "fastmath: vnorm_safe matches vnorm on a real vector -> (%.3f %.3f %.3f)", ns.x, ns.y, ns.z);
    }
}
