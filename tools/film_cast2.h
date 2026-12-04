/* film_cast2.h — the second person in a two-hander. See film_cast2.c for why this is not in film_cut.c.

   The shot record is passed as VALUES, not as a FilmShot: the record's definition lives in the generated script header
   that only some translation units include, and a module that took the struct would have to include the film's own header
   to exist at all. Four numbers and a flag travel fine. */
#ifndef FILM_CAST2_H
#define FILM_CAST2_H

#include "film_cast.h"
#include "film_draw.h"

/* Rig the neighbour when any shot has a non-zero pose_b; NULL when none does. Prints one line when it rigs somebody. */
FilmCast *film_cast2_new(int any_pose_b);

/* Fill dr's second-body fields. Returns 1 when a second person stands in this shot. */
int film_cast2_fill(FilmDrawReq *dr, int pose_b, float bx, float bz, float byaw, FilmCast *cast2);

#endif
