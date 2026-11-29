/* wu_test_colour_23 — sRGB transfer: mid-grey, endpoints, round-trip.

   Extracted from wu_tests_brdf_5.c's screen-space scope. The seam was found by scanning braces with comments and
   string literals stripped: the naive count was off because CHECK format strings contain braces, which is what made
   three earlier attempts at this file split a scope open or close one early. This scope reads no variable from any
   enclosing level. */
#include "wu_tests.h"

void wu_test_colour_23(void)
{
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
}
