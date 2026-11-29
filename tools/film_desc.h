/* film_desc.h — the shipped film's shot list, built in C. */
#ifndef FILM_DESC_H
#define FILM_DESC_H

#include "../src/wu_film.h"

/* Appends the three C shots when the film has none. Does nothing when a record already exists (the `--lua=` path). */
void film_describe_c(WuFilm *fl);

/* A word-timed caption track over whatever the film already is, for `--captions`. Words are placed by syllable-ish
   length so the rhythm matches speech rather than an even grid; cue 4 deliberately straddles the first cut, because that
   is the thing the format does that a per-shot caption cannot. */
void film_desc_words(WuFilm *fl);

#endif /* FILM_DESC_H */
