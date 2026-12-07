/* ramp_sheet — render a band boundary so it can be looked at, not just asserted.

A band edge is a discontinuity in the *shading function*, so MSAA and geometry supersampling never see it: the edge
runs through the interior of a triangle. The only thing that softens it is the width derived from the screen-space
derivative of the tone. That claim is easy to state and easy to get wrong, so this writes a PPM with the same ramp
twice: hard on the left, derivative-width on the right, with the boundary diagonal so stair-stepping is visible.

It links `wu_ramp.c` and nothing else — no Frame, no camera, no renderer — which is also the test that the module is
genuinely self-contained rather than accidentally dependent on the engine around it.

    gcc -O2 -std=c11 -Wall -Wextra -o /tmp/ramp_sheet tools/ramp_sheet.c src/wu_ramp.c -lm
    /tmp/ramp_sheet /tmp/ramp_sheet.ppm
*/
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "wu_ramp.h"

#define PANEL_W 320
#define H 320
#define W (PANEL_W * 2)
/* ONE sample per pixel, deliberately. The first version of this probe supersampled the tone 4x4, which anti-aliases
   the boundary by averaging *before* quantising — exactly the treatment whose absence the module is supposed to
   compensate for. It therefore hid the aliasing the hard panel should show, and both panels looked identical.
   A measurement can measure the instrument: at 1 spp the hard edge stair-steps and the widened edge does not. */
#define SS 1
#define RS_CH 3 /* RGB stride in put() */
#define RS_BYTE_MAX 255.0f /* byte scale and clamp rail in put() */

static void put(unsigned char *img, int x, int y, const float rgb[3])
{
    unsigned char *p = img + (size_t)(y * W + x) * RS_CH;
    for (int c = 0; c < RS_CH; ++c) {
        float v = rgb[c] * RS_BYTE_MAX + 0.5f;
        if (v < 0.0f) v = 0.0f;
        if (v > RS_BYTE_MAX) v = RS_BYTE_MAX;
        p[c] = (unsigned char)v;
    }
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "ramp_sheet.ppm";
    unsigned char *img = malloc((size_t)W * H * 3);
    if (!img) { fprintf(stderr, "alloc failed\n"); return 1; }

    ToneRamp r;
    ramp_identity(&r);
    r.n = 0;
    /* Cool shadow, mid, warm light: the palette move that makes a band read as paint rather than as a dim. */
    ramp_add(&r, 0.00f, 0.52f, 0.58f, 0.82f);
    ramp_add(&r, 0.42f, 0.92f, 0.80f, 0.68f);
    ramp_add(&r, 0.72f, 1.18f, 1.04f, 0.86f);

    const float alb[3] = { 0.80f, 0.52f, 0.40f };
    long soft_px = 0, hard_px = 0;

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            int which = x < PANEL_W ? 0 : 1;             /* 0 = hard edge, 1 = derivative width */
            int lx = which ? x - PANEL_W : x;
            /* A SHALLOW tone field, because that is where a hard band edge actually breaks down: at 45 degrees the
               stair step is one pixel per row and reads as a clean line; at ~7 degrees the boundary holds the same
               row for eight pixels and the staircase is unmistakable. Angle chosen from the aliasing, not from
               what looked nice. */
            float acc[3] = { 0, 0, 0 };
            for (int sy = 0; sy < SS; ++sy) {
                for (int sx = 0; sx < SS; ++sx) {
                    float px = (float)lx + ((float)sx + 0.5f) / SS;
                    float py = (float)y + ((float)sy + 0.5f) / SS;
                    float t = (px * 0.12f + py) / (float)H / 1.12f;
                    /* dw is half the tone's screen-space derivative: 1/PANEL_W in x and 1/H in y, summed. */
                    float dw = which ? 0.5f * (0.12f / (float)PANEL_W + 1.0f / (float)H) / 1.12f : 0.0f;
                    float o[3];
                    ramp_shade(&r, t, dw, alb, o);
                    acc[0] += o[0]; acc[1] += o[1]; acc[2] += o[2];
                }
            }
            const float inv = 1.0f / (float)(SS * SS);
            float o[3] = { acc[0] * inv, acc[1] * inv, acc[2] * inv };
            put(img, x, y, o);

            /* Count pixels that are neither pure band: those exist only where an edge was widened. */
            int pure = 0;
            for (int k = 0; k < r.n; ++k) {
                if (fabsf(o[0] - r.b[k].tint[0] * alb[0]) < 1e-4f &&
                    fabsf(o[1] - r.b[k].tint[1] * alb[1]) < 1e-4f &&
                    fabsf(o[2] - r.b[k].tint[2] * alb[2]) < 1e-4f) pure = 1;
            }
            if (!pure) { if (which) soft_px++; else hard_px++; }
        }
    }

    FILE *f = fopen(out, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", out); free(img); return 1; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(img, 1, (size_t)W * H * 3, f);
    fclose(f);
    free(img);

    printf("bands %d, %dx%d, wrote %s\n", r.n, W, H, out);
    printf("mixed-tone pixels: hard %ld, softened %ld\n", hard_px, soft_px);
    /* With 4x4 subsamples the hard panel can only show one intermediate value per pixel where the sub-samples
       straddle the threshold; the widened panel must show many more. This is the claim, as a number. */
    /* At 1 spp the hard panel has almost no mixed pixels at all (that is what aliasing IS) while the widened
       panel has one soft pixel per row along the boundary. */
    printf("%s\n", soft_px > hard_px * 8 ? "EDGE WIDTH IS DOING WORK" : "no measurable widening");
    return 0;
}
