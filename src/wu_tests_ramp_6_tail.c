/* wu_tests_ramp_6_tail — the tail of wu_test_ramp_6, cut at a top-level block boundary in call order. The unit was still over the doctrine's
   ceiling for a test function; the suite's output is unchanged because the parent calls it in the same position. */
#include "wu_tests.h"

void wu_test_ramp_6_tail(void)
{
    {
        /* ---- inverted hull: the outline is DRAWN, not detected ---- */
        Frame hf;
        if (frame_alloc(&hf, 128, 128, 1)) {
            /* alb is malloc-uninitialized BY DESIGN (ink is albedo 0, see frame_clear: zeroing turns the
               whole background into ink). Sentinel-fill with a non-ink byte so the hull reads below do
               not depend on heap history -- retained scratch elsewhere shifted the layout and recycled
               bytes started reading as ink (same bug class as ramp_6_b). */
            if (hf.alb) memset(hf.alb, 0xA5, (size_t)hf.w * hf.h * FR_CH);
            Mesh box;
            mesh_init(&box);
            mk_box(&box, v3(0, 0, 0), v3(1, 1, 1), 200, 200, 200);

            /* Negative control first: a hull of zero width must paint exactly nothing. */
            Cam c0 = cam_make(v3(0, 0, 6), v3(0, 0, 0), 50.0f, 128, 128);
            frame_clear(&hf, 60, 60, 60);
            draw_mesh_deferred(&hf, &c0, &box, m4_identity(), 0);
            int px0 = ink_hull(&hf, &c0, &box, 0.0f, v3(0.05f, 0.05f, 0.06f));
            CHECK(px0 == 0, "ink: a hull of zero width paints nothing -> %d", px0);

            /* The claim: the line is a constant number of DEVICE PIXELS, so the same 3 px width gives the same
               3 px ring on a box at z=6 and at z=12. A world-space extrusion would halve the far ring. */
            int run[2] = { 0, 0 }, total[2] = { 0, 0 }, interior_ink[2] = { 0, 0 };
            for (int cfg = 0; cfg < 2; ++cfg) {
                Cam c2 = cam_make(v3(0, 0, cfg ? 12.0f : 6.0f), v3(0, 0, 0), 50.0f, 128, 128);
                frame_clear(&hf, 60, 60, 60);
                draw_mesh_deferred(&hf, &c2, &box, m4_identity(), 0);
                total[cfg] = ink_hull(&hf, &c2, &box, 3.0f, v3(0.05f, 0.05f, 0.06f));
                int row = 64, x = 0, started = 0;
                for (; x < 128; ++x) {
                    int i = row * 128 + x;
                    int is_ink = hf.alb[i * 3] < 20 && hf.alb[i * 3 + 1] < 20;
                    if (is_ink) { started = 1; run[cfg]++; }
                    else if (started) break;
                }
                int mid = (64 * 128) + 64;
                interior_ink[cfg] = (hf.alb[mid * 3] < 20) ? 1 : 0;
            }
            CHECK(run[0] >= 2 && run[0] <= 4 && run[1] >= 2 && run[1] <= 4 &&
                  run[0] == run[1] && interior_ink[0] == 0 && interior_ink[1] == 0,
                  "ink: the hull line is the same 3 px at z=6 and z=12 -> %d and %d px, interior %d/%d",
                  run[0], run[1], interior_ink[0], interior_ink[1]);
            CHECK(total[0] > 150 && total[0] < 1200 && total[1] > 80 && total[1] < total[0],
                  "ink: the hull paints a ring whose area falls with distance (perimeter shrinks) -> %d then %d px",
                  total[0], total[1]);
            mesh_free(&box);
            frame_release(&hf);
        }
    }
    {
        /* ---- text on a surface: ONE blitter, two targets ---- */
        Frame tf;
        static uint8_t tile[160 * 96 * 3];
        if (frame_alloc(&tf, 160, 96, 1)) {
            const uint8_t col[3] = { 236, 250, 89 }, out[3] = { 12, 10, 8 };
            frame_clear(&tf, 18, 24, 30);
            for (int i = 0; i < 160 * 96 * 3; i += 3) {
                tile[i] = 18; tile[i + 1] = 24; tile[i + 2] = 30;
            }
            int ink_f = text_face_draw(&tf, "GRADE PAYOUTS", 0.30f, 22.0f, col, out, 2);
            int ink_b = text_face_to_buffer(tile, 160, 96, "GRADE PAYOUTS", 0.30f, 22.0f, col, out, 2);
            int identical = (memcmp(tf.rgb, tile, 160 * 96 * 3) == 0);
            CHECK(ink_f == ink_b && ink_f > 400 && identical,
                  "text: the frame and the texture tile come out byte-identical -> %d/%d ink, %d",
                  ink_f, ink_b, identical);

            /* the tile is a usable SIGN: the line is centred, so its ink is balanced about the middle */
            int left = 160, right = -1;
            for (int y = 0; y < 96; ++y)
                for (int x = 0; x < 160; ++x) {
                    int i = (y * 160 + x) * 3;
                    if (tile[i] != 18 || tile[i + 1] != 24 || tile[i + 2] != 30) {
                        if (x < left) left = x;
                        if (x > right) right = x;
                    }
                }
            int lgap = left, rgap = 159 - right;
            CHECK(right > left && abs(lgap - rgap) <= 2,
                  "text: a sign tile is centred, not left-aligned -> %d px left, %d px right", lgap, rgap);

            /* clipping: a caption part-way off the top edge keeps its ink out of the target, and the count drops */
            int ink_clip = text_face_to_buffer(tile, 160, 96, "GRADE PAYOUTS", -0.10f, 22.0f, col, out, 2);
            CHECK(ink_clip > 0 && ink_clip < ink_b,
                  "text: a tile clips at its own edge instead of writing past it -> %d of %d px kept",
                  ink_clip, ink_b);
            frame_release(&tf);
        }
    }
    {
        /* ---- textures: bilinear exactness, then perspective ---- */
        static const uint8_t strip[4 * 3] = { 200, 0, 0, 200, 0, 0, 0, 0, 200, 0, 0, 200 };
        Tex tx = { strip, 4, 1 };
        float s[3];
        int ok0 = tex_sample(&tx, 0.125f, 0.5f, s) && fabsf(s[0] - 200.0f / 255.0f) < 1e-5f;
        float mid = 0.0f;
        tex_sample(&tx, 0.5f, 0.5f, s);
        mid = s[0];
        float cl = 0.0f, cr = 0.0f;
        tex_sample(&tx, -3.0f, 0.5f, s); cl = s[0];
        tex_sample(&tx, 4.0f, 0.5f, s); cr = s[0];
        CHECK(ok0 && fabsf(mid - 100.0f / 255.0f) < 1e-5f &&
              fabsf(cl - 200.0f / 255.0f) < 1e-5f && fabsf(cr) < 1e-5f,
              "tex: a texel centre is exact, the seam is the mean, and both edges clamp -> %.3f %.3f %.3f %.3f",
              s[0], mid, cl, cr);

        /* vertical order: row 0 is the TOP of the tile, matching how a PPM and a text tile are written. */
        static const uint8_t col2[2 * 3] = { 200, 0, 0, 0, 0, 200 };
        Tex tv = { col2, 1, 2 };
        float top = 0.0f, bot = 0.0f;
        tex_sample(&tv, 0.5f, 0.0f, s); top = s[2];
        tex_sample(&tv, 0.5f, 1.0f, s); bot = s[2];
        CHECK(fabsf(top) < 1e-5f && fabsf(bot - 200.0f / 255.0f) < 1e-5f,
              "tex: v = 0 is the top row and v = 1 the bottom -> blue %.3f then %.3f", top, bot);

        /* The gate that separates perspective-correct from affine. A quad receding to the right: the world
           midpoint (u = 0.5) projects well to the RIGHT of the screen-space midpoint, so a linear-in-screen uv
           would put the colour seam in visibly the wrong place. */
        Frame xf;
        if (frame_alloc(&xf, 160, 120, 1)) {
            /* alb background is uninitialized by design: zero it so the start/seam scan below finds the
               card, not recycled heap bytes (same class as the hf fix above). */
            if (xf.alb) memset(xf.alb, 0, (size_t)xf.w * xf.h * FR_CH);
            /* Two wrong versions of this test before it was right, both worth recording because both are the
               kind of thing that looks correct while being wrong:
                 1. far corners at world z = 10 with the eye at z = 8 — BEHIND the camera, so the near-clip guard
                    rejected the triangles and the card drew nothing (seam "found" in the background).
                 2. expectations computed from WORLD z. The projection divides by VIEW z, which is (eye - world z):
                    the u = 0.5 point has world z 5.5 and view z 2.5, so it lands at 92.9 px, not 85.8. The engine
                    was right both times; the arithmetic was mine.
               Current geometry keeps every corner in front of the eye and on screen. */
            Cam cam = cam_make(v3(0, 0, 8), v3(0, 0, 0), 50.0f, 160, 120);
            V3 quad[4] = { v3(-2.0f, 0.8f, 4.0f), v3(1.0f, 0.8f, 6.0f),
                           v3(1.0f, -0.8f, 6.0f), v3(-2.0f, -0.8f, 4.0f) };
            float one[3] = { 1.0f, 1.0f, 1.0f };
            frame_clear(&xf, 0, 0, 0);
            int wr = tex_quad(&xf, &cam, &tx, quad, v3(0, 0, 1), one, 0);
            /* skip the background: find where the card starts (bright), then where its seam falls to the dark half */
            int start = -1, seam = -1;
            for (int x = 0; x < 160; ++x) {
                int i = (60 * 160 + x) * 3;
                if (start < 0) { if (xf.alb[i] > 150) start = x; }
                else if (xf.alb[i] < 100) { seam = x; break; }
            }
            /* the u = 0.5 point is (-0.5, y, 5.0) in WORLD space -> view z 3.0; the corners are at view z 4 and 2 */
            float f = cam.f;
            float want_seam = 80.0f - f * 0.5f / 3.0f;
            float sx0 = 80.0f + f * (-2.0f) / 4.0f, sx1 = 80.0f + f * 1.0f / 2.0f;
            float screen_mid = 0.5f * (sx0 + sx1);
            CHECK(wr > 1500 && start >= 0 && seam >= 0 && fabsf((float)seam - want_seam) <= 2.0f &&
                  fabsf((float)seam - screen_mid) > 12.0f,
                  "tex: the seam sits on the projected 3D midpoint (%.1f px), not the screen midpoint (%.1f) -> %d",
                  (double)want_seam, (double)screen_mid, seam);

            /* tint is a multiply, so half-grey halves the albedo rather than shifting it */
            float half[3] = { 0.5f, 0.5f, 0.5f };
            frame_clear(&xf, 0, 0, 0);
            tex_quad(&xf, &cam, &tx, quad, v3(0, 0, 1), half, 0);
            int i0 = (60 * 160 + (start + 3)) * 3;
            CHECK(start >= 0 && abs((int)xf.alb[i0] - 100) <= 2,
                  "tex: a 0.5 tint halves the sample instead of shifting it -> %d (200 x 0.5)", xf.alb[i0]);
            frame_release(&xf);
        }
    }
}
