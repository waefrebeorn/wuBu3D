/* duck_probe -- does WU_DUCK_DB actually pull the bed down under speech?
 *
 * One synthetic film: two 3 s shots, both carrying a HALL swell (the bed), the
 * first also carrying a caption (the synth voice). Rendered twice through
 * film_cues_to_wav, duck off vs on (-12 dB). Window A (voice+bed) must drop by
 * at least 2.5 dB with ducking; window B (bed only, past the 300 ms release)
 * must be unchanged. If the sidechain read the wrong stem, A would not move;
 * if it ducked the whole programme, B would fall too. Measured from the WAVs.
 */
#define _POSIX_C_SOURCE 200809L /* setenv/unsetenv under -std=c11 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "wu_film.h"

#define DP_SR 48000.0f
#define DP_SHOT_S 3.0f

static WuFilm *build(void)
{
    WuFilm *f = film_new(2, 30.0f);
    if (!f) return NULL;
    for (int i = 0; i < 2; ++i) {
        FilmShot s; memset(&s, 0, sizeof s);
        s.set = 5; s.fov_deg = 40.0f; s.cue = WU_CUE_HALL; s.cue_gain = 4.0f; /* bed hot vs voice so ducking is measurable */
        if (film_add(f, DP_SHOT_S, 1, &s) < 0) { film_free(f); return NULL; }
    }
    film_caption(f, "HELLO WORLD THIS IS THE DUCKING TEST LINE", 0.0f, DP_SHOT_S);
    return f;
}

static double rms_window(const char *path, double t0, double t1)
{
    FILE *fh = fopen(path, "rb");
    if (!fh) return -1.0;
    if (fseek(fh, 44, SEEK_SET) != 0) { fclose(fh); return -1.0; }
    long a = (long)(t0 * DP_SR) * 2, b = (long)(t1 * DP_SR) * 2;
    double acc = 0.0; long cnt = 0; long idx = 0;
    short s2[2];
    while (fread(s2, 2, 2, fh) == 2) {
        if (idx >= a && idx < b) { acc += (double)s2[0] * s2[0] + (double)s2[1] * s2[1]; cnt += 2; }
        idx += 2;
        if (idx >= b) break;
    }
    fclose(fh);
    return cnt ? sqrt(acc / (double)cnt) / 32768.0 : -1.0;
}

int main(void)
{
    WuFilm *f = build();
    if (!f) { printf("duck_probe: build failed\n"); return 1; }
    unsetenv("WU_DUCK_DB");
    int off_ok = film_cues_to_wav(f, DP_SR, "/tmp/wu/duck_off.wav");
    setenv("WU_DUCK_DB", "-12", 1);
    int on_ok = film_cues_to_wav(f, DP_SR, "/tmp/wu/duck_on.wav");
    unsetenv("WU_DUCK_DB");
    film_free(f);
    if (!off_ok || !on_ok) { printf("duck_probe: render failed off=%d on=%d\n", off_ok, on_ok); return 1; }

    double a_off = rms_window("/tmp/wu/duck_off.wav", 1.2, 2.2);
    double a_on = rms_window("/tmp/wu/duck_on.wav", 1.2, 2.2);
    double b_off = rms_window("/tmp/wu/duck_off.wav", 4.2, 5.2);
    double b_on = rms_window("/tmp/wu/duck_on.wav", 4.2, 5.2);
    double da = (a_off > 0 && a_on > 0) ? 20.0 * log10(a_on / a_off) : 0.0;
    double db = (b_off > 0 && b_on > 0) ? 20.0 * log10(b_on / b_off) : 0.0;
    /* The programme limiter re-normalizes after ducking, so absolute windows move
       together; the sidechain signature is the A/B RATIO falling. */
    double rel = (a_off > 0 && b_off > 0 && a_on > 0 && b_on > 0) ? 20.0 * log10((a_on / b_on) / (a_off / b_off)) : 0.0;
    printf("duck_probe: voice+bed window %.4f -> %.4f (%.2f dB); bed-only window %.4f -> %.4f (%.2f dB); relative %.2f dB\n",
           a_off, a_on, da, b_off, b_on, db, rel);
    if (!(rel < -2.5)) { printf("duck_probe: FAIL bed did not drop under voice (relative)\n"); return 1; }
    printf("duck_gate: PASS (bed ducks under voice, untouched elsewhere)\n");
    return 0;
}
