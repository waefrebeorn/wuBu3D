/* wu_grab implementation. */
#include "wu_grab.h"

#define GRAB_DIM 3 /* the 3x3 rotation block being inverted */
#define GRAB_AUG_W 6 /* 3x3 block + identity rhs in the Gauss-Jordan solve */
/* Row-major M4 translation slots: read and written in both places below. */
#define GRAB_TX 3
#define GRAB_TY 7
#define GRAB_TZ 11
#define GRAB_EPS_LEN 1e-6f /* degenerate-length guard (approach + pair distance) */

/* Gauss-Jordan on the 3x3 block, with the translation solved after it: a 4x4 inverse where the bottom row
   is known to be (0,0,0,1) is cheaper and has one failure mode instead of three. */
int grab_grip(M4 hand, M4 want, M4 *out)
{
    if (!out) return -1;
    /* M4 is ROW-major in this engine with the translation in m[3], m[7], m[11] — not the column-major
       m[12..14] that most libraries use. Assuming otherwise inverted a matrix that was never read that way,
       and the round trip missed by 1.40 units. */
    float a[GRAB_DIM][GRAB_AUG_W];
    for (int r = 0; r < GRAB_DIM; ++r) {
        for (int c = 0; c < GRAB_DIM; ++c) a[r][c] = hand.m[r * 4 + c];
        for (int c = 0; c < GRAB_DIM; ++c) a[r][GRAB_DIM + c] = (r == c) ? 1.0f : 0.0f;
    }
    for (int col = 0; col < GRAB_DIM; ++col) {
        int piv = col;
        for (int r = col + 1; r < GRAB_DIM; ++r)
            if (fabsf(a[r][col]) > fabsf(a[piv][col])) piv = r;
        if (fabsf(a[piv][col]) < 1e-8f) return 1;                    /* singular: no grip exists */
        if (piv != col) for (int c = 0; c < GRAB_AUG_W; ++c) { float t = a[col][c]; a[col][c] = a[piv][c]; a[piv][c] = t; }
        float inv = 1.0f / a[col][col];
        for (int c = 0; c < GRAB_AUG_W; ++c) a[col][c] *= inv;
        for (int r = 0; r < GRAB_DIM; ++r) {
            if (r == col) continue;
            float f = a[r][col];
            if (f == 0.0f) continue;
            for (int c = 0; c < GRAB_AUG_W; ++c) a[r][c] -= f * a[col][c];
        }
    }
    M4 invh = m4_identity();
    for (int r = 0; r < GRAB_DIM; ++r)
        for (int c = 0; c < GRAB_DIM; ++c) invh.m[r * 4 + c] = a[r][GRAB_DIM + c];

    /* translation of the inverse: -R^-1 * t, in the same row-major slots */
    V3 t = v3(hand.m[GRAB_TX], hand.m[GRAB_TY], hand.m[GRAB_TZ]);
    V3 it = vmul(m4_dir(invh, t), -1.0f);
    invh.m[GRAB_TX] = it.x; invh.m[GRAB_TY] = it.y; invh.m[GRAB_TZ] = it.z;

    *out = m4_mul(invh, want);
    return 0;
}

void grab_attach(M4 hand, M4 grip, V3 *pts, int n)
{
    if (!pts) return;
    M4 hg = m4_mul(hand, grip);
    for (int i = 0; i < n; ++i) pts[i] = m4_point(hg, pts[i]);
}

float grab_place_on(const V3 *pts, int n, float surface_y)
{
    if (!pts || n < 1) return 0.0f;
    float lo = pts[0].y;
    for (int i = 1; i < n; ++i) if (pts[i].y < lo) lo = pts[i].y;
    return surface_y - lo;
}

V3 grab_target(V3 obj, V3 approach, float standoff)
{
    float l = vlen(approach);
    if (l < GRAB_EPS_LEN) return obj;
    return vadd(obj, vmul(approach, standoff / l));
}

V3 grab_snap3(V3 p, float grid)
{
    if (grid <= 1e-6f) return p;
    return v3(roundf(p.x / grid) * grid, roundf(p.y / grid) * grid, roundf(p.z / grid) * grid);
}

float grab_rigidity(const V3 *a, const V3 *b, int n)
{
    if (!a || !b || n < 2) return 0.0f;
    float sum = 0.0f;
    int cnt = 0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            float da = vlen(vsub(a[i], a[j])), db = vlen(vsub(b[i], b[j]));
            if (da > GRAB_EPS_LEN) { sum += db / da; cnt++; }
        }
    return cnt ? sum / (float)cnt : 0.0f;
}
