/* wu_test_text_19 — caption text: ink, legibility, spacing, wrapping.

   Extracted from wu_tests_brdf_5.c, a 441-line function nested five `if (frame_alloc(...))` levels deep. The seam is
   real: this level declared its own frame and colours and read nothing from an outer level, which is the test for
   whether an extraction is a move or a rewrite. */
#include "wu_tests.h"

void wu_test_text_19(void)
{
                        const uint8_t white[3] = {255, 255, 255};
                        const uint8_t black[3] = {0, 0, 0};
                        Frame tx;
                        if (frame_alloc(&tx, 320, 180, 0)) {
                            int w40 = text_face_width("the spare key", 40.0f);
                            int w80 = text_face_width("the spare key", 80.0f);
                            /* width is linear in px: a 2x caption is 2x wide, within rounding */
                            /* per-glyph advance rounding means the sum is within ~2%, not exactly 2x */
                            CHECK(w40 > 0 && abs(w80 - 2 * w40) <= w40 / 20,
                                  "text: the display face scales linearly -> %d at 40px, %d at 80px", w40, w80);

                            frame_clear(&tx, 26, 30, 40);           /* the renderer's own background */
                            int ink = text_face_draw(&tx, "the spare key", 0.5f, 40.0f, white, black, 3);
                            CHECK(ink > 500, "text: a caption lays down ink -> %d px", ink);
                            /* and it is actually legible: some pixel in the middle band is near-white */
                            int bright = 0, dark = 0;
                            for (int y = 60; y < 120; ++y)
                                for (int x = 0; x < 320; ++x) {
                                    uint8_t *p = tx.rgb + ((size_t)y * 320 + x) * 3;
                                    if (p[0] > 200) bright++;
                                    if (p[0] == 0 && p[1] == 0 && p[2] == 0) dark++;
                                }
                            CHECK(bright > 200 && dark > 100,
                                  "text: the caption is white glyphs inside a dark outline -> %d white, %d black",
                                  bright, dark);

                            /* negative controls: a space inks nothing, and an empty string is a no-op */
                            frame_clear(&tx, 26, 30, 40);
                            int sp = text_face_draw(&tx, "   ", 0.5f, 40.0f, white, black, 3);
                            int none = text_face_draw(&tx, "", 0.5f, 40.0f, white, black, 3);
                            CHECK(sp == 0 && none == 0,
                                  "text: whitespace and the empty string lay down no ink -> %d / %d", sp, none);

                            /* the outline is additive, not a replacement: same glyphs, more coverage */
                            frame_clear(&tx, 26, 30, 40);
                            int plain = text_face_draw(&tx, "key", 0.5f, 40.0f, white, NULL, 0);
                            int outlined = text_face_draw(&tx, "key", 0.5f, 40.0f, white, black, 3);
                            CHECK(outlined > plain, "text: the outline adds coverage -> %d vs %d", outlined, plain);

                            /* fit-to-width: a short word takes the full cap height, a long line shrinks to the
                               width budget — the rule measured off three films (8.1% for one word, 3.5% for a
                               two-word line) */
                            frame_clear(&tx, 26, 30, 40);
                            float px_short = 0, px_long = 0;
                            /* a 0.2 width budget on a 320px frame is 64px: the long line must shrink to it,
                               the short word must not care */
                            text_face_fit(&tx, "key", 0.6f, 0.08f, 0.2f, white, black, 3, &px_short);
                            text_face_fit(&tx, "it was under the mat", 0.6f, 0.08f, 0.2f, white, black, 3, &px_long);
                            int w_long = text_face_width("it was under the mat", px_long);
                            CHECK(fabsf(px_short - 0.08f * 180.0f) < 0.01f && px_long < px_short &&
                                  (float)w_long <= 0.2f * 320.0f + 2.0f,
                                  "text: a long line shrinks to fit the width budget -> %.1fpx vs %.1fpx, %dpx wide",
                                  px_short, px_long, w_long);
                            frame_release(&tx);
                        }
}
