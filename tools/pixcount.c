/* pixcount -- how many pixels are close to a given colour, in a raw rgb24 frame.
 *
 * Written to answer one question about THE MARK: is the chalk line on the trunk actually in the picture? The frame is
 * dominated by foliage, so "I can see it" and "it is not there" look the same at a glance; chalk is 240,236,218 and nothing
 * else in a woodland frame is that pale, so counting pixels within a tolerance is a verdict.
 *
 * usage: pixcount a.rgb <w> <h> <r> <g> <b> [tol]
 * prints the count and the bounding box, exit 0 always (the count is the answer).
 */
#include <stdio.h>
#include <stdlib.h>

#define PC_CH 3 /* RGB channels per pixel (both stride sites) */
#define PC_TOL_ARG 7 /* argv index of the optional tolerance (argc tests + fetch) */

int main(int argc, char **argv)
{
    if (argc < PC_TOL_ARG) { fprintf(stderr, "usage: pixcount a.rgb <w> <h> <r> <g> <b> [tol]\n"); return 2; }
    const int w = atoi(argv[2]), h = atoi(argv[3]);
    const int tr = atoi(argv[4]), tg = atoi(argv[5]), tb = atoi(argv[6]);
    const int tol = argc > PC_TOL_ARG ? atoi(argv[PC_TOL_ARG]) : 18;
    const size_t n = (size_t)w * (size_t)h * PC_CH;
    unsigned char *b = malloc(n);
    if (!b) return 1;
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "pixcount: cannot open %s\n", argv[1]); return 1; }
    if (fread(b, 1, n, f) != n) { fprintf(stderr, "pixcount: short read\n"); return 1; }
    fclose(f);

    long cnt = 0; int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = ((size_t)y * (size_t)w + (size_t)x) * PC_CH;
            if (abs((int)b[i] - tr) <= tol && abs((int)b[i + 1] - tg) <= tol && abs((int)b[i + 2] - tb) <= tol) {
                ++cnt;
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
        }
    }
    if (!cnt) { printf("pixcount: 0 px near %d,%d,%d (tol %d)\n", tr, tg, tb, tol); return 0; }
    printf("pixcount: %ld px near %d,%d,%d (tol %d), bbox x %d..%d y %d..%d\n", cnt, tr, tg, tb, tol, x0, x1, y0, y1);
    return 0;
}
