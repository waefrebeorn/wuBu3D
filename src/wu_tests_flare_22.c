/* wu_test_flare_22 — lens flare: ghosts on a highlight, nothing without one.

   Extracted from wu_tests_brdf_5.c's screen-space scope. The seam was found by scanning braces with comments and
   string literals stripped: the naive count was off because CHECK format strings contain braces, which is what made
   three earlier attempts at this file split a scope open or close one early. This scope reads no variable from any
   enclosing level. */
#include "wu_tests.h"

void wu_test_flare_22(void)
{
                    {
                        Frame lf;
                        if (frame_alloc(&lf, 64, 64, 0)) {
                            /* no highlight: no flare, and not a single pixel may change (control) */
                            frame_clear(&lf, 30, 30, 30);
                            uint8_t before[64 * 64 * 3];
                            memcpy(before, lf.rgb, sizeof(before));
                            int n0 = post_lens_flare(&lf, 0.9f, 1.0f);
                            CHECK(n0 == 0 && memcmp(before, lf.rgb, sizeof(before)) == 0,
                                  "post: a frame with no highlight gains no ghosts -> %d", n0);

                            /* one bright spot: ghosts appear along the centre line, and the frame brightens */
                            for (int y = 20; y < 24; ++y)
                                for (int x = 44; x < 48; ++x)
                                    lf.rgb[(y * 64 + x) * 3] = lf.rgb[(y * 64 + x) * 3 + 1] =
                                            lf.rgb[(y * 64 + x) * 3 + 2] = 255;
                            int n1 = post_lens_flare(&lf, 0.9f, 1.0f);
                            int ghost = lf.rgb[(32 * 64 + 30) * 3];      /* opposite side of centre */
                            CHECK(n1 == 1 && ghost > 30,
                                  "post: a highlight lays ghosts across the centre -> %d (was 30)", ghost);
                            frame_release(&lf);   /* the slice this unit was cut from ended one line before this */
                        }

                        /* caustics are deterministic and bounded */
                        float c1 = post_caustic(0.3f, 0.7f, 1.5f);
                        float c2 = post_caustic(0.3f, 0.7f, 1.5f);
                        CHECK(c1 == c2 && c1 >= 0.0f && c1 <= 1.0f,
                              "post: the caustic is deterministic and bounded -> %.4f", c1);
                        /* and it actually varies with the sample point, not just with time */
                        CHECK0(fabsf(post_caustic(0.3f, 0.7f, 1.5f) - post_caustic(0.31f, 0.7f, 1.5f)) > 1e-4f,
                              "post: the caustic varies across the surface");
                    }
}
