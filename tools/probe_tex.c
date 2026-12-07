/* probe_tex — print what tex_quad actually put on the row, instead of reasoning about it.

Two test failures (a seam at x = 0, and a 0.5 tint giving 40 where 100 was expected) could both be explained by
three different bugs, so this prints the row: albedo red across the quad at mid-height, once untinted and once at
0.5, plus the depth buffer's state. Numbers beat theories.

    gcc -O2 -std=c11 -Wall -Wextra -Isrc -o /tmp/probe_tex tools/probe_tex.c \
        src/wu_tex.c src/wu_frame.c src/wu_camera.c src/wu_math.c -lm
*/
#include <stdio.h>
#include <string.h>
#include "wu_tex.h"

int g_pass = 0, g_fail = 0;

/* Probe geometry (values unchanged): frame size and the sampled row. */
#define PTEX_W     160
#define PTEX_H     120
#define PTEX_ROW_Y 60   /* mid-height row the red channel is printed from */

static void row(Frame *f, const char *label)
{
    printf("%s (y=60, red channel, x=10..140 step 5):\n  ", label);
    for (int x = 10; x <= 140; x += 5) printf("%3d ", f->alb[(PTEX_ROW_Y * f->w + x) * 3]);
    printf("\n  zb at x=10,80,140: %.2f %.2f %.2f\n",
           (double)f->zb[PTEX_ROW_Y * f->w + 10], (double)f->zb[PTEX_ROW_Y * f->w + 80], (double)f->zb[PTEX_ROW_Y * f->w + 140]);
}

int main(void)
{
    static const uint8_t strip[4 * 3] = { 200, 0, 0, 200, 0, 0, 0, 0, 200, 0, 0, 200 };
    Tex tx = { strip, 4, 1 };
    Frame f;
    if (!frame_alloc(&f, PTEX_W, PTEX_H, 1)) { printf("frame_alloc failed\n"); return 1; }
    Cam cam = cam_make(v3(0, 0, 8), v3(0, 0, 0), 50.0f, PTEX_W, PTEX_H);
    /* far corners IN FRONT of the eye at z = 8: 3.5 .. 7.5 */
    V3 quad[4] = { v3(-2.0f, 1.2f, 3.5f), v3(2.5f, 1.2f, 7.5f),
                   v3(2.5f, -1.2f, 7.5f), v3(-2.0f, -1.2f, 3.5f) };
    float one[3] = { 1.0f, 1.0f, 1.0f };

    /* projection sanity: where do the four corners land? */
    for (int i = 0; i < 4; ++i) {
        float sx, sy, sz;
        V3 pv = cam_view(&cam, quad[i]);
        cam_project(&cam, pv, &sx, &sy, &sz);
        printf("corner %d view z %.2f -> screen (%.1f, %.1f)\n", i, (double)pv.z, (double)sx, (double)sy);
    }
    /* axis-aligned control: at constant z, perspective-correct and affine MUST agree, so the seam has to land on
       the screen midpoint (80 px). If it does, the mapper is sound and any error in the tilted case is the
       perspective term itself. */
    V3 sq[4] = { v3(-1, 1, 5), v3(1, 1, 5), v3(1, -1, 5), v3(-1, -1, 5) };
    frame_clear(&f, 0, 0, 0);
    int wsq = tex_quad(&f, &cam, &tx, sq, v3(0, 0, 1), one, 0);
    int sqseam = -1, sqstart = -1;
    for (int x = 0; x < PTEX_W; ++x) {
        int i = (PTEX_ROW_Y * PTEX_W + x) * 3;
        if (sqstart < 0) { if (f.alb[i] > 150) sqstart = x; }
        else if (f.alb[i] < 100) { sqseam = x; break; }
    }
    printf("square-on: written %d, card starts %d, seam %d (expect 80)\n", wsq, sqstart, sqseam);
    /* and the sampler's ramp, swept directly: red must cross 100 at u = 0.5 */
    {
        float u_cross = -1.0f;
        for (float uu = 0.30f; uu <= 0.70f; uu += 0.005f) {
            float o[3];
            tex_sample(&tx, uu, 0.5f, o);
            if (o[0] < 100.0f / 255.0f) { u_cross = uu; break; }
        }
        printf("sampler: red crosses 100 at u = %.3f (expect 0.500)\n", (double)u_cross);
    }

    frame_clear(&f, 0, 0, 0);
    printf("after clear: zb[0]=%.3g alb[0]=%d  (frame_clear resets rgb, NOT alb)\n", (double)f.zb[0], f.alb[0]);
    memset(f.alb, 0, (size_t)f.w * f.h * 3);          /* clear the G-buffer albedo too, or the row lies */
    int w1 = tex_quad(&f, &cam, &tx, quad, v3(0, 0, 1), one, 0);
    printf("written %d\n", w1);
    row(&f, "tint 1.0");

    frame_clear(&f, 0, 0, 0);
    printf("after second clear: zb[0]=%.3g alb[0]=%d\n", (double)f.zb[0], f.alb[0]);
    float half[3] = { 0.5f, 0.5f, 0.5f };
    int w2 = tex_quad(&f, &cam, &tx, quad, v3(0, 0, 1), half, 0);
    printf("written %d\n", w2);
    row(&f, "tint 0.5");

    float f_ = cam.f;
    printf("cam.f %.2f | u=0.5 at %.2f px | screen mid %.2f px\n",
           (double)f_, (double)(80.0f + f_ * 0.25f / 7.0f), (double)(0.5f * (80.0f - f_ * 2.0f / 4.0f + 80.0f + f_ * 2.5f / 10.0f)));
    frame_release(&f);
    return 0;
}
