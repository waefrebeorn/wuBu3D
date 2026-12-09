/* wu_tests_ramp_6_b — the tail of wu_test_ramp_6, moved out because the unit had grown past the ceiling the doctrine sets for a test function.
   Cut at a top-level block boundary, in call order, so the suite's output is unchanged. Called by its parent unit. */
#include "wu_tests.h"

#define T6_ALB_SENTINEL 0xA5
#define T6_RGB_CH 3  /* == FR_CH (wu_frame.h); local copy because the include checker
                        does not count a macro-only header as used */

void wu_test_ramp_6_b(void)
{
    {
        /* ---- emission: light that does not come from a lamp ---- */
        Frame gf;
        if (frame_alloc(&gf, 96, 96, 1)) {
            Cam cam = cam_make(v3(0, 0, 6), v3(0, 0, 0), 50.0f, 96, 96);
            V3 board[4] = { v3(-1, 0.6f, 0), v3(1, 0.6f, 0), v3(1, -0.6f, 0), v3(-1, -0.6f, 0) };

            /* the pass-through control: with nothing emitting, the composite must not touch one byte */
            frame_clear(&gf, 0, 0, 0);
            glow_clear(&gf);
            float lin[96 * 96 * 3];
            for (int i = 0; i < 96 * 96 * 3; ++i) lin[i] = 0.2f;
            float before[96 * 96 * 3];
            for (int i = 0; i < 96 * 96 * 3; ++i) before[i] = lin[i];
            int touched = glow_add(&gf, lin, 96 * 96 * 3);
            int same = (memcmp(lin, before, sizeof(before)) == 0);
            CHECK(touched == 0 && same,
                  "glow: with nothing emitting the composite is a true no-op -> %d px touched, identical %d",
                  touched, same);

            /* an emitting board: added, not clamped, and it does not need a light to be visible */
            for (int i = 0; i < 96 * 96 * 3; ++i) gf.zb[i / 3] = 1e30f;
            int px = glow_quad(&gf, &cam, board, v3(0, 0, 1), v3(1.0f, 0.25f, 0.12f), 4.0f, 0);
            for (int i = 0; i < 96 * 96 * 3; ++i) lin[i] = 0.2f;
            int add = glow_add(&gf, lin, 96 * 96 * 3);
            float centre = gf.emis[((48 * 96) + 48) * 3];
            /* The claim that matters is UNIFORMITY, not that two counters agree: before the shared-edge fix every
               pixel on the quad's diagonal was claimed by both triangles and emitted twice, so the board carried a
               brighter seam and the maximum was 8.0 instead of 4.0. A min/max over the emissive buffer catches that
               exactly, and an off-by-two in two different counters cannot hide it. */
            float emin = 1e30f, emax = -1e30f;
            for (int i = 0; i < 96 * 96; ++i) {
                float v = gf.emis[i * 3];
                if (v > 0.0f) { if (v < emin) emin = v; if (v > emax) emax = v; }
            }
            CHECK(px > 500 && px < 1100 && fabsf(centre - 4.0f) < 1e-4f && fabsf(emin - 4.0f) < 1e-4f &&
                  fabsf(emax - 4.0f) < 1e-4f && fabsf(lin[((48 * 96) + 48) * 3] - 4.2f) < 1e-3f,
                  "glow: the board emits a uniform 4.0 with no brighter seam (min %.3f max %.3f), 4.2 over ambient, %d px",
                  (double)emin, (double)emax, px);
            int doubles = 0;
            for (int i = 0; i < 96 * 96; ++i) if (gf.emis[i * 3] > 4.5f) doubles++;
            CHECK(doubles == 0 && add == px,
                  "glow: every pixel is claimed by exactly one triangle -> %d doubled, %d written / %d composited",
                  doubles, px, add);

            /* occlusion: the same board behind a wall at z = 3 must not glow through it */
            glow_clear(&gf);
            for (int i = 0; i < 96 * 96; ++i) gf.zb[i] = 3.0f;
            V3 behind[4] = { v3(-1, 0.6f, -2), v3(1, 0.6f, -2), v3(1, -0.6f, -2), v3(-1, -0.6f, -2) };
            int hidden = glow_quad(&gf, &cam, behind, v3(0, 0, 1), v3(1, 1, 1), 2.0f, 0);
            /* and the same geometry in FRONT of that wall does glow. zb holds VIEW depth, so a wall at zb = 3 is
               3 units from the eye and "in front" means world z = 4 (view 2), not world z = 2 (view 4) — the first
               version of this test put the near board behind the wall and got 0 for both counts. */
            V3 infront[4] = { v3(-1, 0.6f, 4), v3(1, 0.6f, 4), v3(1, -0.6f, 4), v3(-1, -0.6f, 4) };
            int seen = glow_quad(&gf, &cam, infront, v3(0, 0, 1), v3(1, 1, 1), 2.0f, 0);
            CHECK(hidden == 0 && seen > 1000,
                  "glow: a board behind a wall does not glow through it, in front of it does -> %d / %d px",
                  hidden, seen);

            /* TEXEL-WISE emission. The uniform glow_quad above made the whole panel one value, which rendered as a
               white slab with a halo — every assertion passed because a uniform board is uniform. A sign glows only
               where the tile is bright, so this is the gate that would have caught it: a half-bright tile must
               produce a hot half and a cold half, and no depth must be written. */
            glow_clear(&gf);
            /* alb is malloc-uninitialized BY DESIGN (frame_clear must not zero it: it doubles as the ink
               mask). Sentinel-fill it so "writes no albedo" below is a real check on any heap layout —
               asserting ==0 on fresh malloc pages passed only until an earlier test's freed buffer was
               recycled into alb (the blur-scratch change exposed exactly that). */
            if (gf.alb) memset(gf.alb, T6_ALB_SENTINEL, (size_t)gf.w * gf.h * T6_RGB_CH);
            static const uint8_t half_tile[4 * 3] = { 255, 255, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0 };
            Tex ht = { half_tile, 4, 1 };
            for (int i = 0; i < 96 * 96; ++i) gf.zb[i] = 1e30f;
            float g2[3] = { 2.0f, 2.0f, 2.0f };
            V3 flat[4] = { v3(-2, 1, 0), v3(2, 1, 0), v3(2, -1, 0), v3(-2, -1, 0) };
            int epx = tex_quad_emit(&gf, &cam, &ht, flat, v3(0, 0, 1), g2, 0);
            float hotv = gf.emis[((48 * 96) + 20) * 3];      /* left third of the quad: bright texels */
            float coldv = gf.emis[((48 * 96) + 76) * 3];     /* right third: dark texels */
            int zb_untouched = (gf.zb[(48 * 96) + 48] > 1e29f);
            int alb_untouched = (gf.alb[((48 * 96) + 20) * 3] == T6_ALB_SENTINEL);
            CHECK(epx > 1000 && fabsf(hotv - 2.0f) < 1e-4f && fabsf(coldv) < 1e-4f &&
                  zb_untouched && alb_untouched,
                  "glow: a texel-wise emitter lights only its bright texels (%.2f vs %.2f), writes no depth, no albedo",
                  (double)hotv, (double)coldv);
            frame_release(&gf);
        }
    }
    {
        /* ---- the exposure sheet: per-layer holds, which is what limited animation actually is ---- */
        WuSheet *sh = sheet_new(3);
        if (sh) {
            sheet_set(sh, 0, 1, 0);      /* body on ones */
            sheet_set(sh, 1, 2, 0);      /* hair on twos */
            sheet_set(sh, 2, 3, 0);      /* effects on threes */
            int d0 = sheet_drawings(sh, 0, 1.0f, 24.0f);
            int d1 = sheet_drawings(sh, 1, 1.0f, 24.0f);
            int d2 = sheet_drawings(sh, 2, 1.0f, 24.0f);
            int all = sheet_drawings_all(sh, 1.0f, 24.0f);
            CHECK(d0 == 24 && d1 == 12 && d2 == 8 && all == 44,
                  "sheet: one 24 fps second of ones+twos+threes costs 24/12/8 = 44 drawings, not 3x24=72 -> %d/%d/%d",
                  d0, d1, d2);

            /* three seconds on threes is exactly a third of the frames, and the sum stays proportional */
            CHECK(sheet_drawings(sh, 2, 3.0f, 24.0f) == 24 && sheet_drawings_all(sh, 3.0f, 24.0f) == 132,
                  "sheet: three seconds on threes is 24 drawings, and the shot totals 132 -> %d / %d",
                  sheet_drawings(sh, 2, 3.0f, 24.0f), sheet_drawings_all(sh, 3.0f, 24.0f));

            /* the skip test, as a bitmask: which layers changed since the previous frame */
            unsigned f0 = sheet_dirty(sh, 0), f1 = sheet_dirty(sh, 1);
            unsigned f2 = sheet_dirty(sh, 2), f3 = sheet_dirty(sh, 3), f4 = sheet_dirty(sh, 4);
            CHECK(f0 == 7u && f1 == 1u && f2 == 3u && f3 == 5u && f4 == 3u,
                  "sheet: dirty layers are 111/001/011/101/011 over the first five frames -> %u/%u/%u/%u/%u",
                  f0, f1, f2, f3, f4);

            /* an offset delays a layer: it holds drawing 0 until its start frame, then advances on its own hold */
            WuSheet *late = sheet_new(1);
            if (late) {
                sheet_set(late, 0, 2, 5);
                int c4 = sheet_cell(late, 0, 4), c5 = sheet_cell(late, 0, 5);
                int c6 = sheet_cell(late, 0, 6), c7 = sheet_cell(late, 0, 7);
                CHECK(c4 == 0 && c5 == 0 && c6 == 0 && c7 == 1,
                      "sheet: a layer offset by 5 holds drawing 0 until frame 5, then advances on twos -> %d/%d/%d/%d",
                      c4, c5, c6, c7);
                /* drawing count must follow the changes, not a division: the offset makes drawing 0 one frame short */
                CHECK(sheet_drawings(late, 0, 1.0f, 24.0f) == 10,
                      "sheet: a late layer's drawing count is counted, not divided -> %d",
                      sheet_drawings(late, 0, 1.0f, 24.0f));
                sheet_free(late);
            }

            /* refusals, so a bad sheet fails where it is written rather than at render time */
            int bad_layer = sheet_set(sh, 3, 1, 0), bad_hold = sheet_set(sh, 0, 0, 0);
            CHECK(bad_layer == 0 && bad_hold == 0 && sheet_new(0) == NULL && sheet_layers(sh) == 3,
                  "sheet: an out-of-range layer, a zero hold and an empty sheet are all refused -> %d/%d/%d",
                  bad_layer, bad_hold, sheet_new(0) == NULL);
            sheet_free(sh);
        }
    }
}
