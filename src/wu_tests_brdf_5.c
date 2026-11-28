/* wu_tests_brdf_5 — test blocks 6..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_brdf_5(void)
{
    {
        /* straight-on refraction through glass must bend and stay a unit vector */
        V3 d = vnorm(v3(0.4f, -1.0f, 0.0f));
        V3 out;
        int rc = brdf_refract(d, v3(0, 0, 1), 1.5f, &out);
        CHECK(rc == 0 && fabsf(vlen(out) - 1.0f) < 1e-5f && vdot(out, d) > 0.0f,
              "brdf: refraction keeps a unit direction pointing forward -> |d| %.4f", vlen(out));

        /* TIR needs light LEAVING a dense medium: eta = 1/ior > 1 only when ior < 1, so the incident medium
           is glass and the far side is air. Testing it with ior 2.42 (entering diamond) can never produce
           total internal reflection — the first version of this assertion was asking for an impossible case. */
        V3 grazing = vnorm(v3(1.0f, 0.02f, 0.0f));
        V3 tir;
        int rct = brdf_refract(grazing, v3(0, 0, 1), 0.66f, &tir);
        CHECK(rct == -1 && fabsf(tir.x) < 1e-9f,
              "brdf: total internal reflection is reported, not faked -> rc %d", rct);

        /* Beer-Lambert: no thickness is no absorption, and doubling thickness squares the transmission */
        V3 none = brdf_beer_lambert(v3(1.0f, 1.0f, 1.0f), 0.0f);
        V3 t1 = brdf_beer_lambert(v3(1.0f, 1.0f, 1.0f), 0.5f);
        V3 t2 = brdf_beer_lambert(v3(1.0f, 1.0f, 1.0f), 1.0f);
        CHECK(fabsf(none.x - 1.0f) < 1e-6f && fabsf(t2.x - t1.x * t1.x) < 1e-6f && t1.x > 0.5f,
              "brdf: absorption is exponential in thickness -> %.4f, %.4f (squared %.4f)", t1.x, t2.x, t1.x * t1.x);

        /* and a red-absorbing medium keeps more red than green — the reason glass tints */
        V3 tint = brdf_beer_lambert(v3(0.2f, 1.2f, 1.2f), 1.0f);
        CHECK(tint.x > tint.y * 2.0f, "brdf: a channel with less sigma survives more -> %.3f vs %.3f", tint.x, tint.y);

        /* F0 from IOR: the textbook values, which is the only reason this function is trustworthy */
        CHECK(fabsf(brdf_ior_to_f0(1.5f) - 0.04f) < 0.005f && fabsf(brdf_ior_to_f0(1.0f)) < 1e-9f,
              "brdf: F0(glass 1.5) ~ 0.04 and F0(1.0) = 0 -> %.4f, %.4f",
              brdf_ior_to_f0(1.5f), brdf_ior_to_f0(1.0f));

        /* clearcoat: strongest head-on, and coat 0 switches it off entirely (control) */
        float c_head = brdf_clearcoat(1.0f, 1.0f, 1.0f);
        float c_graze = brdf_clearcoat(0.2f, 0.1f, 1.0f);
        CHECK(c_head > c_graze && brdf_clearcoat(1.0f, 1.0f, 0.0f) == 0.0f,
              "brdf: clearcoat peaks head-on and switches off at 0 -> %.4f vs %.4f", c_head, c_graze);

        /* sheen: grows toward grazing angles, and amount 0 is the identity */
        float s_face = brdf_sheen(1.0f, 0.4f, 1.0f);
        float s_edge = brdf_sheen(0.1f, 0.4f, 1.0f);
        CHECK(s_edge > s_face && brdf_sheen(0.1f, 0.4f, 0.0f) == 0.0f,
              "brdf: sheen rises toward grazing -> %.3f face vs %.3f edge", s_face, s_edge);
        /* rough cloth has a broader, weaker rim than smooth cloth */
        CHECK(brdf_sheen(0.5f, 1.0f, 1.0f) > brdf_sheen(0.5f, 0.05f, 1.0f),
              "brdf: rough cloth has the broader sheen -> %.3f vs %.3f",
              brdf_sheen(0.5f, 1.0f, 1.0f), brdf_sheen(0.5f, 0.05f, 1.0f));
    }
    {
        /* an edge through the pixel centre is half-covered at every sample count — the property a single
           boolean test can never have */
        CHECK(fabsf(aa_coverage(0.0f, 4) - 0.5f) < 1e-6f && fabsf(aa_coverage(0.0f, 8) - 0.5f) < 1e-6f,
              "aa: an edge through the centre is half covered -> %.3f / %.3f",
              aa_coverage(0.0f, 4), aa_coverage(0.0f, 8));
        /* fully in / fully out, and monotonic in between */
        CHECK(aa_coverage(1.0f, 4) == 1.0f && aa_coverage(-1.0f, 4) == 0.0f &&
              aa_coverage(-0.2f, 4) < aa_coverage(0.2f, 4),
              "aa: coverage is monotonic and saturates -> %.2f, %.2f",
              aa_coverage(-0.2f, 4), aa_coverage(0.2f, 4));

        Frame f;
        if (frame_alloc(&f, 48, 32, 0)) {
            /* a hard vertical edge: left black, right white */
            for (int y = 0; y < 32; ++y)
                for (int x = 0; x < 48; ++x) {
                    uint8_t v = x < 24 ? 0 : 255;
                    f.rgb[(y * 48 + x) * 3] = f.rgb[(y * 48 + x) * 3 + 1] = f.rgb[(y * 48 + x) * 3 + 2] = v;
                }
            int edge_before = f.rgb[(16 * 48 + 24) * 3];
            aa_fxaa(&f, 1.0f);
            int edge_after = f.rgb[(16 * 48 + 24) * 3];
            /* the pixels either side of the seam must now differ from their old values: a blend happened */
            int left_after = f.rgb[(16 * 48 + 23) * 3];
            int right_after = f.rgb[(16 * 48 + 25) * 3];
            CHECK(edge_after >= 0 && edge_after <= 255 && (edge_after != edge_before || left_after > 0 || right_after < 255),
                  "aa: fxaa softens the seam -> %d|%d|%d around a %d|%d step",
                  left_after, edge_after, right_after, edge_before, f.rgb[(16 * 48 + 24) * 3]);

            /* negative control: a flat image is left byte-identical */
            frame_clear(&f, 77, 77, 77);
            uint8_t before[48 * 32 * 3];
            memcpy(before, f.rgb, sizeof(before));
            aa_fxaa(&f, 1.0f);
            CHECK0(memcmp(before, f.rgb, sizeof(before)) == 0,
                  "aa: a flat image is untouched by fxaa (control)");

            /* TAA: identical frames with no motion reproduce the current frame */
            Frame prev, out;
            if (frame_alloc(&prev, 48, 32, 0) && frame_alloc(&out, 48, 32, 0)) {
                frame_clear(&f, 100, 100, 100);
                frame_clear(&prev, 100, 100, 100);
                aa_taa(&out, &f, &prev, NULL, 0.9f, 0.1f);
                CHECK(out.rgb[0] == 100 && out.rgb[(10 * 48 + 10) * 3] == 100,
                      "aa: taa on a static frame reproduces it -> %d", out.rgb[0]);

                /* a hard change past the clamp must NOT blend history: the pixel takes the current value */
                frame_clear(&f, 200, 200, 200);
                frame_clear(&prev, 10, 10, 10);
                aa_taa(&out, &f, &prev, NULL, 0.9f, 0.1f);   /* 190 levels apart, clamp is 25 */
                CHECK(out.rgb[0] >= 195,
                      "aa: a change past the clamp rejects history -> %d (current 200, history 10)",
                      out.rgb[0]);

                /* --- screen-space: outline, soft particles, contact shadow --- */
                {
                    Frame g;
                    if (frame_alloc(&g, 64, 64, 1)) {          /* deferred: zb + nrm exist */
                        /* a flat plane at z=5, with a disc at z=3 stamped into it */
                        for (int i = 0; i < 64 * 64; ++i) {
                            g.zb[i] = 5.0f;
                            g.gnrm[i * 3] = 0.0f; g.gnrm[i * 3 + 1] = 0.0f; g.gnrm[i * 3 + 2] = 1.0f;
                        }
                        int cx = 32, cy = 32, rad = 10;
                        for (int y = 0; y < 64; ++y)
                            for (int x = 0; x < 64; ++x) {
                                int dx = x - cx, dy = y - cy;
                                if (dx * dx + dy * dy <= rad * rad) g.zb[y * 64 + x] = 3.0f;
                            }
                        frame_clear(&g, 120, 120, 120);        /* clear FIRST: it resets rgb */
                        for (int i = 0; i < 64 * 64; ++i) {    /* restore the depth we just built */
                            int x = i % 64, y = i / 64;
                            int dx = x - cx, dy = y - cy;
                            g.zb[i] = (dx * dx + dy * dy <= rad * rad) ? 3.0f : 5.0f;
                        }
                        int inked = post_outline(&g, 0.15f, 0.9f, v3(0, 0, 0));
                        /* a ring, not a blob: the count should sit near the circumference */
                        CHECK(inked > 20 && inked < 130,
                              "post: the outline traces the silhouette, not the shape -> %d px for r=%d", inked, rad);
                        /* the middle of the disc must survive untouched */
                        CHECK(g.rgb[(32 * 64 + 32) * 3] == 120,
                              "post: the outline leaves the interior alone -> %d", g.rgb[(32 * 64 + 32) * 3]);

                        /* negative control: a constant depth field inks nothing */
                        for (int i = 0; i < 64 * 64; ++i) g.zb[i] = 4.0f;
                        frame_clear(&g, 120, 120, 120);
                        int none = post_outline(&g, 0.15f, 0.9f, v3(0, 0, 0));
                        CHECK(none == 0, "post: a flat depth field inks nothing -> %d", none);

                        /* contact shadow: under the disc is darker than open floor */
                        for (int y = 0; y < 64; ++y)
                            for (int x = 0; x < 64; ++x) {
                                int dx = x - cx, dy = y - cy;
                                g.zb[y * 64 + x] = (dx * dx + dy * dy <= rad * rad) ? 3.0f : 5.0f;
                            }
                        /* the RECEIVER is the far surface (z=5) and the occluder is the near one (z=3), so the
                           darkening lands on the floor BESIDE the disc, not inside it: sampling the disc's own
                           centre found z=3 surrounded by z=3 and reported a perfectly lit 1.000. */
                        float beside = post_contact_shadow(&g, 32, 44, 6, 4.0f);
                        float open = post_contact_shadow(&g, 58, 58, 6, 4.0f);
                        float inside = post_contact_shadow(&g, 32, 32, 6, 4.0f);
                        CHECK(beside < 1.0f && beside >= 0.35f && open == 1.0f && inside == 1.0f,
                              "post: contact shadow darkens the floor beside the occluder only -> %.3f beside, %.3f open",
                              beside, open);
                        frame_release(&g);
                    }

                    /* soft particles: the sprite fades as it approaches the surface behind it */
                    /* "touching" means d = 0, not d = fade: at exactly `fade` units the sprite is by
                       definition fully opaque, which is what the first version of this assertion got wrong. */
                    CHECK(post_soft_particle(5.0f, 5.0f, 1.0f) == 0.0f &&
                          post_soft_particle(4.95f, 5.0f, 1.0f) < 0.1f,
                          "post: a sprite touching the surface is faded out -> %.3f at 0.05 units",
                          post_soft_particle(4.95f, 5.0f, 1.0f));
                    CHECK(fabsf(post_soft_particle(4.5f, 5.0f, 1.0f) - 0.5f) < 1e-5f,
                          "post: half a fade away is half covered -> %.3f",
                          post_soft_particle(4.5f, 5.0f, 1.0f));
                    CHECK0(post_soft_particle(1.0f, 5.0f, 1.0f) == 1.0f &&
                          post_soft_particle(6.0f, 5.0f, 1.0f) == 0.0f,
                          "post: beyond the fade is opaque, behind the scene is gone (controls)");

                    /* --- depth conventions, cube UVs, planar reflection, POM --- */
                    {
                        /* reversed-Z is 1/z and it must never produce an infinity */
                        CHECK(fabsf(depth_reversed_z(5.0f) - 0.2f) < 1e-6f &&
                              isfinite(depth_reversed_z(0.0f)),
                              "depth: reversed-Z is 1/z with a guarded zero -> %.4f", depth_reversed_z(5.0f));

                        /* the z^2 law, which is the entire argument for reversed-Z */
                        float d1 = depth_resolution(100.0f, 0.1f, 1000.0f, 24);
                        float d2 = depth_resolution(200.0f, 0.1f, 1000.0f, 24);
                        CHECK(fabsf(d2 / d1 - 4.0f) < 0.01f && d1 > 0.0f,
                              "depth: resolution degrades with z squared -> %.5f at 100, %.5f at 200", d1, d2);
                        float d_far = depth_resolution(1000.0f, 0.1f, 1000.0f, 24);
                        CHECK(d_far > 0.25f && d_far < 0.35f,
                              "depth: a 24-bit buffer steps ~0.3 units at 1000 with n=0.1 -> %.4f", d_far);
                        CHECK0(depth_resolution(100.0f, 0.1f, 1000.0f, 16) > d1 * 200.0f,
                              "depth: 16 bits is ~256x coarser than 24");

                        /* cube faces: opposite directions must land on opposite faces, uv in range */
                        int fa = -1, fb = -1;
                        float ua = -1, va = -1, ub = -1, vb = -1;
                        depth_cube_uv(v3(1, 0, 0), &fa, &ua, &va);
                        depth_cube_uv(v3(-1, 0, 0), &fb, &ub, &vb);
                        CHECK(fa == 0 && fb == 1 && ua >= 0 && ua <= 1 && va >= 0 && va <= 1,
                              "depth: +X and -X land on opposite cube faces -> %d / %d", fa, fb);
                        int fz = -1;
                        float uz = -1, vz = -1;
                        depth_cube_uv(v3(0, 0, 0.0001f), &fz, &uz, &vz);
                        CHECK(fz == 4, "depth: a near-zero direction still picks a face -> %d", fz);

                        /* planar reflection: a point ON the plane is a fixed point */
                        V3 on = depth_planar_reflect(v3(3, 2, 7), 2.0f);
                        V3 above = depth_planar_reflect(v3(3, 5, 7), 2.0f);
                        CHECK(fabsf(on.y - 2.0f) < 1e-6f && fabsf(above.y + 1.0f) < 1e-6f &&
                              on.x == 3.0f && on.z == 7.0f,
                              "depth: reflection fixes the plane and mirrors heights -> %.2f, %.2f", on.y, above.y);

                        /* POM: a zero height field is hit on the first layer at the original uv */
                        float flat_h[64];
                        for (int i = 0; i < 64; ++i) flat_h[i] = 0.0f;
                        float ou = -1, ov = -1;
                        int layer = depth_pom(flat_h, 8, 8, 0.5f, 0.5f, v3(0.2f, 0.0f, 0), 8, 0.1f, &ou, &ov);
                        CHECK(layer == 1 && fabsf(ou - 0.5f) < 1e-6f,
                              "depth: a flat height field is hit immediately -> layer %d at u %.3f", layer, ou);

                        /* height 1.0 means "recessed to the full depth", which the march reaches exactly on
                           its LAST layer — not a miss. The sample must also have moved along -u by then. */
                        float deep_h[64];
                        for (int i = 0; i < 64; ++i) deep_h[i] = 1.0f;
                        int l2 = depth_pom(deep_h, 8, 8, 0.5f, 0.5f, v3(0.2f, 0.0f, 0), 8, 0.1f, &ou, &ov);
                        CHECK(l2 == 8 && ou < 0.5f,
                              "depth: full depth is reached on the last layer, displaced -> layer %d, u %.4f", l2, ou);

                        /* a height the march cannot reach is a miss that returns the ORIGINAL uv, never a
                           partially-marched one */
                        float too_h[64];
                        for (int i = 0; i < 64; ++i) too_h[i] = 2.0f;
                        int l3 = depth_pom(too_h, 8, 8, 0.5f, 0.5f, v3(0.2f, 0.0f, 0), 8, 0.1f, &ou, &ov);
                        CHECK(l3 == 0 && fabsf(ou - 0.5f) < 1e-6f,
                              "depth: an unreachable height is a clean miss -> layer %d, u %.4f", l3, ou);

                        /* displacement: zero height is a fixed point, and it moves along the normal only */
                        V3 dp = depth_displace(v3(1, 2, 3), v3(0, 1, 0), 0.0f, 4.0f);
                        V3 du = depth_displace(v3(1, 2, 3), v3(0, 1, 0), 0.5f, 4.0f);
                        CHECK(dp.y == 2.0f && fabsf(du.y - 4.0f) < 1e-6f && du.x == 1.0f,
                              "depth: displacement moves along the normal by h*scale -> %.2f from %.2f", du.y, dp.y);
                    }

                    /* --- lens flare and caustics --- */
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

                    /* --- sRGB transfer and frustum culling --- */
                    {
                        /* mid-grey: 0.5 linear is 0.7354 encoded, the value every colour picker shows */
                        CHECK(fabsf(post_srgb_encode(0.5f) - 0.7354f) < 1e-3f,
                              "colour: 0.5 linear encodes to 0.7354 -> %.4f", post_srgb_encode(0.5f));
                        /* endpoints are exact and the pair inverts across the whole range */
                        float rt_ok = 1.0f;
                        for (int i = 0; i <= 20; ++i) {
                            float x = (float)i / 20.0f;
                            if (fabsf(post_srgb_decode(post_srgb_encode(x)) - x) > 1e-4f) rt_ok = 0.0f;
                        }
                        CHECK0(post_srgb_encode(0.0f) == 0.0f && fabsf(post_srgb_encode(1.0f) - 1.0f) < 1e-6f &&
                              rt_ok,
                              "colour: encode and decode are exact inverses over [0,1]");
                        /* the linear toe below 0.0031308 is linear: a pure power curve would crush it */
                        CHECK(fabsf(post_srgb_encode(0.002f) - 12.92f * 0.002f) < 1e-7f,
                              "colour: the transfer is linear in the toe -> %.6f", post_srgb_encode(0.002f));
                        /* and the reason the 2.2 approximation was replaced: at linear 0.01 the power curve
                           encodes 0.1233 against sRGB's 0.0999, so the approximation lifts shadows by ~19%.
                           (My first version of this claim said 60% — that number came from the DECODE
                           direction at a different input, not from this one.) */
                        float toe_srgb = post_srgb_encode(0.01f);
                        float toe_22 = powf(0.01f, 1.0f / 2.2f);
                        CHECK(toe_srgb < toe_22 * 0.85f,
                              "colour: sRGB keeps the toe darker than gamma 2.2 -> %.4f vs %.4f", toe_srgb, toe_22);

                        /* identity VP = the cube [-1,1]^3, which makes the plane set checkable by hand */
                        M4 idm = m4_identity();
                        float planes[24];
                        int prc = cam_frustum_planes(idm, planes);
                        int unit_ok = 1;
                        for (int p = 0; p < 6; ++p) {
                            float l = sqrtf(planes[p * 4] * planes[p * 4] + planes[p * 4 + 1] * planes[p * 4 + 1] +
                                            planes[p * 4 + 2] * planes[p * 4 + 2]);
                            if (fabsf(l - 1.0f) > 1e-5f) unit_ok = 0;
                        }
                        CHECK0(prc == 0 && unit_ok, "frustum: six planes, each of unit length");

                        int inside = cam_frustum_aabb(planes, v3(-0.5f, -0.5f, -0.5f), v3(0.5f, 0.5f, 0.5f));
                        int outside = cam_frustum_aabb(planes, v3(5, 5, 5), v3(6, 6, 6));
                        int straddle = cam_frustum_aabb(planes, v3(-1.2f, -0.2f, -0.2f), v3(-0.9f, 0.2f, 0.2f));
                        int just_out = cam_frustum_aabb(planes, v3(1.01f, 0, 0), v3(1.2f, 1, 1));
                        CHECK(inside == 1 && outside == 0 && straddle == 1 && just_out == 0,
                              "frustum: inside kept, outside dropped, straddling kept -> %d/%d/%d/%d",
                              inside, outside, straddle, just_out);
                    }

                    /* --- the baked display face (Anton) --- */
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
                }                                   /* end screen-space block */
                frame_release(&prev); frame_release(&out);
            }
            frame_release(&f);
        }
    }
}

