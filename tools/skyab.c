#define _POSIX_C_SOURCE 200809L
/* skyab — what the sky body costs per background pixel.

   The pass is one ray, one pow, one acos and one halo per pixel, and the interesting question is which of those
   dominates: a gradient-only sky is a fraction of a full one, and if the disc's acos is most of the cost then a
   production sky with a small disc is paying for it on every pixel. So the same frame is filled three ways:

     grad  — sun at the nadir, no halo: the elevation gradient and the ray, nothing else
     disc  — the sun in frame, no halo: adds the angular test (acos) and the rim ramp
     full  — sky_default(): gradient + disc + halo (a pow per pixel on the sun's cosine)

   540x960 = 518,400 px, the demo's size, all background. min of five CPU-time runs — CPU time, not wall, because
   this box has one effective core and a wall clock measurement of a 4-thread machine reports contention.
*/
#include "wu_sky.h"
#define SKYAB_VARIANTS 3 /* grad, disc, full — name[] and v[] must agree */
#include <stdio.h>
#include <time.h>

static double fill_ms(Frame *f, const Cam *cam, const Sky *s, SkyStats *st)
{
    double best = 1e9;
    for (int k = 0; k < 5; ++k) {
        struct timespec a, b;
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &a);
        sky_apply(f, cam, s, st);
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &b);
        double ms = (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6;
        if (ms < best) best = ms;
    }
    return best;
}

int main(void)
{
    int w = 540, h = 960;
    Frame f;
    if (!frame_alloc(&f, w, h, 1)) { printf("alloc failed\n"); return 1; }
    Cam cam = cam_make(v3(0.15f, 1.30f, 2.65f), v3(0.0f, 0.95f, -2.4f), 46.0f, w, h);
    for (int i = 0; i < w * h; ++i) f.zb[i] = 1e30f;      /* every pixel background: the pass at its most expensive */

    Sky s;
    sky_default(&s);
    Sky grad = s;
    grad.sun = v3(0, -1, 0); grad.glow = 0.0f;
    Sky disc = s;
    disc.glow = 0.0f;

    const char *name[SKYAB_VARIANTS] = { "grad", "disc", "full" };
    const Sky *v[SKYAB_VARIANTS] = { &grad, &disc, &s };
    for (int i = 0; i < SKYAB_VARIANTS; ++i) {
        SkyStats st;
        double ms = fill_ms(&f, &cam, v[i], &st);
        printf("%-5s %7.1f ms  %6.1f ns/px  %ld px, %ld disc, mean level %.1f\n",
               name[i], ms, ms * 1e6 / (double)(w * h), st.pixels, st.disc,
               st.pixels ? st.lum_sum / (double)st.pixels : 0.0);
    }
    frame_release(&f);
    return 0;
}
