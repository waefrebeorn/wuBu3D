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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
enum { V_NOSHEARLY, V_NOSHCHAIN, V_MAPPCF9, V_MAPPCF1, V_MAPPCSS, V_BODYNOSH, V_BODYMAP, V_N };
static const char *NAME[V_N] = { "noshearly", "noshchain", "mappcf9", "mappcf1", "mappcss",
                                 "bodynosh", "bodymap" };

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
                    if (st < 0.999f) shadowed9++;
                    break;
                case V_MAPPCF1:
                    withmap.shadow.pcf = 1;
                    st = shadow_at_n(&withmap, wp, nr);
                    withmap.shadow.pcf = 9;
                    if (st < 0.999f) shadowed1++;
                    break;
                case V_MAPPCSS:
                    withmap.shadow_radius = 0.25f;
                    st = shadow_at_n(&withmap, wp, nr);
                    withmap.shadow_radius = 0.0f;
                    if (st < 0.999f) shadowedcss++;
                    break;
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
    printf("shadowab: map variants read the map: 9tap %ld/%d shadowed, 1tap %ld, pcss %ld (sink %.1f)\n",
           shadowed9, n, shadowed1, shadowedcss, tot);
    free(smap);
    frame_release(&base);
    return 0;
}
