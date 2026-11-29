/* wu_tests_scatter_13 — poisson-style scatter placement: minimum distance respected inside the extent.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_scatter_13(void)
{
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
}
