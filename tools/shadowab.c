/* shadowab — what the shadow sampler costs a pixel, measured in one process.

Item 13's premise was "shadow_at_n() is an external call per pixel, taken whether or not the frame has a shadow
map". The disassembly says the call is to shadow_at_taps (shadow_at_n and its normal offset are inlined into
shade_pixel), but the substance holds: a pixel in a frame with no shadow map still runs the normal-offset
prologue — a matrix row, a compare, a DIVIDE by the map size — and then calls the sampler, which returns 1.0f
on its first test. Item 12's lesson applies: measure the call before claiming what it costs.

Seven variants, interleaved in one process, min of N of PROCESS CPU time (the box is throttled to a fraction of
a core; wall-clock min samples the throttle window — see tools/shadeab.c):

  0 noshearly  the item-13 form: smap ? shadow_at_n(...) : 1.0f, on a frame with no map   (load + test)
  1 noshchain  shadow_at_n(...) on the same no-map frame                                (the pre-item-13 path)
  2 mappcf9    the sampler on a real 256x256 map, 3x3 PCF                               (what a shadowed pixel pays)
  3 mappcf1    the same map, single tap                                                 (PCF's 9-1 price)
  4 mappcss    the same map with shadow_radius > 0 (blocker search + widened taps)       (the film's soft light)
  5 bodynosh   engine shade_pixel, 0 lights, no fog, NO map                             (the shader's body)
  6 bodymap    engine shade_pixel, 0 lights, no fog, map present                        (the body + a lookup)

noshchain - noshearly is the cost the early-out removes from every pixel of a frame that casts no shadows.
bodymap - bodynosh is what a real lookup adds inside the shipped shader, which the early-out cannot touch.

Usage: shadowab [--n=518400] [--reps=15]
*/
#define _POSIX_C_SOURCE 199309L

/* Bench constants (values unchanged): the shadow-space near epsilon every candidate
   guards on, and the "not fully lit" threshold the counters test. */
#define SHAB_ZNEAR 0.05f
#define SHAB_LIT_T 0.999f
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

#include "../src/wu_shade.h"
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

typedef struct { V3 wp, nr; float z; } Px;
enum { V_NOSHEARLY, V_NOSHCHAIN, V_MAPPCF9, V_MAPPCF1, V_MAPPCSS, V_BODYNOSH, V_BODYMAP,
       V_TAPS9, V_RECT9, V_SIMD9, V_NOBND9, V_PROL9, V_PROLSIMD, V_N };
static const char *NAME[V_N] = { "noshearly", "noshchain", "mappcf9", "mappcf1", "mappcss",
                                 "bodynosh", "bodymap", "taps9", "rect9", "simd9", "nobnd9", "prol9", "prolsimd" };

/* The budget decomposition for item 14. `Sh` is what the sampler needs once the normal-offset
   prologue has run: texel-space coordinates, receiver depth, bias. Computing it outside the timed loop
   prices the prologue (two light-space rows, two divides, the offset) apart from the nine taps, which is
   the split the item asserts without measuring. */
typedef struct { float su, sv, z, bias; int ssize; } Sh;

static void prep_shadow(const Frame *f, V3 p, V3 n, Sh *s)
{
    const float *m = f->shadow.mat;
    float z0 = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
    if (z0 > SHAB_ZNEAR) {
        float texel_world = 2.0f * z0 * f->shadow.tan / (float)f->shadow.ssize;
        p = vadd(p, vmul(n, texel_world * SHADOW_NORMAL_OFFSET));
    }
    float x = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    float y = m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7];
    float z = m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11];
    s->z = z; s->bias = f->shadow.bias; s->ssize = f->shadow.ssize;
    if (z <= SHAB_ZNEAR) { s->su = 0.0f; s->sv = 0.0f; return; }   /* caller answers 1.0f */
    s->su = (x / (z * f->shadow.tan) * 0.5f + 0.5f) * (float)f->shadow.ssize;
    s->sv = (0.5f - y / (z * f->shadow.tan) * 0.5f) * (float)f->shadow.ssize;
}

