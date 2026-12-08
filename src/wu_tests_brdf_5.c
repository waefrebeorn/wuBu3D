/* wu_tests_brdf_5 — test blocks 6..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_f16.h"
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
                            g.gnrm[i * 3] = 0; g.gnrm[i * 3 + 1] = 0; g.gnrm[i * 3 + 2] = 0x3C00; /* f16 1.0 */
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

                    /* --- lens flare and caustics --- */

                    /* --- sRGB transfer and frustum culling --- */

                    /* --- the baked display face (Anton) --- */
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
