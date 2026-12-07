/* wu_ik implementation: the analytic two-bone solver, and FABRIK for anything longer. */
#define _POSIX_C_SOURCE 200809L
#include "wu_ik.h"

/* Chain segment cap: the length scratch and its bound must agree (value unchanged). */
#define IK_MAX_SEG 64
#define IK_EPS_LEN 1e-9f /* degenerate segment-length guard (all three dir sites) */

V2f ik2(V2f root, V2f target, float l1, float l2, int bend, V2f *elbow_out)
{
    float dx = target.x - root.x, dy = target.y - root.y;
    float d = sqrtf(dx * dx + dy * dy);
    float dmax = l1 + l2, dmin = fabsf(l1 - l2);
    if (d < 1e-6f) d = 1e-6f;
    float dcl = d < dmin ? dmin : (d > dmax ? dmax : d);
    float cosA = (l1 * l1 + dcl * dcl - l2 * l2) / (2.0f * l1 * dcl);
    cosA = clampf(cosA, -1.0f, 1.0f);
    float ang = atan2f(dy, dx) + (float)bend * acosf(cosA);
    V2f elbow = {root.x + l1 * cosf(ang), root.y + l1 * sinf(ang)};
    if (elbow_out) *elbow_out = elbow;
    float ux = dx / d, uy = dy / d;
    V2f end = {root.x + ux * dcl, root.y + uy * dcl};
    return end;
}

int ik_reachable(const V3 *pts, int n, V3 target)
{
    if (!pts || n < 2) return 0;
    float reach = 0.0f;
    for (int i = 1; i < n; ++i) reach += vlen(vsub(pts[i], pts[i - 1]));
    return vlen(vsub(target, pts[0])) <= reach;
}

float ik_fabrik(V3 *pts, int n, V3 target, int iters, float tol)
{
    if (!pts || n < 2) return -1.0f;
    if (iters < 1) iters = 1;

    /* lengths are read once: every pass below must preserve them exactly */
    float len[IK_MAX_SEG];
    if (n - 1 > IK_MAX_SEG) return -1.0f;
    for (int i = 1; i < n; ++i) len[i - 1] = vlen(vsub(pts[i], pts[i - 1]));

    float total = 0.0f;
    for (int i = 0; i < n - 1; ++i) total += len[i];
    V3 root = pts[0];
    float dist = vlen(vsub(target, root));

    if (dist > total) {
        /* out of reach: straighten toward the target, which is the only honest answer */
        for (int i = 1; i < n; ++i) {
            V3 dir = vsub(target, pts[i - 1]);
            float dl = vlen(dir);
            dir = dl > IK_EPS_LEN ? vmul(dir, 1.0f / dl) : v3(0, 1, 0);
            pts[i] = vadd(pts[i - 1], vmul(dir, len[i - 1]));
        }
        return vlen(vsub(pts[n - 1], target));
    }

    for (int it = 0; it < iters; ++it) {
        float err = vlen(vsub(pts[n - 1], target));
        if (err <= tol) break;

        /* backward: end effector on the target, rebuild toward the root */
        pts[n - 1] = target;
        for (int i = n - 2; i >= 0; --i) {
            V3 dir = vsub(pts[i], pts[i + 1]);
            float dl = vlen(dir);
            dir = dl > IK_EPS_LEN ? vmul(dir, 1.0f / dl) : v3(0, 1, 0);
            pts[i] = vadd(pts[i + 1], vmul(dir, len[i]));
        }
        /* forward: root back where it belongs, rebuild outward */
        pts[0] = root;
        for (int i = 1; i < n; ++i) {
            V3 dir = vsub(pts[i], pts[i - 1]);
            float dl = vlen(dir);
            dir = dl > IK_EPS_LEN ? vmul(dir, 1.0f / dl) : v3(0, 1, 0);
            pts[i] = vadd(pts[i - 1], vmul(dir, len[i - 1]));
        }
    }
    return vlen(vsub(pts[n - 1], target));
}
