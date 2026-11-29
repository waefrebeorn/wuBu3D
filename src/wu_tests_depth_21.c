/* wu_test_depth_21 — depth conventions: reversed-Z, the z^2 law, cube faces, displacement.

   Extracted from wu_tests_brdf_5.c's screen-space scope. The seam was found by scanning braces with comments and
   string literals stripped: the naive count was off because CHECK format strings contain braces, which is what made
   three earlier attempts at this file split a scope open or close one early. This scope reads no variable from any
   enclosing level. */
#include "wu_tests.h"

void wu_test_depth_21(void)
{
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
}
