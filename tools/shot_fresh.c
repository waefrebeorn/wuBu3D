/* shot_fresh.c -- how different is each cut from the one before it, in pixels?
 *
 * cut_grammar answers "is this cut legal": size class and azimuth, from the plan. This answers a different question --
 * "does the next shot give the eye something new" -- from the picture. A pair can be perfectly legal and still land on
 * the same composition: frames 240 and 300 of film2 differ by more than a tenth of a class and more than twelve degrees,
 * and read as the same wide shot of the same street.
 *
 * The measure is the mean absolute difference in luma between the middle frame of one shot and the middle frame of the
 * next, 0..255. A cut that keeps the same subject, the same size and the same background scores low even when nothing is
 * literally identical; a cut to a new idea scores high.
 *
 * usage: ffmpeg -v error -i clip.mp4 -vf scale=90:160 -f rawvideo -pix_fmt gray - \
 *            | shot_fresh 90 160 shots.txt [floor]
 *        shots.txt: one line per shot, "<frames>" (duration in frames, in order)
 *        floor:     the luma difference a cut must clear (default 14)
 * prints one line per cut and a summary; exit 1 if any cut is under the floor.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXS 512

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: shot_fresh W H shots.txt [floor]\n"); return 2; }
    int W = atoi(argv[1]), H = atoi(argv[2]);
    if (W <= 0 || H <= 0) { fprintf(stderr, "shot_fresh: bad geometry\n"); return 2; }
    float floor_v = argc > 4 ? (float)atof(argv[4]) : 14.0f;

    FILE *sf = fopen(argv[3], "r");
    if (!sf) { fprintf(stderr, "shot_fresh: cannot open %s\n", argv[3]); return 2; }
    int dur[MAXS], ns = 0;
    while (ns < MAXS && fscanf(sf, "%d", &dur[ns]) == 1) ++ns;
    fclose(sf);
    if (ns < 2) { fprintf(stderr, "shot_fresh: need two shots, read %d\n", ns); return 2; }

    size_t fsz = (size_t)W * (size_t)H;
    unsigned char *cur = malloc(fsz), *mid_prev = malloc(fsz), *mid_cur = malloc(fsz);
    if (!cur || !mid_prev || !mid_cur) return 2;

    long want = 0;                          /* global frame index of the next midpoint we need */
    int shot = 0, f_in_shot = 0, got_prev = 0;
    long frame = 0;
    int bad = 0, cuts = 0;
    float worst = 999.0f;
    int worst_shot = 0;
    long starts[MAXS];
    starts[0] = 0;
    for (int i = 1; i < ns; ++i) starts[i] = starts[i - 1] + dur[i - 1];
    want = starts[0] + dur[0] / 2;

    while (fread(cur, 1, fsz, stdin) == fsz) {
        if (frame == want) {
            unsigned char *dst = got_prev ? mid_cur : mid_prev;
            memcpy(dst, cur, fsz);
            if (got_prev) {
                double acc = 0;
                for (size_t i = 0; i < fsz; ++i) {
                    int d = (int)mid_prev[i] - (int)mid_cur[i];
                    acc += d < 0 ? -d : d;
                }
                double m = acc / (double)fsz;
                ++cuts;
                if (m < worst) { worst = (float)m; worst_shot = shot; }
                if (m < floor_v) {
                    printf("  cut %2d -> %2d  %.1f  UNDER the floor of %.1f: the next shot is not a new picture\n",
                           shot - 1, shot, m, (double)floor_v);
                    ++bad;
                } else {
                    printf("  cut %2d -> %2d  %.1f\n", shot - 1, shot, m);
                }
            }
            got_prev = 1;
            ++shot;
            if (shot < ns) {
                want = starts[shot] + dur[shot] / 2;
                f_in_shot = 0;
            } else {
                break;
            }
        }
        ++frame;
        ++f_in_shot;
    }

    printf("shot_fresh: %d cuts measured, %d under floor %.1f, worst %.1f at shot %d\n",
           cuts, bad, (double)floor_v, (double)worst, worst_shot);
    printf("shot_fresh: %s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}