/* --- GGX and Fresnel: reimplemented from legacy/render2.c, gated by the property that makes a microfacet distribution
   a distribution rather than a shape that looks right in a screenshot. */
void wu_test_ggx_10(void)
{
    /* Fresnel: exactly F0 head-on, exactly 1 at grazing, and monotone in between. */
    CHECK(fabsf(brdf_fresnel(1.0f, 0.04f) - 0.04f) < 1e-6f,
          "brdf: Fresnel at normal incidence is F0 -> %.5f", (double)brdf_fresnel(1.0f, 0.04f));
    CHECK(fabsf(brdf_fresnel(0.0f, 0.04f) - 1.0f) < 1e-6f,
          "brdf: Fresnel at grazing is 1 -> %.5f", (double)brdf_fresnel(0.0f, 0.04f));
    {
        /* F rises as the cosine FALLS: sweeping cos from 1 down to 0, not the other way. The first version swept upward
           and asserted monotone-increase, which is backwards — the gate was wrong, not the function. */
        float prev = -1.0f; int mono = 1;   /* a sentinel BELOW every value: 2.0 made the first comparison always fail */
        for (int i = 20; i >= 0; --i) {
            float f = brdf_fresnel((float)i / 20.0f, 0.04f);
            if (f < prev - 1e-7f) mono = 0;     /* as cos decreases, F must not fall */
            prev = f;
        }
        CHECK0(mono, "brdf: Fresnel rises monotonically from F0 to 1");
    }

    /* The gate that matters: \int D(h) (n.h) dw = 1 over the hemisphere. A normalisation error gives a highlight that
       looks plausible and is wrong by a constant — this is the only cheap way to see it. */
    {
        const float PI_F = 3.14159265f;
        for (int r = 0; r < 3; ++r) {
            const float rough = r == 0 ? 0.2f : (r == 1 ? 0.5f : 1.0f);
            const int N = 4000;
            double sum = 0.0;
            for (int i = 0; i < N; ++i) {
                float th = (0.5f + (float)i) * (0.5f * PI_F) / (float)N;   /* midpoint rule, 0..pi/2 */
                float c = cosf(th), s = sinf(th);
                sum += (double)brdf_ggx_d(c, rough) * c * 2.0 * PI_F * s * (0.5 * PI_F / N);
            }
            CHECK(fabs(sum - 1.0) < 0.02,
                  "brdf: GGX D integrates to 1 over the hemisphere at roughness %.1f -> %.4f", (double)rough, sum);
        }
    }

    /* Analytic value at the peak: D(1) = 1/(pi a2) with a2 = roughness^4. */
    {
        const float PI_F = 3.14159265f;
        for (int r = 0; r < 2; ++r) {
            const float rough = r == 0 ? 0.5f : 0.25f;
            float a = rough * rough, a2 = a * a;            /* alpha^2 == roughness^4 */
            float want = 1.0f / (PI_F * a2);
            float got = brdf_ggx_d(1.0f, rough);
            CHECK(fabsf(got - want) < 1e-2f * want,
                  "brdf: GGX peak at roughness %.2f is 1/(pi*roughness^4) = %.2f -> %.2f",
                  (double)rough, (double)want, (double)got);
        }
    }

    /* A rougher surface is a lower, wider peak — the ordering a highlight must have. */
    CHECK(brdf_ggx_d(1.0f, 0.2f) > brdf_ggx_d(1.0f, 0.6f) &&
          brdf_ggx_d(1.0f, 0.6f) > brdf_ggx_d(1.0f, 1.0f),
          "brdf: the GGX peak falls as roughness rises -> %.2f > %.2f > %.2f",
          (double)brdf_ggx_d(1.0f, 0.2f), (double)brdf_ggx_d(1.0f, 0.6f), (double)brdf_ggx_d(1.0f, 1.0f));
}
