/* shadeab — where the per-pixel shader cost actually sits, measured round-robin in one process.

`shadebench` answered "is it the shader or the G-buffer" and got 174 ns/px for `shade_pixel` alone. Then the same
build of the same tool reported a 149 ns/px floor with every light off — and re-running it today produced 24 ns/px
with no lights and 181 / 312 ns/px on two consecutive runs with the film's rig. A number that moves 13x between runs
of one binary is measuring the box's neighbours, not the code. That 149 ns floor was contention, and item 11's
premise had to be re-measured before anything was "optimised" against it.

So this tool does what `tilebench --decompose` does for fog, for the shader's parts: every variant runs
**interleaved inside one process**, min of N. Interleaving is the point — if the box slows down halfway through the
run, all variants slow down together and the ratios survive; running variant A to completion and then variant B cannot
tell a 5 % difference from a neighbour's compile.

  variant   what it measures                                      isolate one thing
  0 floor   sum of wp                                             loop + argument passing
  1 dot     two dot products, no sqrt                             the arithmetic under the rim
  2 sqrt    dot + sqrtf(vv)                                       the light loop's distance
  3 div     dot + sqrtf + 1.0f/sqrtf + |dot(nrm,ev)|              the old rim, exactly
  4 rsqrt   dot + rsqrtss + one Newton + the new rim              the replacement for 3
  5 shade0  engine shade_pixel, 0 lights, no fog                  the shader's unavoidable body
  6 shadeold the FROZEN pre-item-11 module, 2 lights, no fog     the thing that has to be beaten
  7 shade2  engine shade_pixel, 2 lights, no fog                  the shader as it now ships
  8 shade2f engine shade_pixel, 2 lights + fog                    the film's rig as rendered
  9 shade2c the same with g_shade_count = 1                       what the op counters cost
 10 shade2g the fogged variant with g_shade_count = 1              what the fog gate's counters cost
 11 shadeofog the FROZEN shader with the same fog, same pixels      the fog term's before/after in one process

Variants 6 and 7 are the gate: same pixels, same frame, one process, alternating, and a hash of the quantised output
from each so "identical image" is a printed fact rather than a promise.

Usage: shadeab [--n=518400] [--reps=9]
*/
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>

/* Bench frame dims (values unchanged): the default pixel count and the camera agree. */
#define SHAB2_W 540
#define SHAB2_H 960
#define SHAB_CH 3 /* RGB stride in the reference-image buffer */
#define SHAB_EPS_SQ 1e-9f /* squared-length rsqrt guards */
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../src/wu_shade.h"
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"

#if defined(__SSE__)
#include <xmmintrin.h>
#endif

/* PROCESS CPU TIME, not wall time. Measured on this box: a busy loop takes 3.65 s of CPU to 18.2 s of wall —
   cpu/wall = 0.20, because the container is throttled to a fifth of a core. A wall-clock min-of-N therefore samples
   the throttle window, and the same workload measured 87 ms and 154 ms (exactly 2x, one lost quota period) in
   alternating variants of one interleaved run. CPU time counts only cycles this process was given, so a variant
   that is descheduled is not billed for it. */
static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* the candidate primitive, standalone, so its cost can be read without the engine around it */
static inline float rsqrt1(float x)
{
#if defined(__SSE__)
    float r = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));
    return r * (1.5f - 0.5f * x * r * r);
#else
    return 1.0f / sqrtf(x);
#endif
}

static inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static uint8_t q8(float v) { int i = (int)(v + 0.5f); return (uint8_t)(i < 0 ? 0 : (i > 255 ? 255 : i)); }

/* The pre-item-11 shader, linked from its own frozen module (tools/shade_old.c, built by `make shadeab`).
   External linkage on purpose: both modules must pay the same call. */
extern void shade_pixel_old(Frame *f, Cam *cam, V3 wp, V3 nrm, const uint8_t col[3], float z, float o[3]);

typedef struct { V3 wp, nr; float z; } Px;

static const char *NAME[12] = { "floor", "dot", "sqrt", "div", "rsqrt",
                                "shade0", "shadeold", "shade2", "shade2fog", "shade2c", "shade2fogc",
                                "shadeofog" };
enum { V_FLOOR, V_DOT, V_SQRT, V_DIV, V_RSQRT, V_SHADE0, V_REF, V_SHADE2, V_SHADE2FOG, V_SHADE2C,
       V_SHADE2FOGC, V_REFFOG, V_N };

