/* wu_tests_curve_11 — Catmull-Rom and Bezier, the last two capabilities that lived only in `legacy/render2.c`.
 *
 * What each gate is for, since "it interpolates" is not a gate:
 *   1. a path curve must PASS THROUGH its control points, or a keyframe is not a position
 *   2. equally spaced collinear points must reduce to linear interpolation — the only case with an answer known by hand
 *   3. C1 across segments: the velocity leaving one segment equals the velocity entering the next, which is the whole
 *      reason to use Catmull-Rom for a camera move instead of a sequence of lerps
 *   4. t is clamped, so extrapolating past a segment does not silently produce a different curve
 *   5. Bezier endpoints are its first and last control points, and symmetric handles give the midpoint
 */
#include "wu_tests.h"
#include "wu_math.h"

static void curve_checks(void)
{
    /* 1. passes through */
    CHECK(fabsf(catmull_rom(-2.0f, 5.0f, 9.0f, 11.0f, 0.0f) - 5.0f) < 1e-6f,
          "curve: Catmull-Rom is p1 at t=0 -> %.6f", (double)catmull_rom(-2.0f, 5.0f, 9.0f, 11.0f, 0.0f));
    CHECK(fabsf(catmull_rom(-2.0f, 5.0f, 9.0f, 11.0f, 1.0f) - 9.0f) < 1e-6f,
          "curve: Catmull-Rom is p2 at t=1 -> %.6f", (double)catmull_rom(-2.0f, 5.0f, 9.0f, 11.0f, 1.0f));

    /* 2. collinear, equally spaced -> exactly linear */
    {
        float worst = 0.0f;
        for (int i = 0; i <= 10; ++i) {
            float t = (float)i / 10.0f;
            float want = 1.0f + t;                 /* between p1=1 and p2=2 on the line 0,1,2,3 */
            float got = catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, t);
            if (fabsf(got - want) > worst) worst = fabsf(got - want);
        }
        CHECK(worst < 1e-6f,
              "curve: equally spaced collinear points interpolate linearly -> worst error %.2e", (double)worst);
    }

    /* 3. C1: velocity out of (0,1,2,3) == velocity into (1,2,3,4) */
    {
        const float h = 1e-4f;
        float v_out = (catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, 1.0f) - catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, 1.0f - h)) / h;
        float v_in  = (catmull_rom(1.0f, 2.0f, 3.0f, 4.0f, h) - catmull_rom(1.0f, 2.0f, 3.0f, 4.0f, 0.0f)) / h;
        CHECK(fabsf(v_out - v_in) < 1e-2f,
              "curve: C1 across a keyframe, velocity %.4f out and %.4f in", (double)v_out, (double)v_in);
    }

    /* 4. clamped, and the clamp agrees with the endpoint exactly */
    CHECK0(catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, -0.7f) == catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, 0.0f) &&
           catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, 2.3f) == catmull_rom(0.0f, 1.0f, 2.0f, 3.0f, 1.0f),
           "curve: t outside [0,1] is clamped to the segment, not extrapolated");

    /* 5. Bezier */
    CHECK0(fabsf(bezier3(3.0f, 7.0f, -4.0f, 2.0f, 0.0f) - 3.0f) < 1e-6f &&
           fabsf(bezier3(3.0f, 7.0f, -4.0f, 2.0f, 1.0f) - 2.0f) < 1e-6f,
           "curve: Bezier endpoints are its first and last control points");
    CHECK(fabsf(bezier3(0.0f, 0.0f, 1.0f, 1.0f, 0.5f) - 0.5f) < 1e-6f,
          "curve: symmetric Bezier handles give the midpoint -> %.6f", (double)bezier3(0.0f, 0.0f, 1.0f, 1.0f, 0.5f));

    /* the V3 forms are the scalar form per component, which is what a camera path calls */
    {
        V3 a = v3(0, 0, 0), b = v3(1, 2, 3), c = v3(4, 5, 6), d = v3(7, 8, 9);
        V3 p = catmull_rom3(a, b, c, d, 0.37f);
        float ref = catmull_rom(0.0f, 1.0f, 4.0f, 7.0f, 0.37f);
        CHECK(fabsf(p.x - ref) < 1e-6f && p.x != b.x && p.x != c.x,
              "curve: catmull_rom3 matches the scalar form on x -> %.6f vs %.6f", (double)p.x, (double)ref);
    }
}

void wu_test_curve_11(void)
{
    curve_checks();
}
