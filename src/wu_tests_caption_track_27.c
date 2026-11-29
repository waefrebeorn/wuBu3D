/* wu_tests_caption_track_27 — the caption track's one load-bearing property.

   A caption is a cue on the film's timeline, not a field of a shot. The property that makes that true is that a cue can
   straddle a cut: the picture changes shot at t = 1.6 s and the word does not. Everything else about the track (text
   storage, capacity, the tail ramp) is mechanical; this is the claim.
*/
#include "wu_tests.h"      /* also pulls wu_film.h — the gate proved the second include redundant */

void wu_test_caption_track_27(void)
{
    WuFilm *fl = film_new(4, 24.0f);
    CHECK(fl != NULL, "caption track: film_new(4) returned NULL");
    if (!fl) return;

    FilmShot s;
    memset(&s, 0, sizeof s);
    s.fov_deg = 58.0f;
    film_add(fl, 1.6f, 1, &s);      /* shot 0: [0, 1.6) */
    film_add(fl, 1.2f, 2, &s);      /* shot 1: [1.6, 2.8) */

    /* a cue that starts in shot 0 and ends in shot 1 */
    int idx = film_caption(fl, "ONE PERSON", 1.2f, 0.8f);   /* [1.2, 2.0) */
    CHECK(idx == 0, "caption track: film_caption returned %d, expected 0", idx);
    CHECK(film_caption_count(fl) == 1, "caption track: count is %d, expected 1", film_caption_count(fl));

    float a = 0.0f;
    const char *t_in0 = film_caption_at(fl, 1.3f, &a);
    FilmFrame f0 = film_at(fl, 1.3f);
    const char *t_in1 = film_caption_at(fl, 1.8f, &a);
    FilmFrame f1 = film_at(fl, 1.8f);
    const char *t_out = film_caption_at(fl, 2.4f, &a);

    /* the picture cut between these two instants, the word did not */
    CHECK(f0.shot == 0 && f1.shot == 1,
          "caption track: expected the cut between 1.3 s and 1.8 s, got shot %d then shot %d", f0.shot, f1.shot);
    CHECK(t_in0 != NULL && t_in1 != NULL && strcmp(t_in0, t_in1) == 0,
          "caption track: the word did not survive the cut (%s / %s)",
          t_in0 ? t_in0 : "(none)", t_in1 ? t_in1 : "(none)");
    CHECK(t_out == NULL, "caption track: a cue was still live at 2.4 s, outside its window");

    /* the tail ramp: opacity drops inside the last 80 ms, and never rises above 1 */
    float a_tail = 0.0f, a_mid = 0.0f;
    (void)film_caption_at(fl, 1.5f, &a_mid);
    (void)film_caption_at(fl, 1.98f, &a_tail);
    CHECK(a_mid > 0.99f && a_tail < 0.5f,
          "caption track: opacity mid-cue %.2f / at tail %.2f — expected ~1 then <0.5", (double)a_mid, (double)a_tail);

    film_free(fl);
}
