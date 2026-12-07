/* film_gag.h — scale-gag insert props: height chart, pocket sign, calendar (see film_gag.c). */
#ifndef FILM_GAG_H
#define FILM_GAG_H

#include "../src/wu_camera.h"
#include "../src/wu_frame.h"
#include "../src/wu_math.h"

void film_gag_chart(Frame *f, Cam *cam, V3 pos, float yaw, float inches);
void film_gag_poster(Frame *f, Cam *cam, V3 pos, float yaw);
void film_gag_sign(Frame *f, Cam *cam, V3 pos, float yaw, int n);
void film_gag_calendar(Frame *f, Cam *cam, V3 pos, float yaw);

#endif
