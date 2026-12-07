/* imgdiff -- where two frames differ, in C.
 *
 * The question it answers: "did this change the picture, and over how much of it?" Rendered-frame comparisons in this tree
 * had been eyeballed or reduced to an md5, and an md5 says *that* two frames differ, never *how much* -- which is how a
 * crowd of twenty figures that changed three per cent of the frame passed for "it drew nothing" twice.
 *
 * usage: ffmpeg -i a.y4m -f rawvideo -pix_fmt rgb24 a.rgb
 *        ffmpeg -i b.y4m -f rawvideo -pix_fmt rgb24 b.rgb
 *        imgdiff a.rgb b.rgb <w> <h> [thr]
 * prints: differing pixels, per cent of frame, and the bounding box of the change.
 */
#include <stdio.h>
#include <stdlib.h>

#define ID_PCT 100.0 /* fraction-to-percent in the report line */
#define ID_CH 3 /* RGB channels per pixel (both stride sites) */

int main(int argc, char **argv)
{
    if (argc < 5) { fprintf(stderr, "usage: imgdiff a.rgb b.rgb <w> <h> [thr]\n"); return 2; }
    const int w = atoi(argv[3]), h = atoi(argv[4]);
    const int thr = argc > 5 ? atoi(argv[5]) : 0;
    const size_t n = (size_t)w * (size_t)h * ID_CH;
    unsigned char *a = malloc(n), *b = malloc(n);
    if (!a || !b) return 1;
    FILE *fa = fopen(argv[1], "rb"), *fb = fopen(argv[2], "rb");
    if (!fa || !fb) { fprintf(stderr, "imgdiff: cannot open an input\n"); return 1; }
    if (fread(a, 1, n, fa) != n || fread(b, 1, n, fb) != n) { fprintf(stderr, "imgdiff: short read (need %zu bytes each)\n", n); return 1; }

    long npx = 0, maxd = 0;
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = ((size_t)y * (size_t)w + (size_t)x) * ID_CH;
            int d = abs((int)a[i] - (int)b[i]);
            int dg = abs((int)a[i + 1] - (int)b[i + 1]);
            int db = abs((int)a[i + 2] - (int)b[i + 2]);
            if (dg > d) d = dg;
            if (db > d) d = db;
            if (d > maxd) maxd = d;
            if (d > thr) {
                ++npx;
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
        }
    }
    if (!npx) { printf("imgdiff: identical above threshold %d (max channel delta %ld)\n", thr, maxd); return 0; }
    printf("imgdiff: %ld px differ (%.3f%% of %dx%d), max delta %ld, bbox x %d..%d y %d..%d (%.0f%% of width, %.0f%% of height)\n",
           npx, ID_PCT * (double)npx / (double)((long)w * h), w, h, maxd, x0, x1, y0, y1,
           ID_PCT * (double)(x1 - x0 + 1) / w, ID_PCT * (double)(y1 - y0 + 1) / h);
    return 0;
}
