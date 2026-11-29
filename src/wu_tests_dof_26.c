/* wu_test_dof_26 — depth of field: blur radius, focus plane, circle of confusion.

   Split out of wu_tests_pcf_1.c (483 lines), which held eleven independent `{ int w, h; Frame f; if (frame_alloc(...)) }`
   scopes in one function. Each scope declared its own size and frames, so the seams are structural: nothing here reads
   a variable from a sibling scope. Boundaries were found by counting braces with comments and string literals stripped —
   the naive count is wrong in this file too, because the CHECK format strings contain braces. */
#include "wu_tests.h"
#include "wu_tests_tex.h"   /* tv_at */

void wu_test_dof_26(void)
{
    {
        int w = 240, h = 240;
        Frame f;
        memset(&f, 0, sizeof(f));
        /* forward frame: the dof pass blurs the colour buffer, so it must exist */
        if (!frame_alloc(&f, w, h, 0)) { CHECK0(0, "dof: frame_alloc failed"); return; }
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);

        /* Two bright cards, both inside the frustum, each with a clean vertical edge to measure.
           The far one sits ON the focal plane; the near one is 4 units in front of it. */
        uint8_t card[3] = {240, 240, 240};
        const float near_z = -2.0f, far_z = -6.0f;
        const float near_cx = -0.50f, far_cx = 0.75f;   /* both edges stay inside the 50 deg frustum */
        const float near_s = 0.35f, far_s = 1.30f;
        f.lights[0] = v3(0.0f, 0.0f, 1.0f);             /* head-on key: the cards are lit, the sky is not */
        f.lint[0] = 1.0f;
        uint8_t stripe[3] = {10, 10, 10};
        for (int k = 0; k < 2; ++k) {
            float z = k ? far_z : near_z, cx = k ? far_cx : near_cx, s = k ? far_s : near_s;
            /* the card sits 2 cm BEHIND the stripe's plane, so the stripe owns the depth exactly at z
               and the focal card's CoC is a true zero rather than 0.004 */
            float zb = z - 0.02f;
            V3 a = v3(cx - s, -s, zb), b = v3(cx + s, -s, zb), c = v3(cx + s, s, zb), d = v3(cx - s, s, zb);
            shade_tri(&f, &cam, a, b, c, v3(0, 0, 1), card);
            shade_tri(&f, &cam, a, c, d, v3(0, 0, 1), card);
            /* a dark stripe down the middle of the card: an edge that belongs entirely to the card, so
               the measurement never straddles the silhouette and never sees background bleed. */
            float hw = s * 0.20f, zz = z;
            V3 p0 = v3(cx - hw, -s * 0.9f, zz), p1 = v3(cx + hw, -s * 0.9f, zz);
            V3 p2 = v3(cx + hw, s * 0.9f, zz), p3 = v3(cx - hw, s * 0.9f, zz);
            shade_tri(&f, &cam, p0, p1, p2, v3(0, 0, 1), stripe);
            shade_tri(&f, &cam, p0, p2, p3, v3(0, 0, 1), stripe);
        }

        /* Measure across each card's stripe: high-frequency detail that exists only on the surface. */
        float ex_near, ey_near, ez_near, ex_far, ey_far, ez_far;
        cam_project(&cam, cam_view(&cam, v3(near_cx - near_s * 0.20f, 0, near_z)), &ex_near, &ey_near, &ez_near);
        cam_project(&cam, cam_view(&cam, v3(far_cx - far_s * 0.20f, 0, far_z)), &ex_far, &ey_far, &ez_far);
        float sx_near = ex_near, sy_near = ey_near, sx_far = ex_far, sy_far = ey_far;

        /* A +-5 px window around the stripe edge: wide enough to hold the edge, narrow enough that it
           never reaches the card's silhouette (the background there is at infinity and always blurred,
           which is what made an earlier +-20 window report a 50% loss on a pixel that never changed). */

        /* Sharpness = sum of SQUARED horizontal gradient. Total variation is useless here: a box blur
           spreads a step but conserves its total variation (measured 3034 of 3075, a 1% "collapse"),
           while the squared gradient drops with the peak, which is what focus actually is. */
        float near_before = tv_at(&f, w, h, (int)sx_near, (int)sy_near);
        float far_before  = tv_at(&f, w, h, (int)sx_far, (int)sy_far);

        DofParams dp = {6.0f, 2.5f, 8.0f, 3};
        CHECK0(dof_pass(&f, dp) == 1, "dof: pass runs on a 240x240 frame");
        float near_after = tv_at(&f, w, h, (int)sx_near, (int)sy_near);
        float far_after  = tv_at(&f, w, h, (int)sx_far, (int)sy_far);

        CHECK(far_after > far_before * 0.80f, "dof: focal plane keeps its edges -> %.0f of %.0f",
              far_after, far_before);
        CHECK(near_after < near_before * 0.55f, "dof: near card collapses -> %.0f of %.0f",
              near_after, near_before);

        /* CoC is monotonic in distance from the focal plane */
        int fx = (int)clampf(sx_far, 0, (float)(w - 1)), fy = (int)clampf(sy_far, 0, (float)(h - 1));
        int nx = (int)clampf(sx_near, 0, (float)(w - 1)), ny = (int)clampf(sy_near, 0, (float)(h - 1));
        float c_at_focus = dof_coc(&f, fx, fy, dp);
        float c_at_near = dof_coc(&f, nx, ny, dp);
        CHECK(c_at_focus < 0.05f && c_at_near > 0.5f,
              "dof: CoC is 0 at the focal plane and large up close -> %.2f / %.2f",
              c_at_focus, c_at_near);
        frame_release(&f);
    }
}
