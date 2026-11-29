/* fogab — what the fog term costs, decomposed, all variants interleaved in one process.

Item 12 says fog is ~25 ns/px and blames "two out-of-line fast_exp_neg calls". Before changing anything, look at what
the compiler actually emitted: `objdump -dr build/wu_shade.o` shows shade_pixel has three calls, to shadow_at_taps,
**fmaxf** and **expf** — the expf is inside the inlined exp_lut_init() cold path, so fast_exp_neg is already inlined
into the shader and the "real call" premise is wrong. What is not inlined is `fmaxf(0.0f, wp.y)`, which is a libm PLT
call in the middle of a per-pixel path.

So this tool measures the pieces that are really there, one at a time, against the film's fog parameters:
   0 floor      sum of wy                                       loop + argument passing
   1 fmaxlib    fmaxf(0.0f, wy)                                 what shade_pixel emits today
   2 fmaxsel    wy > 0 ? wy : 0                                 the same value, branchless, no libm
   3 exppub     fast_exp_neg(x)                                 the public entry (ready check + core)
   4 expcore    exp_neg_core(x)                                 the core alone, table known ready
   5 fogtoday   the fog block exactly as shade_pixel runs it    baseline for the image hash
   6 fogsel     5 with the fmaxf call removed
   7 fogcore    6 with one ready check per pixel instead of two
   8 fognocheck 6 with no ready check at all (the shape a constant table would allow)

Every variant 5-8 must produce the same quantised pixel as 5; the hash column is the claim, not a promise.

Usage: fogab [--n=518400] [--reps=15]
*/
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../src/wu_shade.h"
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"

extern float g_exp_lut[257];
extern int g_exp_lut_ready;

/* PROCESS CPU time, not wall: this container is throttled to a fifth of a core (busy loop cpu/wall 0.20), so a wall
   min-of-N samples the throttle window. See tools/shadeab.c for the full argument. */
static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* the candidate: the same arithmetic as fast_exp_neg(), without the "is the table ready" load and branch */
static inline float exp_neg_core(float t)
{
    if (t <= 0.0f) return 1.0f;
    if (t >= 8.0f) return g_exp_lut[256];
    float f = t * 32.0f;
    int i = (int)f;
    float u = f - (float)i;
    return g_exp_lut[i] + (g_exp_lut[i + 1] - g_exp_lut[i]) * u;
}

static uint8_t q8(float v) { int i = (int)(v + 0.5f); return (uint8_t)(i < 0 ? 0 : (i > 255 ? 255 : i)); }

/* the three-channel mix, common to every fog variant so the lerps are not what differs */
static inline void mix(Frame *f, float t, float rgb[3])
{
    rgb[0] = rgb[0] * (1 - t) + 255.0f * f->fogc.x * t;
    rgb[1] = rgb[1] * (1 - t) + 255.0f * f->fogc.y * t;
    rgb[2] = rgb[2] * (1 - t) + 255.0f * f->fogc.z * t;
}

/* 5: exactly what src/wu_shade.c does today */
static void fog_today(Frame *f, float z, float wy, float rgb[3])
{
    float hz = fast_exp_neg(f->fogh * fmaxf(0.0f, wy));
    float t = clampf(1.0f - fast_exp_neg(f->fogd * z * hz), 0.0f, 1.0f);
    mix(f, t, rgb);
}

/* 6: the same, with the libm call replaced by the identical select */
static void fog_sel(Frame *f, float z, float wy, float rgb[3])
{
    float y = wy > 0.0f ? wy : 0.0f;
    float hz = fast_exp_neg(f->fogh * y);
    float t = clampf(1.0f - fast_exp_neg(f->fogd * z * hz), 0.0f, 1.0f);
    mix(f, t, rgb);
}

/* 7: one ready check for the pixel, then the core twice */
static void fog_core(Frame *f, float z, float wy, float rgb[3])
{
    if (!g_exp_lut_ready) exp_lut_init();
    float y = wy > 0.0f ? wy : 0.0f;
    float hz = exp_neg_core(f->fogh * y);
    float t = clampf(1.0f - exp_neg_core(f->fogd * z * hz), 0.0f, 1.0f);
    mix(f, t, rgb);
}

/* 8: no check — what a table with no runtime state would allow */
static void fog_nocheck(Frame *f, float z, float wy, float rgb[3])
{
    float y = wy > 0.0f ? wy : 0.0f;
    float hz = exp_neg_core(f->fogh * y);
    float t = clampf(1.0f - exp_neg_core(f->fogd * z * hz), 0.0f, 1.0f);
    mix(f, t, rgb);
}

typedef void (*FogFn)(Frame *, float, float, float *);

typedef struct { V3 wp; float z; } Px;

static const char *NAME[9] = { "floor", "fmaxlib", "fmaxsel", "exppub", "expcore",
                               "fogtoday", "fogsel", "fogcore", "fognocheck" };
