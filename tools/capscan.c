/* capscan -- find the frames where burned-in captions appear and vanish.
 *
 * Reads rgb24 frames of W x H on stdin and reports, for the bottom fraction of
 * the frame, how many caption-coloured pixels each frame holds. Prints one line
 * per transition (on/off) so a caption onset can be compared with the cut that
 * precedes it.
 *
 *   ffmpeg -i ref.mp4 -vf scale=180:180 -f rawvideo -pix_fmt rgb24 - | capscan 180 180 0.30 12
 *   ... | capscan 720 1280 0.30 400 255 255 255 70     (white captions, tolerance 70)
 *
 * Defaults are the yellow of the reference skits (r > 150, g > 120, b < 90).
 * A colour argument switches to a distance test against that colour, because a
 * white caption on bark is not "not yellow" -- it is white, and the threshold
 * has to be told which one it is looking for.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define CAP_CH 3 /* RGB stride: frame size and pixel addressing */

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: capscan W H [bottom_frac=0.30] [min_px=12] [R G B tol]\n");
        return 2;
    }
    const int w = atoi(argv[1]), h = atoi(argv[2]);
    /* same trap as filmstat: a filename where the width belongs makes the frame size zero, `fread(buf,1,0)` returns 0,
       which equals `frame`, and the loop spins forever printing nothing useful. Fail loudly instead. */
    if (w <= 0 || h <= 0) {
        fprintf(stderr, "capscan: bad geometry %dx%d -- usage: capscan <w> <h> [mode] [min_px] ... reading rgb24 on stdin\n", w, h);
        return 2;
    }
    const double frac = argc > 3 ? atof(argv[3]) : 0.30;
    const int min_px = argc > 4 ? atoi(argv[4]) : 12;
    const int use_rgb = argc >= 8;
    const int tr = use_rgb ? atoi(argv[5]) : 0, tg = use_rgb ? atoi(argv[6]) : 0;
    const int tb = use_rgb ? atoi(argv[7]) : 0, tol = use_rgb ? atoi(argv[8]) : 0;
    const int y0 = h - (int)(h * frac);
    const size_t frame = (size_t)w * (size_t)h * CAP_CH;
    unsigned char *buf = malloc(frame);
    if (!buf) return 1;

    long n = 0;
    int on = 0;
    while (fread(buf, 1, frame, stdin) == frame) {
        int px = 0;
        for (int y = y0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const unsigned char *p = buf + ((size_t)y * (size_t)w + (size_t)x) * CAP_CH;
                int hit;
                if (use_rgb) {
                    const int dr = (int)p[0] - tr, dg = (int)p[1] - tg, db = (int)p[2] - tb;
                    hit = dr * dr + dg * dg + db * db <= tol * tol;
                } else {
                    hit = p[0] > 150 && p[1] > 120 && p[2] < 90;
                }
                if (hit) ++px;
            }
        if (!on && px >= min_px) { on = 1; printf("on  %ld px %d\n", n, px); }
        else if (on && px < min_px / 3) { on = 0; printf("off %ld px %d\n", n, px); }
        ++n;
    }
    fprintf(stderr, "capscan: %ld frames\n", n);
    free(buf);
    return 0;
}
