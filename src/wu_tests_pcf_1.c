/* wu_tests_pcf_1 — test blocks 2..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_f16.h"
#include "wu_tests.h"

/* Sharpness = sum of SQUARED horizontal gradient over a +-5 px window: wide enough to hold the stripe edge, narrow
   enough never to reach the card's silhouette (background at infinity is always blurred, which is what made an
   earlier +-20 window report a 50% loss on a pixel that never changed).
   Total variation is useless here: a box blur spreads a step but conserves total variation (measured 3034 of 3075,
   a 1% "collapse"), while the squared gradient drops with the peak — which is what focus actually is.
   This was a `({ ... })` statement-expression macro, a GNU extension. A static function is C11, is not expanded at
   every call site, and can be stepped through in a debugger. */

void wu_test_pcf_1(void)
{
    {
        int w = 240, h = 240;
        Frame a, b;
        if (frame_alloc(&a, w, h, 1) && frame_alloc(&b, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *floor_n = node_new("floor", v3(0, 0, 0));
            floor_n->has_mesh = 1;
            mk_box(&floor_n->mesh, v3(0, -0.05f, 0), v3(2.5f, 0.05f, 2.5f), 190, 190, 190);
            node_add(s.root, floor_n);
            Node *ball = node_new("ball", v3(0, 0.65f, 0));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 0.55f, 20, 14, 200, 80, 60);
            node_add(s.root, ball);
            scene_update(&s);

            V3 light = v3(0.0f, 4.0f, 0.6f);
            int w1 = shadow_build(&a, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            int w2 = shadow_build(&b, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            a.lights[0] = light; a.lint[0] = 18.0f;
            b.lights[0] = light; b.lint[0] = 18.0f;
            Cam cam = cam_make(v3(0.0f, 2.2f, 3.4f), v3(0, 0.3f, 0), 50.0f, w, h);
            a.shadow.pcf = 1;
            b.shadow.pcf = 9;
            render_scene_mt(&a, &cam, &s, 1, 1);
            render_scene_mt(&b, &cam, &s, 1, 1);

            size_t n = (size_t)w * h;
            float *s1 = (float *)malloc(n * sizeof(float));
            float *s9 = (float *)malloc(n * sizeof(float));
            unsigned char *ism = (unsigned char *)calloc(n, 1);
            for (size_t i = 0; i < n; ++i) {
                int cov = a.zb[i] < 1e30f;
                V3 wp = v3(a.gwp[i * 3], a.gwp[i * 3 + 1], a.gwp[i * 3 + 2]);
                /* capture with the sampler the SHADER runs, including the receiver's normal offset. Capturing with
                   the un-offset shadow_at_taps made this invariant compare two different functions: a pixel whose
                   1-tap and 9-tap terms agreed could still shade differently, because the offset had moved both
                   samples into different texels than the capture predicted. */
                V3 nn = v3(wu_f16_decode(a.gnrm[i * 3]), wu_f16_decode(a.gnrm[i * 3 + 1]), wu_f16_decode(a.gnrm[i * 3 + 2]));
                s1[i] = cov ? shadow_at_n_taps(&a, wp, nn, 1, a.shadow.pcf_texels) : 1.0f;
                s9[i] = cov ? shadow_at_n_taps(&b, wp, nn, 9, b.shadow.pcf_texels) : 1.0f;
            }

            int drawn = 0;
            for (size_t i = 0; i < n; ++i) drawn += a.zb[i] < 1e30f;
            CHECK(w1 > 1000 && w2 == w1 && drawn > w * h / 4,
                  "pcf: scene renders against a shadow map -> %d texels, %d px", w1, drawn);

            /* a hard edge is an adjacent pair that flips by more than half the range */
            int e1 = 0, e9 = 0, pen1 = 0, pen9 = 0, moved = 0;
            for (int y = 1; y < h - 1; ++y)
                for (int x = 1; x < w - 1; ++x) {
                    size_t i = (size_t)y * w + x;
                    if (a.zb[i] >= 1e30f) continue;
                    int h1 = 0, h9 = 0;
                    size_t nb[2] = {i + 1, i + (size_t)w};
                    for (int k = 0; k < 2; ++k) {
                        if (a.zb[nb[k]] >= 1e30f) continue;
                        if (fabsf(s1[i] - s1[nb[k]]) > 0.5f) h1 = 1;
                        if (fabsf(s9[i] - s9[nb[k]]) > 0.5f) h9 = 1;
                    }
                    e1 += h1; e9 += h9;
                    pen1 += s1[i] > 0.02f && s1[i] < 0.98f;
                    pen9 += s9[i] > 0.02f && s9[i] < 0.98f;
                    moved += fabsf(s1[i] - s9[i]) > 0.02f;
                }
            CHECK(e1 > 40, "pcf: one tap leaves a stair-stepped silhouette -> %d hard edge px", e1);
            CHECK(e9 * 4 < e1, "pcf: 9 taps cut the hard edge px -> %d -> %d (%.0f%% fewer)",
                  e1, e9, 100.0f * (1.0f - (float)e9 / (float)e1));
            CHECK(pen1 == 0 && pen9 > 40,
                  "pcf: partial shadow px exist only with taps -> %d -> %d", pen1, pen9);
            CHECK(moved > 30, "pcf: the filter moves px on the silhouette only -> %d px changed", moved);

            /* Interior: a pixel whose 1-tap term is constant within 3 px cannot be touched by a 3x3
               kernel, so the shadowed AREA there must not move. This is what stops a too-wide filter
               from eating the core of the shadow or leaking light into it. */
            int core = 0, core_sh1 = 0, core_sh9 = 0;
            for (int y = 3; y < h - 3; ++y)
                for (int x = 3; x < w - 3; ++x) {
                    size_t i = (size_t)y * w + x;
                    if (a.zb[i] >= 1e30f) continue;
                    int flat = 1;
                    for (int dy = -3; dy <= 3 && flat; ++dy)
                        for (int dx = -3; dx <= 3 && flat; ++dx)
                            if (fabsf(s1[i] - s1[(size_t)(y + dy) * w + (size_t)(x + dx)]) > 0.02f) flat = 0;
                    if (!flat) continue;
                    ism[i] = 1;
                    core++;
                    core_sh1 += s1[i] < 0.5f;
                    core_sh9 += s9[i] < 0.5f;
                }
            float area_err = core_sh1 ? 100.0f * fabsf((float)core_sh9 - (float)core_sh1) / (float)core_sh1
                                      : 100.0f;
            CHECK(core_sh1 > 200 && area_err < 2.0f,
                  "pcf: interior shadow area holds within 2%% -> %d vs %d px of %d (%.2f%% off)",
                  core_sh1, core_sh9, core, area_err);

            /* And the shade pass actually consumes it: the pixels that change are the penumbra, and
               the interior of the image is bit-identical because the same float went in. */
            int img_px = 0, img_max = 0, core_same = 0, core_same_max = 0, core_tap = 0;
            for (size_t i = 0; i < n; ++i) {
                int d = 0;
                for (int k = 0; k < 3; ++k) {
                    int dv = abs((int)a.rgb[i * 3 + k] - (int)b.rgb[i * 3 + k]);
                    if (dv > d) d = dv;
                }
                if (d) img_px++;
                if (d > img_max) img_max = d;
                if (!ism[i]) continue;
                /* an interior pixel whose term the filter left alone must shade bit-identically; a
                   pixel the filter did touch is reported, not hidden — those sit on the map's own
                   texel grid, where a tap can see a texel no screen neighbour sampled */
                if (s1[i] == s9[i]) { core_same++; if (d > core_same_max) core_same_max = d; }
                else core_tap++;
            }
            CHECK(img_px > 30 && img_max >= 8,
                  "pcf: the shade pass uses it -> %d px differ, max channel diff %d", img_px, img_max);
            CHECK(core_same > 300 && core_same_max == 0,
                  "pcf: interior px with an unchanged term shade identically -> %d px, max diff %d, %d touched",
                  core_same, core_same_max, core_tap);

            free(s1); free(s9); free(ism);
            frame_release(&a);
            frame_release(&b);
            node_free(s.root);
        }
    }
}