/* the shipped nine-tap loop, verbatim in shape, fed precomputed coordinates */
static inline float taps9(const Frame *f, const Sh *s)
{
    if (s->z <= SHAB_ZNEAR || s->ssize <= 0) return 1.0f;
    int S = s->ssize, lit = 0, n = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            int ix = (int)(s->su + (float)dx), iy = (int)(s->sv + (float)dy);
            n++;
            if (ix < 0 || iy < 0 || ix >= S || iy >= S) { lit++; continue; }
            if (f->shadow.smap[iy * S + ix] + s->bias > s->z) lit++;
        }
    return (float)lit / (float)n;
}

/* candidate 1: the 3x3 block is a contiguous rectangle, so clip it once and count the off-map taps as
   lit at the end instead of branching nine times. Same additions, same comparisons, same booleans. */
static inline float rect9(const Frame *f, const Sh *s)
{
    if (s->z <= SHAB_ZNEAR || s->ssize <= 0) return 1.0f;
    int S = s->ssize;
    int cx = (int)s->su, cy = (int)s->sv;
    int x0 = cx - 1, x1 = cx + 1, y0 = cy - 1, y1 = cy + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > S - 1) x1 = S - 1;
    if (y1 > S - 1) y1 = S - 1;
    int inb = (x1 >= x0 && y1 >= y0) ? (x1 - x0 + 1) * (y1 - y0 + 1) : 0;
    int lit = 9 - inb;
    for (int iy = y0; iy <= y1; ++iy)
        for (int ix = x0; ix <= x1; ++ix)
            if (f->shadow.smap[iy * S + ix] + s->bias > s->z) lit++;
    return (float)lit / 9.0f;
}

/* candidate 2: the three taps of a row are contiguous, so one 16-byte load covers each row's used lanes.
   Same add, same ordered compare, a sum of booleans — bit-identical, not approximate. */
static inline float simd9(const Frame *f, const Sh *s)
{
    if (s->z <= SHAB_ZNEAR || s->ssize <= 0) return 1.0f;
    int S = s->ssize;
    int cx = (int)s->su, cy = (int)s->sv;
    if (cx < 1 || cx > S - 3 || cy < 1 || cy > S - 2) return rect9(f, s);
#if defined(__SSE__)
    __m128 zz = _mm_set1_ps(s->z), bb = _mm_set1_ps(s->bias);
    int lit = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        const float *row = f->shadow.smap + (cy + dy) * S + cx - 1;
        __m128 d = _mm_loadu_ps(row);
        __m128 m = _mm_cmpgt_ps(_mm_add_ps(d, bb), zz);
        lit += __builtin_popcount((unsigned)_mm_movemask_ps(m) & 7u);
    }
    return (float)lit / 9.0f;
#else
    return rect9(f, s);
#endif
}

/* upper bound only: no bounds test at all (wrong at the edges, so its sum is compared separately) */
static inline float nobnd9(const Frame *f, const Sh *s)
{
    int S = s->ssize;
    int cx = (int)s->su, cy = (int)s->sv;
    int lit = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (f->shadow.smap[(cy + dy) * S + cx + dx] + s->bias > s->z) lit++;
    return (float)lit / 9.0f;
}

