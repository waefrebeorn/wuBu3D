#ifndef TOON_ENV_H
#define TOON_ENV_H
/* toon_env.h -- word-window and envelope lookups (toon_env.c). env_at's shot argument is ignored (absolute-time
   envelope), hence const void *: see toon_env.c. */
const char *film_word_window(int i);
const char *film_card_at(float t);
const char *film_word_at(float t);
void film_viseme_at(float t, float *jaw, float *round, float *wide);
float env_at(const void *sh, float t_abs);
float toon_syllable(float t);
float env_smooth_at(const void *fl, float t);  /* stateless attack/release follower over the caption*syllable term */
float jaw_smooth_at(float t);               /* same follower over the viseme jaw track */
double wu_now(void);
#endif
