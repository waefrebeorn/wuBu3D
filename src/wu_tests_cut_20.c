/* wu_test_cut_20 — the shot record: WuCut durations, holds, timeline layout.

   Extracted from wu_tests_brdf_5.c, a 441-line function nested five `if (frame_alloc(...))` levels deep. The seam is
   real: this level declared its own frame and colours and read nothing from an outer level, which is the test for
   whether an extraction is a move or a rewrite. */
#include "wu_tests.h"

void wu_test_cut_20(void)
{

                    /* --- the edit: shots, boundaries, holds --- */
                    {
                        WuCut *cut = cut_new(16);
                        if (cut) {
                            cut_add(cut, 1.0f, 1);
                            cut_add(cut, 1.0f, 1);
                            cut_add(cut, 1.0f, 1);
                            CHECK(cut_count(cut) == 3 && fabsf(cut_total(cut) - 3.0f) < 1e-6f,
                                  "cut: three one-second shots total 3.000 -> %d shots, %.3f s",
                                  cut_count(cut), (double)cut_total(cut));
                            /* the boundary rule: t exactly on a cut belongs to the shot STARTING there */
                            CHECK(cut_index_at(cut, 0.0f) == 0 && cut_index_at(cut, 0.999f) == 0 &&
                                  cut_index_at(cut, 1.0f) == 1 && cut_index_at(cut, 2.5f) == 2 &&
                                  cut_index_at(cut, 3.0f) == -1,
                                  "cut: a cut belongs to the shot that starts on it -> %d/%d/%d/%d/%d",
                                  cut_index_at(cut, 0.0f), cut_index_at(cut, 0.999f), cut_index_at(cut, 1.0f),
                                  cut_index_at(cut, 2.5f), cut_index_at(cut, 3.0f));
                            CHECK(fabsf(cut_local_at(cut, 1.25f) - 0.25f) < 1e-6f &&
                                  fabsf(cut_remaining_at(cut, 1.25f) - 0.75f) < 1e-6f,
                                  "cut: local time and remaining time inside shot 1 -> %.3f / %.3f",
                                  (double)cut_local_at(cut, 1.25f), (double)cut_remaining_at(cut, 1.25f));

                            /* on twos: two consecutive instants share a frame, so only one render is needed */
                            WuCut *twos = cut_new(4);
                            if (twos) {
                                cut_add(twos, 1.0f, 2);
                                int f0 = cut_frame(twos, 0.00f, 24.0f), f1 = cut_frame(twos, 0.02f, 24.0f);
                                int f2 = cut_frame(twos, 0.09f, 24.0f);
                                CHECK(f0 == 0 && f1 == 0 && f2 == 2,
                                      "cut: on twos, 0.00 and 0.02 share frame 0 and 0.09 is frame 2 -> %d/%d/%d",
                                      f0, f1, f2);
                                /* count the updates a renderer would actually do in one second at 24 fps */
                                int renders = 0;
                                for (int k = 0; k < 24; ++k)
                                    if (cut_changed(twos, (float)k / 24.0f, 24.0f)) renders++;
                                CHECK(abs(renders - 12) <= 1,
                                      "cut: on twos a 24 fps second needs ~12 renders, not 24 -> %d", renders);
                                cut_free(twos);
                            }
                            /* negative controls: no drift over a long list, and out-of-range is not shot 0 */
                            WuCut *many = cut_new(64);
                            if (many) {
                                for (int k = 0; k < 10; ++k) cut_add(many, 0.5f, 1);
                                CHECK(fabsf(cut_total(many) - 5.0f) < 1e-5f &&
                                      cut_index_at(many, -0.1f) == -1 && cut_index_at(many, 5.0f) == -1,
                                      "cut: ten halves total 5.000 and out-of-range is -1, not shot 0 -> %.4f",
                                      (double)cut_total(many));
                                /* shortening shot 0 pulls every later start back by half a second */
                                cut_set_duration(many, 0, 0.25f);
                                CHECK(fabsf(cut_total(many) - 4.75f) < 1e-5f &&
                                      fabsf(cut_local_at(many, 0.3f) - 0.05f) < 1e-5f,
                                      "cut: shortening a shot re-lays the timeline -> %.3f s total", (double)cut_total(many));
                                cut_free(many);
                            }
                            cut_free(cut);
                        }
                    }
}