int main(int argc, char **argv)
{
    int n = 540 * 960, reps = 15;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--n=", 4)) n = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--reps=", 7)) reps = atoi(argv[i] + 7);
    }
    if (n < 1) n = 1;

    Frame base;
    if (!frame_alloc(&base, 16, 16, 1)) return 1;
    Frame nomap, withmap;
    for (int l = 0; l < 8; ++l) base.lint[l] = 0.0f;    /* every light off: the variants below are the shadow term */
    base.fogd = 0.0f;
    nomap = base; withmap = base;

    /* A 256x256 light-space map: z grows away from the light, so a tap is "in shadow" where the stored depth is
       nearer than the receiver. The matrix is a diagonal frustum (x, y scaled 4x, z negated so a point in front
       of the camera has positive light depth) — a synthetic frustum, but the arithmetic the sampler runs is the
       shipped arithmetic, which is what this tool claims to measure. */
    const int S = 256;
    float *smap = (float *)malloc((size_t)S * S * sizeof(float));
    if (!smap) return 1;
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x)
            smap[y * S + x] = 1.0f + 5.0f * ((float)((x * 7 + y * 13) % S) / (float)S) + 0.05f * (float)((x * y) % 3);
    memset(withmap.shadow.mat, 0, sizeof withmap.shadow.mat);
    withmap.shadow.mat[0] = 4.0f; withmap.shadow.mat[5] = 4.0f; withmap.shadow.mat[10] = -1.0f;
    withmap.shadow.smap = smap; withmap.shadow.ssize = S;
    withmap.shadow.tan = 1.0f; withmap.shadow.bias = 0.01f;
    withmap.shadow.pcf = 9; withmap.shadow.pcf_texels = 1.0f;
    withmap.shadow_radius = 0.0f;

    Cam cam = cam_make(v3(0.2f, 2.4f, 4.0f), v3(0.0f, 0.9f, -4.0f), 44.0f, 540, 960);

    Px *px = (Px *)malloc((size_t)n * sizeof(Px));
    if (!px) return 1;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)n;
        px[i].wp = v3(0.2f * t, 0.4f + 0.6f * t, -1.0f - 6.0f * t);
        V3 nr = v3(0.3f, 1.0f, 0.2f * t);
        px[i].nr = vmul(nr, 1.0f / sqrtf(dot3(nr, nr) + 1e-9f));
        px[i].z = 4.0f + 8.0f * t;
    }

    Sh *sh = (Sh *)malloc((size_t)n * sizeof(Sh));
    if (!sh) return 1;
    for (int i = 0; i < n; ++i) prep_shadow(&withmap, px[i].wp, px[i].nr, &sh[i]);

    double best[V_N], sink[V_N];
    for (int v = 0; v < V_N; ++v) { best[v] = 1e18; sink[v] = 0.0; }
    long shadowed9 = 0, shadowed1 = 0, shadowedcss = 0;   /* prove the map variants actually read the map */

    g_shade_count = 0;
    for (int r = 0; r < reps; ++r) {
        for (int v = 0; v < V_N; ++v) {
            float acc = 0.0f;
            double a = now_ms();
            for (int i = 0; i < n; ++i) {
                V3 wp = px[i].wp, nr = px[i].nr;
                float st = 0.0f;
                switch (v) {
                case V_NOSHEARLY:
                    /* exactly what the shipped shader now does when the frame has no map */
                    st = nomap.shadow.smap ? shadow_at_n(&nomap, wp, nr) : 1.0f;
                    break;
                case V_NOSHCHAIN:
                    st = shadow_at_n(&nomap, wp, nr);
                    break;
                case V_MAPPCF9:
                    st = shadow_at_n(&withmap, wp, nr);
                    if (st < SHAB_LIT_T) shadowed9++;
                    break;
                case V_MAPPCF1:
                    withmap.shadow.pcf = 1;
                    st = shadow_at_n(&withmap, wp, nr);
                    withmap.shadow.pcf = 9;
                    if (st < SHAB_LIT_T) shadowed1++;
                    break;
                case V_MAPPCSS:
                    withmap.shadow_radius = 0.25f;
                    st = shadow_at_n(&withmap, wp, nr);
                    withmap.shadow_radius = 0.0f;
                    if (st < SHAB_LIT_T) shadowedcss++;
                    break;
                case V_PROL9: {
                    Sh t; prep_shadow(&withmap, wp, nr, &t); st = taps9(&withmap, &t); break;
                }
                case V_PROLSIMD: {
                    Sh t; prep_shadow(&withmap, wp, nr, &t); st = simd9(&withmap, &t); break;
                }
                case V_TAPS9: st = taps9(&withmap, &sh[i]); break;
                case V_RECT9: st = rect9(&withmap, &sh[i]); break;
                case V_SIMD9: st = simd9(&withmap, &sh[i]); break;
                case V_NOBND9: st = nobnd9(&withmap, &sh[i]); break;
                case V_BODYNOSH: {
                    uint8_t col[3] = { 190, 150, 110 };
                    float o[3];
                    shade_pixel(&nomap, &cam, wp, nr, col, px[i].z, o);
                    st = o[0] + o[1] + o[2];
                    break;
                }
                default: {
                    uint8_t col[3] = { 190, 150, 110 };
                    float o[3];
                    shade_pixel(&withmap, &cam, wp, nr, col, px[i].z, o);
                    st = o[0] + o[1] + o[2];
                    break;
                }
                }
                acc += st;
            }
            double b = now_ms();
            sink[v] += (double)acc;
            if (b - a < best[v]) best[v] = b - a;
        }
    }
    double tot = 0.0;
    for (int v = 0; v < V_N; ++v) tot += sink[v];

    printf("shadowab: %d px, min of %d CPU ms, %d variants interleaved in one process\n", n, reps, V_N);
    printf("shadowab: %-9s %9s %8s\n", "variant", "ms", "ns/px");
    for (int v = 0; v < V_N; ++v)
        printf("shadowab: %-9s %9.2f %8.2f\n", NAME[v], best[v], best[v] * 1e6 / (double)n);
    printf("shadowab: early-out saves %+.2f ns/px on a frame with no shadow map (noshchain - noshearly)\n",
           (best[V_NOSHCHAIN] - best[V_NOSHEARLY]) * 1e6 / (double)n);
    printf("shadowab: a real lookup inside the body costs %+.2f ns/px (bodymap - bodynosh)\n",
           (best[V_BODYMAP] - best[V_BODYNOSH]) * 1e6 / (double)n);
    {   /* which path does the SHIPPED call take in this tool, and what does it return? */
        unsigned long before[SHADE_OP_N];
        memcpy(before, g_shade_ops, sizeof before);
        g_shade_count = 1;
        double acc = 0.0;
        for (int i = 0; i < n; ++i)
            acc += shadow_at_n(&withmap, px[i].wp, px[i].nr);
        g_shade_count = 0;
        double oracle = 0.0;
        for (int i = 0; i < n; ++i) oracle += taps9(&withmap, &sh[i]);
        /* the prologue has to be priced against the tap step the SHIPPED build actually runs, or the
           "prologue" number silently carries the difference between the two tap loops */
        int shipped_vec = g_shade_ops[SHADE_OP_SHADOW_VEC] > before[SHADE_OP_SHADOW_VEC];
        printf("shadowab: prologue + out-of-line call %+.2f ns/px (mappcf9 - %s)\n",
               (best[V_MAPPCF9] - best[shipped_vec ? V_SIMD9 : V_TAPS9]) * 1e6 / (double)n,
               shipped_vec ? "simd9" : "taps9");
        printf("shadowab: shipped mappcf9 path: entries %lu, vec-path pixels %lu of %d, one-pass sum %.1f"
               " (nine-tap oracle %.1f, %s)\n",
               g_shade_ops[SHADE_OP_SHADOW] - before[SHADE_OP_SHADOW],
               g_shade_ops[SHADE_OP_SHADOW_VEC] - before[SHADE_OP_SHADOW_VEC], n, acc, oracle,
               acc == oracle ? "identical" : "DIFFERS");
    }
    for (int v = V_TAPS9; v < V_N; ++v)
        printf("shadowab: %-8s %s mappcf9 image, %+.2f ns/px vs the shipped call\n", NAME[v],
               sink[v] == sink[V_MAPPCF9] ? "same" : "DIFFERS from",
               (best[v] - best[V_MAPPCF9]) * 1e6 / (double)n);
    printf("shadowab: map variants read the map: 9tap %ld/%d shadowed, 1tap %ld, pcss %ld (sink %.1f)\n",
           shadowed9, n, shadowed1, shadowedcss, tot);
    free(sh);
    free(smap);
    frame_release(&base);
    return 0;
}
