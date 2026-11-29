/* film_desc.h — the shipped film's shot list, built in C. */
#ifndef FILM_DESC_H
#define FILM_DESC_H

#include "../src/wu_film.h"

/* Appends the three C shots when the film has none. Does nothing when a record already exists (the `--lua=` path). */
/* `w`/`h` are the canvas the film will be rendered at. A portrait canvas sees a narrow horizontal slice (cam_make keeps
   the VERTICAL field and narrows the horizontal as h/w grows), so a shot list composed for 4:3 puts the subject outside
   the slice. The portrait branch composes for the slice instead of cropping the wide one. */
void film_describe_c(WuFilm *fl, int w, int h);

/* A word-timed caption track over whatever the film already is, for `--captions`. Words are placed by syllable-ish
   length so the rhythm matches speech rather than an even grid; cue 4 deliberately straddles the first cut, because that
   is the thing the format does that a per-shot caption cannot. */
void film_desc_words(WuFilm *fl);

/* Build the film from the MEASURED structure of the target short (tools/ref_profile.h): 28 shots at the reference's own
   durations, cycling the three sets. This is what makes the pixel score comparable — same shot count, same rhythm. */
void film_desc_ref(WuFilm *fl, int w, int h);

/* Index of the reference shot covering time t, or -1 — the host uses it to match each frame's colour to the shot's
   measured mean. */
int  film_ref_shot_at(float t);

#endif /* FILM_DESC_H */
