/* grad16 — does 16-bit output actually carry more levels on a RENDERED frame, or only in a synthetic ramp?

A writer that round-trips a 1024-step ramp proves it does not quantise to 8 bits. It does not prove the render has
anything to gain, because a ramp is built from 1024 distinct inputs by construction. This renders the SAME bench
scene the raster hash baseline uses — fog against a dark background, the worst case for the sRGB toe, where a
gradient spends most of its pixels — and counts unique levels at both precisions.

If 16-bit output does not help here, it does not help anywhere.
*/
#include <stdio.h>
#include <stdlib.h>

#include "../src/wu_scene.h"

#define G16_LEVELS8 256 /* possible 8-bit levels */
#define G16_CH 3 /* RGB channels per pixel */
#define G16_GAIN 3 /* 16-bit must triple the level count to count as a gain */
#include "../src/wu_render.h"
#include "../src/wu_iout.h"
#include "../src/wu_post.h"

/* wu_render.c's run_bench increments the test counters; the tool does not link the test binary, so it owns them. */
int g_pass = 0, g_fail = 0;

int main(void)
{
    enum { W = 540, H = 960 };
    Frame f;
    if (!frame_alloc(&f, W, H, 1)) return 1;   /* returns 1 on SUCCESS, not 0 */
    f.fogd = 0.02f;
    f.fogh = 0.08f;
    f.fogc = v3(0.42f, 0.48f, 0.58f);
    Scene *s = bench_scene();
    if (!s) return 1;
    Cam cam = cam_make(v3(0.2f, 1.45f, 2.8f), v3(0.0f, 0.9f, -4.0f), 44.0f, W, H);
    /* Ask the shade pass to keep the radiance it is about to truncate. Without this the frame has no float values to
       write and a "16-bit" file is just 8-bit data in a wider container — the first version of this tool proved that
       by reporting FEWER levels at 16 bits than at 8. */
    f.hdr = (float *)calloc((size_t)W * H * G16_CH, sizeof(float));
    if (!f.hdr) return 1;
    render_scene_mt(&f, &cam, s, 1, 1);

    uint8_t *eight = f.rgb;
    uint16_t *sixteen = (uint16_t *)malloc((size_t)W * H * G16_CH * sizeof(uint16_t));
    if (!sixteen) return 2;

    int wr = ppm16_write("renders/grad16.ppm", f.hdr, W, H);
    int rd = wr == 0 ? ppm16_read("renders/grad16.ppm", sixteen, W, H) : -1;

    unsigned char seen8[G16_LEVELS8];
    for (int i = 0; i < G16_LEVELS8; ++i) seen8[i] = 0;
    for (int i = 0; i < W * H * G16_CH; ++i) seen8[eight[i]] = 1;
    int l8 = 0;
    for (int i = 0; i < G16_LEVELS8; ++i) l8 += seen8[i];

    int l16 = rd == 0 ? ppm16_levels(sixteen, W, H) : -1;

    printf("grad16: %dx%d render, write=%d read=%d\n", W, H, wr, rd);
    printf("grad16: unique red levels  8-bit %d  16-bit %d  (x%.1f)\n", l8, l16,
           l8 > 0 ? (double)l16 / (double)l8 : 0.0);
    printf("grad16: %s\n", (l16 > l8 * G16_GAIN) ? "16-bit carries the gradient" : "NO material gain on this frame");

    remove("renders/grad16.ppm");
    free(sixteen);
    frame_release(&f);
    return (l16 > l8 * G16_GAIN) ? 0 : 3;
}
