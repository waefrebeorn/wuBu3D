#define _POSIX_C_SOURCE 200809L
/* aoab — what the AO pass costs, and how it scales with the sample count.

   The pass is one hemisphere per pixel; the only knob that matters for cost is its sample count, and the fixed
   part (basis, hash, one cos/sin) amortises. Printing both ns/px and ns/sample is the point: the second number
   is what a different sample count multiplies, and the first is what a frame pays.

   The frame is the analytic corner from wu_tests_ao_30.c — floor plus wall, ray-cast, no rasteriser — so the
   cost measured is the pass and not the renderer. 720x540 = 388,800 px, min of three CPU-time runs.
*/
#include "wu_f16.h"
#include "wu_ao.h"
#include <stdio.h>
#include <time.h>

#define AOFAR 1e29f
#define AO_CH 3 /* RGB/XYZ stride in the probe frame writes */
#define AO_ZLO -5.0f /* test-room z bounds, shared by floor and wall hit tests */
#define AO_ZHI 12.0f

static void build_corner(Frame *f, Cam *cam, float wall_x)
{
    int w = f->w, h = f->h;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int i = y * w + x;
            float sx = (float)x + 0.5f, sy = (float)y + 0.5f;
            V3 d = vadd(vadd(vmul(cam->right, (sx - cam->cx) / cam->f),
                             vmul(cam->up, (cam->cy - sy) / cam->f)), cam->fwd);
            d = vnorm(d);
            float best = AOFAR;
            V3 p = v3(0, 0, 0), n = v3(0, 1, 0);
            int hit = 0;
            if (d.y < -1e-6f) {
                float t = -cam->eye.y / d.y;
                V3 q = vadd(cam->eye, vmul(d, t));
                if (q.x > -9.0f && q.x < 9.0f && q.z > AO_ZLO && q.z < AO_ZHI) { best = t; p = q; n = v3(0, 1, 0); hit = 1; }
            }
            float dx = wall_x - cam->eye.x;
            if (fabsf(d.x) > 1e-6f && dx / d.x > 0.0f) {
                float t = dx / d.x;
                V3 q = vadd(cam->eye, vmul(d, t));
                if (t < best && q.y > 0.0f && q.y < 9.0f && q.z > AO_ZLO && q.z < AO_ZHI) { best = t; p = q; n = v3(-1, 0, 0); hit = 1; }
            }
            f->rgb[i * AO_CH] = f->rgb[i * AO_CH + 1] = f->rgb[i * AO_CH + 2] = 200;
            if (hit) {
                f->zb[i] = vdot(vsub(p, cam->eye), cam->fwd);
                f->gwp[i * AO_CH] = p.x; f->gwp[i * AO_CH + 1] = p.y; f->gwp[i * AO_CH + 2] = p.z;
                f->gnrm[i * AO_CH] = wu_f16_encode(n.x); f->gnrm[i * AO_CH + 1] = wu_f16_encode(n.y); f->gnrm[i * AO_CH + 2] = wu_f16_encode(n.z);
            } else {
                f->zb[i] = 1e30f;
                f->gwp[i * AO_CH] = f->gwp[i * AO_CH + 1] = f->gwp[i * AO_CH + 2] = 0.0f;
                f->gnrm[i * AO_CH] = 0; f->gnrm[i * AO_CH + 1] = 0; f->gnrm[i * AO_CH + 2] = 0x3C00;
            }
        }
}

int main(void)
{
    int w = 720, h = 540;
    Frame f;
    if (!frame_alloc(&f, w, h, 1)) { printf("alloc failed\n"); return 1; }
    Cam cam = cam_make(v3(-1.2f, 1.4f, -0.6f), v3(0.0f, 0.55f, 2.6f), 55.0f, w, h);
    build_corner(&f, &cam, 0.0f);
    for (int ns = 8; ns <= 64; ns *= 2) {
        AoParams p = {0.6f, 1.0f, ns};
        AoStats st;
        double best = 1e9;
        for (int k = 0; k < 3; ++k) {
            struct timespec a, b;
            clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &a);
            ao_pass(&f, &cam, &p, &st);
            clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &b);
            double ms = (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6;
            if (ms < best) best = ms;
        }
        printf("samples %2d  %7.1f ms  %6.1f ns/px  %5.2f ns/sample  mean occlusion %.3f  (%ld px)\n",
               ns, best, best * 1e6 / (double)st.pixels, best * 1e6 / (double)st.pixels / (double)ns,
               st.occ_sum / (double)st.pixels, st.pixels);
    }
    frame_release(&f);
    return 0;
}