int main(int argc, char **argv)
{
    int n = SHAB2_W * SHAB2_H, reps = 9;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--n=", 4)) n = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--reps=", 7)) reps = atoi(argv[i] + 7);
    }
    if (n < 1) n = 1;

    Frame fog_on, fog_off, dark;
    if (!frame_alloc(&fog_on, 16, 16, 1)) return 1;
    fog_off = fog_on; dark = fog_on;

    fog_on.fogd = 0.02f; fog_on.fogh = 0.08f; fog_on.fogc = v3(0.42f, 0.48f, 0.58f);
    fog_off.fogd = 0.0f;
    dark.fogd = 0.0f;
    for (int l = 0; l < 8; ++l) dark.lint[l] = 0.0f;      /* zero lights: the light loop skips every iteration */

    /* the film's rig, identical to shadebench so the two tools are talking about the same shader */
    fog_on.lights[0] = v3(-4.0f, 9.0f, -1.0f); fog_on.lint[0] = 45.0f; fog_on.lcol[0] = v3(1.0f, 0.96f, 0.90f);
    fog_on.lights[1] = v3(6.0f, 4.0f, -4.0f);  fog_on.lint[1] = 15.0f; fog_on.lcol[1] = v3(0.62f, 0.70f, 1.0f);
    fog_off.lights[0] = fog_on.lights[0]; fog_off.lint[0] = fog_on.lint[0]; fog_off.lcol[0] = fog_on.lcol[0];
    fog_off.lights[1] = fog_on.lights[1]; fog_off.lint[1] = fog_on.lint[1]; fog_off.lcol[1] = fog_on.lcol[1];

    Cam cam = cam_make(v3(0.2f, 2.4f, 4.0f), v3(0.0f, 0.9f, -4.0f), 44.0f, SHAB2_W, SHAB2_H);
    uint8_t col[3] = { 190, 150, 110 };

    Px *px = (Px *)malloc((size_t)n * sizeof(Px));
    uint8_t *ref = (uint8_t *)malloc((size_t)n * SHAB_CH);   /* the shipped fogged image, quantised, for the diff count */
    if (!px || !ref) return 1;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)n;
        px[i].wp = v3(0.2f * t, 0.4f + 0.6f * t, -1.0f - 6.0f * t);
        V3 nr = v3(0.3f, 1.0f, 0.2f * t);
        px[i].nr = vmul(nr, 1.0f / sqrtf(dot3(nr, nr) + SHAB_EPS_SQ));
        px[i].z = 4.0f + 8.0f * t;
    }

    double best[V_N], sink[V_N];
    unsigned long long hash[V_N];
    int qdiff[V_N];                  /* quantised channels that differ from the frozen shader */
    long ndiff = 0;                  /* channels where the frozen module's fogged image differs from the shipped one */
    for (int v = 0; v < V_N; ++v) { best[v] = 1e18; sink[v] = 0.0; hash[v] = 1469598103934665603ULL; qdiff[v] = 0; }

    g_shade_count = 0;
    for (int r = 0; r < reps; ++r) {
        for (int v = 0; v < V_N; ++v) {
            float acc = 0.0f;
            double a = now_ms();
            g_shade_count = (v == V_SHADE2C || v == V_SHADE2FOGC);
            /* the hash is a property of the IMAGE. It used to accumulate across every repetition, so one build
               printed a different "image hash" for --reps=15 and --reps=21 and the column could not be a gate.
               Reset here, so what it holds is the last pass's bytes, once. */
            hash[v] = 1469598103934665603ULL;
            if (v == V_REFFOG) ndiff = 0;   /* per pass, or the count reads 3x-reps and looks like drift */
            for (int i = 0; i < n; ++i) {
                V3 wp = px[i].wp, nr = px[i].nr;
                float o[3];
                switch (v) {
                case V_FLOOR:
                    acc += wp.x + wp.y + wp.z;
                    break;
                case V_DOT: {
                    V3 vd = vsub(cam.eye, wp);
                    acc += dot3(nr, vd) + dot3(vd, vd);
                    break;
                }
                case V_SQRT: {
                    V3 vd = vsub(cam.eye, wp);
                    float sv = sqrtf(dot3(vd, vd) + SHAB_EPS_SQ);
                    acc += sv + dot3(nr, vd);
                    break;
                }
                case V_DIV: {
                    V3 vd = vsub(cam.eye, wp);
                    V3 ev = vmul(vd, 1.0f / sqrtf(dot3(vd, vd) + SHAB_EPS_SQ));
                    float rim = 1.0f - fabsf(dot3(nr, ev));
                    acc += rim * rim * rim;
                    break;
                }
                case V_RSQRT: {
                    V3 vd = vsub(cam.eye, wp);
                    float ndv = dot3(nr, vd) * rsqrt1(dot3(vd, vd) + SHAB_EPS_SQ);
                    float rim = 1.0f - fabsf(ndv);
                    acc += rim * rim * rim;
                    break;
                }
                default: {
                    Frame *f = v == V_SHADE0 ? &dark
                              : (v == V_SHADE2FOG || v == V_SHADE2FOGC || v == V_REFFOG) ? &fog_on : &fog_off;
                    if (v == V_REF || v == V_REFFOG) shade_pixel_old(f, &cam, wp, nr, col, px[i].z, o);
                    else            shade_pixel(f, &cam, wp, nr, col, px[i].z, o);
                    acc += o[0] + o[1] + o[2];
                    break;
                }
                }
                if (v >= V_DIV) {          /* hash what the quantised pixel would carry, per variant */
                    hash[v] = (hash[v] ^ q8(o[0])) * 1099511628211ULL;
                    hash[v] = (hash[v] ^ q8(o[1])) * 1099511628211ULL;
                    hash[v] = (hash[v] ^ q8(o[2])) * 1099511628211ULL;
                }
                if (v == V_SHADE2FOG) { ref[i * SHAB_CH] = q8(o[0]); ref[i * SHAB_CH + 1] = q8(o[1]); ref[i * SHAB_CH + 2] = q8(o[2]); }
                if (v == V_REFFOG) {
                    ndiff += q8(o[0]) != ref[i * SHAB_CH];
                    ndiff += q8(o[1]) != ref[i * SHAB_CH + 1];
                    ndiff += q8(o[2]) != ref[i * SHAB_CH + 2];
                }
            }
            double b = now_ms();
            sink[v] += (double)acc;      /* without this the compiler deletes the pure variants outright */
            if (b - a < best[v]) best[v] = b - a;
        }
    }
    g_shade_count = 0;
    qdiff[V_SHADE2] = (hash[V_SHADE2] != hash[V_REF]);

    printf("shadeab: %d px, min of %d CPU ms (not wall), %d variants interleaved in one process\n", n, reps, V_N);
    printf("shadeab: %-9s %10s %9s %10s %18s\n", "variant", "ms", "ns/px", "vs floor", "output hash");
    for (int v = 0; v < V_N; ++v)
        printf("shadeab: %-9s %10.2f %9.1f %9.2fx %18llx\n", NAME[v], best[v],
               best[v] * 1e6 / (double)n, best[v] / best[V_FLOOR],
               v >= V_DIV ? hash[v] : 0ULL);
    double tot = 0.0;
    for (int v = 0; v < V_N; ++v) tot += sink[v];
    printf("shadeab: sink %.1f\n", tot);
    printf("shadeab: gate image: engine shader %s the frozen one (%llx vs %llx)\n",
           qdiff[V_SHADE2] ? "DIFFERS from" : "is identical to", hash[V_SHADE2], hash[V_REF]);
    printf("shadeab: gate speed: shade2 %+.1f ns/px vs shadeold (%.2fx), shade0 body %+.1f vs div\n",
           (best[V_SHADE2] - best[V_REF]) * 1e6 / (double)n, best[V_SHADE2] / best[V_REF],
           (best[V_SHADE0] - best[V_DIV]) * 1e6 / (double)n);
    printf("shadeab: fog: shade2fog - shade2 = %+.1f ns/px (item 12's term); the counters cost %+.1f of it\n",
           (best[V_SHADE2FOG] - best[V_SHADE2]) * 1e6 / (double)n,
           (best[V_SHADE2FOGC] - best[V_SHADE2FOG]) * 1e6 / (double)n);
    printf("shadeab: gate fog: the new fog path is %+.1f ns/px vs the frozen one, %s (%llx vs %llx)\n",
           (best[V_SHADE2FOG] - best[V_REFFOG]) * 1e6 / (double)n,
           hash[V_SHADE2FOG] == hash[V_REFFOG] ? "identical image" : "different image",
           hash[V_SHADE2FOG], hash[V_REFFOG]);
    printf("shadeab: gate fog: the frozen module's fogged image differs in %ld of %ld channels (its rim is pre-item-11)\n",
           ndiff, (long)n * SHAB_CH);
    printf("shadeab: rim: div costs %+.1f ns/px over sqrt, the rsqrt form %+.1f vs div; counters cost %+.1f\n",
           (best[V_DIV] - best[V_SQRT]) * 1e6 / (double)n,
           (best[V_RSQRT] - best[V_DIV]) * 1e6 / (double)n,
           (best[V_SHADE2C] - best[V_SHADE2]) * 1e6 / (double)n);
    frame_release(&fog_on);
    return 0;
}