enum { V_FLOOR, V_FMAXLIB, V_FMAXSEL, V_EXPPUB, V_EXPCORE, V_FOGTODAY, V_FOGSEL, V_FOGCORE, V_FOGNOCHECK, V_N };
static FogFn FOG[V_N];
int main(int argc, char **argv)
{
    int n = 540 * 960, reps = 15;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--n=", 4)) n = atoi(argv[i] + 4);
        if (!strncmp(argv[i], "--reps=", 7)) reps = atoi(argv[i] + 7);
    }
    if (n < 1) n = 1;

    FOG[V_FOGTODAY] = fog_today; FOG[V_FOGSEL] = fog_sel;
    FOG[V_FOGCORE] = fog_core;   FOG[V_FOGNOCHECK] = fog_nocheck;

    Frame f;
    if (!frame_alloc(&f, 16, 16, 1)) return 1;
    f.fogd = 0.02f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);
    exp_lut_init();

    Px *px = (Px *)malloc((size_t)n * sizeof(Px));
    if (!px) return 1;
    for (int i = 0; i < n; ++i) {
        float u = (float)i / (float)n;
        /* the same pixel stream shadeab uses: y in 0.4..1.0 and z in 4..12, which is the film's depth range */
        px[i].wp = v3(0.2f * u, 0.4f + 0.6f * u, -1.0f - 6.0f * u);
        px[i].z = 4.0f + 8.0f * u;
    }

    double best[V_N], sink[V_N];
    unsigned long long hash[V_N];
    for (int v = 0; v < V_N; ++v) { best[v] = 1e18; sink[v] = 0.0; hash[v] = 1469598103934665603ULL; }

    for (int r = 0; r < reps; ++r) {
        for (int v = 0; v < V_N; ++v) {
            float acc = 0.0f;
            double a = now_ms();
            for (int i = 0; i < n; ++i) {
                float rgb[3] = { 120.0f, 95.0f, 70.0f };
                float wy = px[i].wp.y, z = px[i].z;
                switch (v) {
                case V_FLOOR:   acc += wy; break;
                case V_FMAXLIB: acc += fmaxf(0.0f, wy); break;
                case V_FMAXSEL: acc += wy > 0.0f ? wy : 0.0f; break;
                case V_EXPPUB:  acc += fast_exp_neg(f.fogh * (wy > 0.0f ? wy : 0.0f)) + z; break;
                case V_EXPCORE: acc += exp_neg_core(f.fogh * (wy > 0.0f ? wy : 0.0f)) + z; break;
                default:
                    FOG[v](&f, z, wy, rgb);
                    acc += rgb[0] + rgb[1] + rgb[2];
                    hash[v] = (hash[v] ^ q8(rgb[0])) * 1099511628211ULL;
                    hash[v] = (hash[v] ^ q8(rgb[1])) * 1099511628211ULL;
                    hash[v] = (hash[v] ^ q8(rgb[2])) * 1099511628211ULL;
                    break;
                }
            }
            double b = now_ms();
            sink[v] += (double)acc;
            if (b - a < best[v]) best[v] = b - a;
        }
    }

    printf("fogab: %d px, min of %d CPU ms (not wall), %d variants interleaved in one process\n", n, reps, V_N);
    printf("fogab: %-11s %10s %9s %12s %18s\n", "variant", "ms", "ns/px", "vs today", "output hash");
    for (int v = 0; v < V_N; ++v)
        printf("fogab: %-11s %10.2f %9.1f %11.2fx %18llx%s\n", NAME[v], best[v],
               best[v] * 1e6 / (double)n,
               v >= V_FOGTODAY ? best[v] / best[V_FOGTODAY] : best[v] / best[V_FLOOR],
               v >= V_FOGTODAY ? hash[v] : 0ULL,
               (v >= V_FOGTODAY && hash[v] == hash[V_FOGTODAY]) ? "  same" : (v >= V_FOGTODAY ? "  DIFFERS" : ""));
    double tot = 0.0;
    for (int v = 0; v < V_N; ++v) tot += sink[v];
    printf("fogab: sink %.1f\n", tot);
    printf("fogab: libm fmaxf costs %+.1f ns/px over the select; a ready check costs %+.1f; the public call %+.1f\n",
           ((best[V_FMAXLIB] - best[V_FMAXSEL]) * 1e6 / (double)n),
           ((best[V_FOGCORE] - best[V_FOGNOCHECK]) * 1e6 / (double)n),
           ((best[V_EXPPUB] - best[V_EXPCORE]) * 1e6 / (double)n));
    printf("fogab: gate image: today %.1f ns/px, sel %+.1f, core %+.1f, nocheck %+.1f vs today\n",
           best[V_FOGTODAY] * 1e6 / (double)n,
           (best[V_FOGSEL] - best[V_FOGTODAY]) * 1e6 / (double)n,
           (best[V_FOGCORE] - best[V_FOGTODAY]) * 1e6 / (double)n,
           (best[V_FOGNOCHECK] - best[V_FOGTODAY]) * 1e6 / (double)n);
    frame_release(&f);
    return 0;
}
