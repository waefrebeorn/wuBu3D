/* wu_tests_shadowvec_29 — item 14: the 3x3 block's contiguous-load path, gated as an identity rather than a speed.

   The change replaces nine scalar taps (a load, a bounds test and a `lit++` each) with three 16-byte loads and a
   lane mask when the taps land on three consecutive texels. That is only allowed to be a rewrite of the SAME
   function, so the gate is bit-equality against the pre-change body, not a tolerance: every value must compare
   equal, not close. The pre-change body is kept here as `ref_lookup` — the definition the fast path has to
   reproduce — because the shipped function no longer contains a copy of it.

   The counts are what make the gate able to fail: the interior block demands 4096 vector-path pixels, and the
   WU_SHADOW_VEC=0 build (`make vecctl`) reports 0 there. The border block demands the opposite (0), so the two
   halves cannot both be satisfied by a build that ignores which path it took. */
#include "wu_tests.h"

/* The pre-item-14 sampler body, verbatim in arithmetic: normal offset, two light-space rows, two divides by
   z*tan, nine taps with a per-tap bounds test and the un-scaled bias. Radius 0 and spacing 1 only — that is the
   configuration the fast path claims, and the only one this oracle is written for. */
static float ref_lookup(Frame *f, V3 p, V3 n)
{
    const float *m = f->shadow.mat;
    float z0 = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
    if (z0 > 0.05f) {
        float texel_world = 2.0f * z0 * f->shadow.tan / (float)f->shadow.ssize;
        p = vadd(p, vmul(n, texel_world * SHADOW_NORMAL_OFFSET));
    }
    float x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    float y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    float z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
    if (z <= 0.05f) return 1.0f;
    float su = (x / (z * f->shadow.tan) * 0.5f + 0.5f) * f->shadow.ssize;
    float sv = (0.5f - y / (z * f->shadow.tan) * 0.5f) * f->shadow.ssize;
    int lit = 0, n_ = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int ix = (int)(su + (float)dx), iy = (int)(sv + (float)dy);
            n_++;
            if (ix < 0 || iy < 0 || ix >= f->shadow.ssize || iy >= f->shadow.ssize) { lit++; continue; }
            if (f->shadow.smap[iy * f->shadow.ssize + ix] + f->shadow.bias > z) lit++;
        }
    return (float)lit / (float)n_;
}

