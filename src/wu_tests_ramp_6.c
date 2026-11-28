/* wu_tests_ramp_6 — test blocks 7..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_ramp_6(void)
{
    {
        /* ---- the tone ramp: a band is a colour decision, and the identity is a pass-through ---- */
        float alb[3] = { 0.80f, 0.52f, 0.40f };      /* warm skin, so the hue shift is measurable */
        float o[3];

        ToneRamp id;
        ramp_identity(&id);
        int same = 1, steps = 0;
        for (int s = 0; s <= 20; ++s) {
            float t = (float)s / 20.0f;
            ramp_shade(&id, t, 0.0f, alb, o);
            steps++;
            if (o[0] != alb[0] || o[1] != alb[1] || o[2] != alb[2]) same = 0;
        }
        CHECK(same && steps == 21,
              "ramp: identity passes the albedo through bitwise at 21 tones -> %d/%d", same, steps);

        /* With banding on, the same tone must NOT come back unchanged: that is the control the identity lacks. */
        ToneRamp r;
        ramp_identity(&r);
        r.n = 0;
        ramp_add(&r, 0.00f, 0.55f, 0.60f, 0.78f);    /* cool shadow */
        ramp_add(&r, 0.42f, 0.90f, 0.78f, 0.66f);    /* mid */
        ramp_add(&r, 0.74f, 1.12f, 1.02f, 0.86f);    /* warm light */
        ramp_shade(&r, 0.10f, 0.0f, alb, o);
        float alb_ratio = alb[1] / alb[2];           /* green over blue */
        float sh_ratio = o[1] / o[2];
        CHECK(r.n == 3 && fabsf(o[0] - 0.44f) < 1e-5f && fabsf(o[1] - 0.312f) < 1e-5f,
              "ramp: the shadow band is a tinted multiply, not a dim -> %.3f %.3f %.3f", o[0], o[1], o[2]);
        CHECK(fabsf(alb_ratio - 1.3f) < 1e-4f && fabsf(sh_ratio - 1.0f) < 1e-4f,
              "ramp: the shadow band shifts hue (g/b %.3f -> %.3f), which a scalar multiply cannot do",
              (double)alb_ratio, (double)sh_ratio);

        /* Half-open boundaries, the same rule wu_cut uses: a tone exactly on a boundary belongs to the band
           starting there, so no tone can ever fall between bands. */
        int b30 = ramp_band_at(&r, 0.30f), b42 = ramp_band_at(&r, 0.42f), b74 = ramp_band_at(&r, 0.74f);
        int b1 = ramp_band_at(&r, 1.0f), bneg = ramp_band_at(&r, -3.0f);
        CHECK(b30 == 0 && b42 == 1 && b74 == 2 && b1 == 2 && bneg == 0,
              "ramp: bands are half-open [at, next) and clamp -> %d/%d/%d/%d/%d", b30, b42, b74, b1, bneg);

        /* The anti-aliasing gate: the SAME tone gives a hard 1.0 on a flat surface and 0.7 when the tone's
           screen-space derivative is known. If width were ignored these two would be equal. */
        float hard = ramp_edge(0.43f, 0.42f, 0.0f, 0.0f);
        float soft = ramp_edge(0.43f, 0.42f, 0.0f, 0.05f);
        float mid_half = ramp_edge(0.42f, 0.42f, 0.0f, 0.05f);
        CHECK(fabsf(hard - 1.0f) < 1e-6f && fabsf(soft - 0.7f) < 1e-6f && fabsf(mid_half - 0.5f) < 1e-6f,
              "ramp: a band edge is 1 px soft from the tone derivative, not from geometry -> hard %.2f, soft %.2f, at-threshold %.2f",
              hard, soft, mid_half);

        /* Half-lambert: one formula, k=0 keeps the terminator at N.L=0 and k=1 moves it to 180 degrees. */
        float w0 = ramp_wrap(-1.0f, 0.0f), w1 = ramp_wrap(0.0f, 1.0f), w2 = ramp_wrap(1.0f, 1.0f);
        float w3 = ramp_wrap(-1.0f, 2.0f);
        int mono = 1;
        float prev = -1.0f;
        for (int s = 0; s <= 10; ++s) {
            float v = ramp_wrap(-1.0f + 0.2f * (float)s, 1.0f);
            if (v < prev) mono = 0;
            prev = v;
        }
        CHECK(fabsf(w0) < 1e-6f && fabsf(w1 - 0.5f) < 1e-6f && fabsf(w2 - 1.0f) < 1e-6f &&
              fabsf(w3 - 0.333333f) < 1e-4f && mono,
              "ramp: wrap k=0/1/2 -> %.3f %.3f %.3f %.3f, monotone %d", w0, w1, w2, (double)w3, mono);

        /* Capacity and ordering are refusals, not silent reordering. */
        ToneRamp full;
        ramp_identity(&full);
        full.n = 0;
        int added = 0;
        for (int k = 0; k < 8; ++k) added += ramp_add(&full, 0.1f * (float)k, 1.0f, 1.0f, 1.0f);
        int ninth = ramp_add(&full, 0.85f, 1.0f, 1.0f, 1.0f);
        int backward = ramp_add(&full, 0.05f, 1.0f, 1.0f, 1.0f);
        CHECK(added == 8 && ninth == 0 && backward == 0 && full.n == 8,
              "ramp: 8 bands fit, a 9th and a backward start are refused -> %d/%d/%d/%d",
              added, ninth, backward, full.n);
    }
    {
        /* ---- strand specular: the highlight of a cylinder, which a surface NDF cannot make ---- */
        V3 T = v3(1, 0, 0), N = v3(0, 1, 0), Vv = v3(0, 1, 0);

        /* Light and eye both perpendicular to the strand: full band. */
        float s1 = brdf_strand_spec(T, v3(0, 1, 0), Vv, 50.0f);
        /* Looking straight down the strand: no band at all. */
        float s2 = brdf_strand_spec(T, v3(1, 0, 0), Vv, 50.0f);
        /* 45 degrees either side: the dark gap that makes real hair read as banded rather than as a blob. */
        float s3 = brdf_strand_spec(T, vnorm(v3(1, 1, 0)), vnorm(v3(1, -1, 0)), 50.0f);
        CHECK(fabsf(s1 - 1.0f) < 1e-6f && s2 == 0.0f && s3 == 0.0f,
              "brdf: strand spec is 1.00 perpendicular and 0 at 0/45 degrees -> %.3f %.3f %.3f",
              s1, s2, s3);

        /* The point of having it: at a light in the surface plane the Lambert term is 0 while the strand term is
           fully lit, which is why hair flares at grazing angles and a normal-based lobe does not. */
        float lam = clampf(vdot(N, v3(0, 0, 1)), 0.0f, 1.0f);
        float s4 = brdf_strand_spec(T, v3(0, 0, 1), Vv, 50.0f);
        CHECK(lam == 0.0f && fabsf(s4 - 1.0f) < 1e-6f,
              "brdf: strand spec is lit (%.2f) where the surface term is dark (%.2f)", s4, lam);

        /* Two lobes on displaced tangents must give two peaks: that is what makes game hair read as layered.
           The single lobe is the control — one peak, and its position must not depend on the sweep. */
        /* Counting local maxima kept lying: a sharp lobe has a plateau of bit-identical samples at its top, and any
           neighbour test either splits the plateau into several peaks or misses it. So the claim is stated as the
           thing that actually matters and cannot depend on float ripple: ONE lobe puts its maximum on one side of
           the strand only, and TWO displaced lobes put a substantial maximum on BOTH sides, far apart. */
        float ang_lo = 0.0f, ang_hi = 0.0f, best_lo = 0.0f, best_hi = 0.0f;
        float one_lo = 0.0f, one_hi = 0.0f;
        for (int i = 0; i <= 180; ++i) {
            float ph = -1.5707963f + 3.1415927f * (float)i / 180.0f;
            V3 L = v3(sinf(ph), cosf(ph), 0.0f);
            float pair = brdf_hair_lobe(T, N, L, Vv, 0.35f, 40.0f) +
                         0.6f * brdf_hair_lobe(T, N, L, Vv, -0.35f, 10.0f);
            float one = brdf_hair_lobe(T, N, L, Vv, 0.35f, 40.0f);
            if (ph < 0.0f) {
                if (pair > best_lo) { best_lo = pair; ang_lo = ph; }
                if (one > one_lo) one_lo = one;
            } else {
                if (pair > best_hi) { best_hi = pair; ang_hi = ph; }
                if (one > one_hi) one_hi = one;
            }
        }
        CHECK(best_lo > 0.05f && best_hi > 0.05f && (ang_hi - ang_lo) > 1.0f && one_hi < 0.01f,
              "brdf: two displaced lobes peak on BOTH sides (%.2f at %.2f, %.2f at %.2f rad, %.0f deg apart) "
              "while one lobe is one-sided (%.3f on the far side)",
              best_lo, (double)ang_lo, best_hi, (double)ang_hi,
              (double)((ang_hi - ang_lo) * 57.2958f), one_hi);

        /* Charlie sheen: a real lobe, so it sees the light. The old scalar sheen is blind to L by construction —
           same value for both lights — which is the comparison that makes this a fix and not a rename. */
        /* Geometry chosen by evaluating the model first, so neither light sits in the degenerate H = N case where
           Charlie's D is legitimately almost zero: 0.148 and 0.067, 55% apart and both firmly lit. */
        V3 Vc = vnorm(v3(0.70f, 0.35f, 0.62f));
        V3 L1 = vnorm(v3(-0.55f, 0.55f, 0.63f));
        V3 L2 = vnorm(v3(0.42f, 0.80f, -0.43f));
        float c1 = brdf_sheen_charlie(N, L1, Vc, vnorm(vadd(L1, Vc)), 0.5f);
        float c2 = brdf_sheen_charlie(N, L2, Vc, vnorm(vadd(L2, Vc)), 0.5f);
        float c1_swapped = brdf_sheen_charlie(N, Vc, L1, vnorm(vadd(L1, Vc)), 0.5f);
        float old_sheen = brdf_sheen(vdot(N, Vc), 0.5f, 1.0f);
        float rel = fabsf(c1 - c2) / (c1 > c2 ? c1 : c2 + 1e-9f);
        CHECK(fabsf(c1 - 0.1479f) < 5e-4f && fabsf(c2 - 0.0671f) < 5e-4f && rel > 0.05f && fabsf(c1 - c1_swapped) < 1e-6f,
              "brdf: charlie sheen sees the light (%.4f vs %.4f, %.0f%% apart) and is reciprocal (%.4f), "
              "where the old sheen is a constant %.4f for both", c1, c2, rel * 100.0f, c1_swapped, old_sheen);
    }
    {
        /* ---- inverted hull: the outline is DRAWN, not detected ---- */
        Frame hf;
        if (frame_alloc(&hf, 128, 128, 1)) {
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
            static const uint8_t half_tile[4 * 3] = { 255, 255, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0 };
            Tex ht = { half_tile, 4, 1 };
            for (int i = 0; i < 96 * 96; ++i) gf.zb[i] = 1e30f;
            float g2[3] = { 2.0f, 2.0f, 2.0f };
            V3 flat[4] = { v3(-2, 1, 0), v3(2, 1, 0), v3(2, -1, 0), v3(-2, -1, 0) };
            int epx = tex_quad_emit(&gf, &cam, &ht, flat, v3(0, 0, 1), g2, 0);
            float hotv = gf.emis[((48 * 96) + 20) * 3];      /* left third of the quad: bright texels */
            float coldv = gf.emis[((48 * 96) + 76) * 3];     /* right third: dark texels */
            int zb_untouched = (gf.zb[(48 * 96) + 48] > 1e29f);
            int alb_untouched = (gf.alb[((48 * 96) + 20) * 3] == 0);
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
