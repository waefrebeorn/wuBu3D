/* mix_probe -- does an authored dynamic arc actually widen the Loudness Range?
 *
 * Two films, same events, same everything, differing only in each shot's mix_db: one flat, one with a quiet act and a loud
 * act. If the mechanism works the second has a far wider LRA. If it does not, the field is a number nobody reads - the
 * exact failure this tree keeps discovering. Measured with the BS.1770/3342 meter, not asserted from the code.
 */
#include <stdio.h>
#include <string.h>
#include "wu_film.h"
#include "wu_place.h"
#include "wu_loudness.h"

#define MP_NSHOTS 6 /* both films: level tables and measure calls */
#define MP_STEP_GAIN 0.8f /* gain of all three footsteps in a shot */
#define MP_SR 48000.0f /* render rate and meter rate must agree */
#define MP_BLOCK 4096 /* feed block: buffers and flush bound */

static double build_and_measure(const float *levels, int nshots)
{
    WuFilm *f = film_new(nshots, 30.0f);
    if (!f) { printf("film_new failed\n"); return 0.0; }
    for (int i = 0; i < nshots; ++i) {
        FilmShot s; memset(&s, 0, sizeof s);
        s.set = 5; s.fov_deg = 40.0f; s.cue = WU_CUE_NONE;
        s.mix_db = levels[i];
        if (film_add(f, 2.0f, 1, &s) < 0) printf("shot %d rejected\n", i);
        /* three footsteps per shot, spread across it */
        film_event_add(f, i * 2.0f + 0.4f, WU_EV_STEP_PAVEMENT, MP_STEP_GAIN);
        film_event_add(f, i * 2.0f + 1.0f, WU_EV_STEP_PAVEMENT, MP_STEP_GAIN);
        film_event_add(f, i * 2.0f + 1.6f, WU_EV_STEP_PAVEMENT, MP_STEP_GAIN);
    }
    const char *path = "/tmp/wu/mixprobe.wav";
    int ok = film_cues_to_wav(f, MP_SR, path);
    double lra = 0.0;
    if (ok) {
        FILE *fh = fopen(path, "rb");
        if (fh) {
            unsigned char h[44];
            if (fread(h, 1, 44, fh) == 44) {
                WU_Loudness *m = wu_loudness_new(MP_SR);
                static float bl[MP_BLOCK], br[MP_BLOCK];
                short s2[2]; int n = 0;
                while (fread(s2, 2, 2, fh) == 2) {
                    bl[n] = s2[0] / 32768.0f; br[n] = s2[1] / 32768.0f;
                    if (++n == MP_BLOCK) { wu_loudness_feed(m, bl, br, n); n = 0; }
                }
                if (n) wu_loudness_feed(m, bl, br, n);
                lra = wu_loudness_range(m);
                printf("  integrated %.1f LUFS, LRA %.1f LU\n", wu_loudness_integrated(m), lra);
                wu_loudness_free(m);
            }
            fclose(fh);
        }
    }
    film_free(f);
    return lra;
}

int main(void)
{
    float flat[MP_NSHOTS]  = { 0, 0, 0, 0, 0, 0 };
    float arc[MP_NSHOTS]   = { -18, -12, -4, 0, -6, -15 };   /* quiet open, build, peak, release */
    printf("flat film:\n");  double a = build_and_measure(flat, MP_NSHOTS);
    printf("arced film:\n"); double b = build_and_measure(arc, MP_NSHOTS);
    printf("\nLRA flat %.1f LU -> arced %.1f LU (wider by %.1f)\n", a, b, b - a);
    return 0;
}