void wu_test_shadowvec_29(void)
{
    const int S = 64, WANT = 4096;
    Frame f;
    memset(&f, 0, sizeof f);
    float *smap = (float *)malloc((size_t)S * S * sizeof(float));
    if (!smap) { CHECK(0, "shadow vec: could not allocate a %dx%d map", S, S); return; }

    /* A depth field that crosses the receiver's depth: about half the taps fail the test, so the comparison is
       not being made over a function that returns 1.0f (or 0.0f) everywhere. */
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x)
            smap[y * S + x] = 3.90f + 0.20f * (float)((x * 7 + y * 13) % 64) / 64.0f;

    memset(f.shadow.mat, 0, sizeof f.shadow.mat);
    f.shadow.mat[0] = 4.0f;     /* su = (4*px/z*0.5 + 0.5) * 64 */
    f.shadow.mat[5] = 4.0f;
    f.shadow.mat[10] = -1.0f;   /* light depth is -pz */
    f.shadow.smap = smap;
    f.shadow.ssize = S;
    f.shadow.tan = 1.0f;
    f.shadow.bias = 0.02f;
    f.shadow.pcf = 9;
    f.shadow.pcf_texels = 1.0f;
    f.shadow_radius = 0.0f;

    /* Candidate points at a fixed light depth, on a grid fine enough to fill both populations: the same prologue
       the sampler runs is evaluated here only to CLASSIFY a point as interior or border, never to assert. */
    V3 pts_i[4096], pts_b[4096];
    int n_int = 0, n_bnd = 0;
    for (int gy = 0; gy < 400 && (n_int < WANT || n_bnd < WANT); ++gy)
        for (int gx = 0; gx < 400 && (n_int < WANT || n_bnd < WANT); ++gx) {
            float px = -1.6f + 3.2f * (float)gx / 399.0f;
            float py = -1.6f + 3.2f * (float)gy / 399.0f;
            V3 p = v3(px, py, -4.0f), nr = v3(0.0f, 1.0f, 0.0f);
            float z0 = 4.0f;
            float texel_world = 2.0f * z0 * f.shadow.tan / (float)S;
            V3 q = vadd(p, vmul(nr, texel_world * SHADOW_NORMAL_OFFSET));
            float x = 4.0f * q.x;
            float y = 4.0f * q.y;
            float su = (x / z0 * 0.5f + 0.5f) * (float)S;
            float sv = (0.5f - y / z0 * 0.5f) * (float)S;
            int ix0 = (int)(su - 1.0f), ix2 = (int)(su + 1.0f);
            int iy0 = (int)(sv - 1.0f), iy2 = (int)(sv + 1.0f);
            int interior = ix0 >= 1 && ix2 <= S - 2 && iy0 >= 1 && iy2 <= S - 2;
            int border = ix0 < 0 || ix2 > S - 1 || iy0 < 0 || iy2 > S - 1;
            if (interior && n_int < WANT) pts_i[n_int++] = p;
            else if (border && n_bnd < WANT) pts_b[n_bnd++] = p;
        }

    CHECK(n_int == WANT && n_bnd == WANT, "shadow vec: the probe found %d interior and %d border points (want %d each)",
          n_int, n_bnd, WANT);

    g_shade_count = 1;
    g_shade_ops[SHADE_OP_SHADOW_VEC] = 0;
    int bad_i = 0, partial_i = 0;
    for (int i = 0; i < n_int; ++i) {
        float got = shadow_at_n(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f));
        float ref = ref_lookup(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f));
        if (got != ref) bad_i++;
        if (got < 0.999f) partial_i++;
    }
    unsigned long vec_i = g_shade_ops[SHADE_OP_SHADOW_VEC];
    g_shade_ops[SHADE_OP_SHADOW_VEC] = 0;
    g_shade_count = 0;

    CHECK(bad_i == 0, "shadow vec: %d interior pixels are bit-identical to the nine-tap body -> %d differ (want 0)",
          n_int, bad_i);
    CHECK(partial_i > n_int / 2,
          "shadow vec: the compared pixels are a real mix of lit and tap-levels -> %d of %d partial (want more than half)",
          partial_i, n_int);
    CHECK(vec_i == (unsigned long)n_int, "shadow vec: %d interior pixels take the contiguous-load path -> %lu (want %d)",
          n_int, vec_i, n_int);

    g_shade_count = 1;
    g_shade_ops[SHADE_OP_SHADOW_VEC] = 0;
    int bad_b = 0;
    for (int i = 0; i < n_bnd; ++i) {
        float got = shadow_at_n(&f, pts_b[i], v3(0.0f, 1.0f, 0.0f));
        float ref = ref_lookup(&f, pts_b[i], v3(0.0f, 1.0f, 0.0f));
        if (got != ref) bad_b++;
    }
    unsigned long vec_b = g_shade_ops[SHADE_OP_SHADOW_VEC];
    g_shade_count = 0;

    CHECK(bad_b == 0, "shadow vec: %d border/off-map pixels match the nine-tap body -> %d differ (want 0)", n_bnd, bad_b);
    CHECK(vec_b == 0, "shadow vec: %d border pixels do not take the contiguous-load path -> %lu (want 0)", n_bnd, vec_b);

    /* A penumbra that clamps to one texel: radius scales only the tap spacing, so with spacing_used == 1.0f the
       result must be exactly the radius-0 result (bias*1.0f is bit-exactly bias). */
    f.shadow_radius = 1e-6f;
    int bad_r = 0, vec_r = 0;
    g_shade_count = 1;
    g_shade_ops[SHADE_OP_SHADOW_VEC] = 0;
    for (int i = 0; i < n_int; ++i) {
        float got = shadow_at_n(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f));
        if (got != ref_lookup(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f))) bad_r++;
    }
    vec_r = (int)g_shade_ops[SHADE_OP_SHADOW_VEC];
    g_shade_count = 0;
    f.shadow_radius = 0.0f;
    CHECK(bad_r == 0, "shadow vec: a penumbra clamped to one texel reproduces the radius-0 value -> %d of %d differ",
          bad_r, n_int);
    CHECK(vec_r == n_int, "shadow vec: the clamped penumbra still takes the contiguous-load path -> %d of %d", vec_r, n_int);

    /* A widened filter (spacing 1.5) is the generic loop: it must not claim the vector path, and it must move the
       value — otherwise the last two checks would pass on a build that ignored the radius entirely. */
    int moved = 0, vec_w = 0;
    g_shade_count = 1;
    g_shade_ops[SHADE_OP_SHADOW_VEC] = 0;
    for (int i = 0; i < n_int; ++i) {
        float w1 = shadow_at_n_taps(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f), 9, 1.5f);
        float w0 = shadow_at_n_taps(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f), 9, 1.0f);
        if (w1 != w0) moved++;
    }
    /* the 1.0 call above is the one that takes the fast path, so the pitch check is counted separately */
    g_shade_ops[SHADE_OP_SHADOW_VEC] = 0;
    for (int i = 0; i < n_int; ++i)
        (void)shadow_at_n_taps(&f, pts_i[i], v3(0.0f, 1.0f, 0.0f), 9, 1.5f);
    vec_w = (int)g_shade_ops[SHADE_OP_SHADOW_VEC];
    g_shade_count = 0;
    CHECK(moved > n_int / 2, "shadow vec: a 1.5-texel tap pitch moves the lookup -> %d of %d pixels", moved, n_int);
    CHECK(vec_w == 0, "shadow vec: a widened tap pitch does not take the contiguous-load path -> %d of %d", vec_w, n_int);

    CHECK(shade_shadow_vec() == 1, "shadow vec: this build's 3x3 block uses the contiguous-load path -> %d (want 1)",
          shade_shadow_vec());

    free(smap);
}
