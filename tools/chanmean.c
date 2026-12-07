/* chanmean -- per-channel means of a raw rgb24 stream, and the dead-channel check.
 *
 * themark's mark insert rendered as pure green with an orange slab over it. The frame is not "green": red and green were
 * live and **blue was zero everywhere** -- a channel that stopped being written reads as a colour cast that no luma or
 * saturation measurement can name, because luma is dominated by green and saturation is still high when one channel is
 * missing.
 *
 * usage: ffmpeg -i a.y4m -f rawvideo -pix_fmt rgb24 a.rgb ; chanmean a.rgb <w> <h> [frames]
 * exit 1 if a channel's mean is under 2.0 while another is over 20.0 (a dead channel, not a dark frame).
 */
#include <stdio.h>
#include <stdlib.h>

#define CM_CH 3 /* RGB channels per pixel: size, pixel count and indexing */
#define CM_FRAMES_ARG 4 /* argv index of the optional frames argument */

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: chanmean a.rgb <w> <h> [frames]\n"); return 2; }
    const long w = atol(argv[2]), h = atol(argv[3]);
    const int frames = argc > CM_FRAMES_ARG ? atoi(argv[CM_FRAMES_ARG]) : 1;
    const size_t n = (size_t)w * (size_t)h * CM_CH * (size_t)frames;
    unsigned char *b = malloc(n);
    if (!b) return 1;
    FILE *f = fopen(argv[1], "rb");
    if (!f) { fprintf(stderr, "chanmean: cannot open %s\n", argv[1]); return 1; }
    const size_t got = fread(b, 1, n, f);
    fclose(f);
    if (!got) { fprintf(stderr, "chanmean: empty input\n"); return 1; }

    double s[3] = { 0, 0, 0 };
    const size_t px = got / CM_CH;
    for (size_t i = 0; i < px; ++i) { s[0] += b[i * CM_CH]; s[1] += b[i * CM_CH + 1]; s[2] += b[i * CM_CH + 2]; }
    const double m[3] = { s[0] / (double)px, s[1] / (double)px, s[2] / (double)px };
    printf("chanmean: R %.2f  G %.2f  B %.2f  (%zu px)\n", m[0], m[1], m[2], px);
    int dead = -1, live = -1;
    for (int i = 0; i < 3; ++i) { if (m[i] < 2.0) dead = i; if (m[i] > 20.0) live = i; }
    if (dead >= 0 && live >= 0) {
        printf("chanmean: DEAD CHANNEL %c (mean %.2f while %c is %.2f)\n", "RGB"[dead], m[dead], "RGB"[live], m[live]);
        return 1;
    }
    return 0;
}
