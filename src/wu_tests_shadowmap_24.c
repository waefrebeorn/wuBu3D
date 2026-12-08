/* wu_test_shadowmap_24 — shadow-map filtering: bias, texel size, cascade behaviour.

   Split out of wu_tests_pcf_1.c (483 lines), which held eleven independent `{ int w, h; Frame f; if (frame_alloc(...)) }`
   scopes in one function. Each scope declared its own size and frames, so the seams are structural: nothing here reads
   a variable from a sibling scope. Boundaries were found by counting braces with comments and string literals stripped —
   the naive count is wrong in this file too, because the CHECK format strings contain braces. */
#include "wu_tests.h"

void wu_test_shadowmap_24(void)
{
    {
        int w = 240, h = 240;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(2.0f, 3.0f, 3.0f); f.lint[0] = 30.0f;
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *ball = node_new("ball", v3(0, 0, -4));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 1.0f, 24, 16, 220, 120, 90);
            node_add(s.root, ball);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            int covered = 0;
            for (int i = 0; i < w * h; ++i) covered += f.zb[i] < 1e30f;
            int painted = ink_pass(&f, 0.02f, 0.86f, 0.75f);
            CHECK(painted > 100, "ink: draws an outline around the sphere -> %d px", painted);
            CHECK(painted < covered / 3, "ink: outline is a rim, not a fill -> %d of %d covered px",
                  painted, covered);
            /* the middle of the ball must be untouched: the outline lives on the silhouette */
            int mid = (h / 2) * w + (w / 2);
            CHECK(f.rgb[mid * 3] > 40, "ink: interior keeps its colour -> r %d", f.rgb[mid * 3]);
            /* and the silhouette must actually be darker than the interior */
            int rim_i = -1;
            for (int x = 0; x < w; ++x) {
                int i = (h / 2) * w + x;
                if (f.zb[i] < 1e30f && rim_i < 0) { rim_i = i; break; }
            }
            CHECK(rim_i >= 0 && f.rgb[rim_i * 3] < f.rgb[mid * 3],
                  "ink: edge pixel is darker than the centre -> %d vs %d",
                  rim_i >= 0 ? f.rgb[rim_i * 3] : -1, f.rgb[mid * 3]);
            frame_release(&f);
            node_free(s.root);
        }
    }
    {
        int w = 240, h = 240;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            /* The same angular size at 7.5x the distance: a close-up and a wide shot in one image, so a
               difference between their lines can only come from the per-pixel depth, not a pass flag. */
            Node *nearb = node_new("near", v3(-0.9f, 0, -4.0f));
            nearb->has_mesh = 1;
            mk_sphere(&nearb->mesh, v3(0, 0, 0), 0.8f, 24, 16, 220, 120, 90);
            node_add(s.root, nearb);
            Node *farb = node_new("far", v3(6.75f, 0, -30.0f));
            farb->has_mesh = 1;
            mk_sphere(&farb->mesh, v3(0, 0, 0), 6.0f, 24, 16, 220, 120, 90);
            node_add(s.root, farb);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            uint8_t *before = (uint8_t *)malloc((size_t)w * h * 3);
            memcpy(before, f.rgb, (size_t)w * h * 3);
            int painted = ink_pass(&f, 0.02f, -2.0f, 0.75f);   /* depth-only, as production (toon_ink.c):
                                                                    the depth CURVE is under test here, not
                                                                    the normal-edge term */

            /* the curve itself: full weight at the near plane, the floor at the far one, monotone between */
            float w2 = ink_weight_at(&f, 2.0f), w4 = ink_weight_at(&f, 4.0f),
                  w10 = ink_weight_at(&f, 10.0f), w20 = ink_weight_at(&f, 20.0f),
                  w30 = ink_weight_at(&f, 30.0f), w35 = ink_weight_at(&f, f.ink_far),
                  w60 = ink_weight_at(&f, 60.0f);
            CHECK(w2 == 1.0f, "ink depth: weight is full at the near plane -> %.3f", w2);
            CHECK(fabsf(w35 - f.ink_far_scale) < 1e-4f && fabsf(w60 - f.ink_far_scale) < 1e-4f,
                  "ink depth: the curve holds its floor past the far plane -> %.3f / %.3f (floor %.3f)",
                  w35, w60, f.ink_far_scale);
            CHECK(w4 > w10 && w10 > w20 && w20 > w30 && w30 > w35,
                  "ink depth: weight falls monotonically -> %.3f %.3f %.3f %.3f %.3f",
                  w4, w10, w20, w30, w35);

            /* per-pixel: a painted pixel's relative darkening IS its weight (after = before*(1-s)), so the
               fraction is measurable without knowing the surface's shade. Two depth groups, one image.
               Measured over DARKENED pixels only: ink_apply reflects (lightens) pixels too dark to
               subtract from, and those limb pixels would drag the mean toward zero without saying
               anything about the depth weight under test. */
            double rel[2] = {0, 0}, drop[2] = {0, 0};
            int np[2] = {0, 0}, nd[2] = {0, 0};
            for (int i = 0; i < w * h; ++i) {
                if (f.zb[i] >= 1e30f) continue;
                int g = f.zb[i] < 12.0f ? 0 : (f.zb[i] > 20.0f ? 1 : -1);
                if (g < 0) continue;
                int r0 = before[i * 3], g0 = before[i * 3 + 1], b0 = before[i * 3 + 2];
                int r1 = f.rgb[i * 3], g1 = f.rgb[i * 3 + 1], b1 = f.rgb[i * 3 + 2];
                if (r0 == r1 && g0 == g1 && b0 == b1) continue;      /* not an ink pixel */
                double l0 = 0.2126 * r0 + 0.7152 * g0 + 0.0722 * b0;
                double l1 = 0.2126 * r1 + 0.7152 * g1 + 0.0722 * b1;
                if (l0 < 4.0) continue;                              /* a black pixel has no contrast to lose */
                np[g]++;
                if (l1 < l0) { rel[g] += 1.0 - l1 / l0; drop[g] += l0 - l1; nd[g]++; }
            }
            double mn = nd[0] ? rel[0] / nd[0] : 0.0, mf = nd[1] ? rel[1] / nd[1] : 0.0;
            double an = nd[0] ? drop[0] / nd[0] : 0.0, af = nd[1] ? drop[1] / nd[1] : 0.0;
            CHECK(painted > 100 && np[0] > 40 && np[1] > 40,
                  "ink depth: both lines are drawn -> %d px painted, %d near, %d far", painted, np[0], np[1]);
            CHECK(an > 10.0, "ink depth: the near line darkens its surface -> %.1f levels", an);
            CHECK(mn > 0.5, "ink depth: the near line carries its full weight -> mean %.3f", mn);
            CHECK(mf > 0.08 && mf < mn * 0.7,
                  "ink depth: the far line is lighter but still visible -> %.3f vs %.3f near (%.0f%% of it)",
                  mf, mn, mn > 0 ? 100.0 * mf / mn : 0.0);
            CHECK(af > 2.0, "ink depth: the far line still darkens its surface -> %.1f levels", af);

            free(before);
            frame_release(&f);
            node_free(s.root);
        }
    }
}
