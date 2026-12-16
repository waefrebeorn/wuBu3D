/* film_levels.h -- the six blockout game levels the anthology loads. */
#ifndef FILM_LEVELS_H
#define FILM_LEVELS_H
#include "../src/wu_render.h"
#include "../src/wu_film.h"
void film_levels_draw(Frame *f, Cam *cam, const FilmShot *shot, float local, float dur,
                      const Mesh *extra, V3 extra_pos);
#endif