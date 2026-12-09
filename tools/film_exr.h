/* film_exr — export one frame of a film as beauty + Z + masked normals (see film_exr.c). */
#ifndef FILM_EXR_H
#define FILM_EXR_H

#include "../src/wu_frame.h"

/* Writes renders/film_frameNNN.exr when k == want; want < 0 means no export was asked for. */
void film_exr_frame(Frame *f, int k, int want, int w, int h);

/* Toon entry: exports when k equals WU_EXR_FRAME (env, read once); no-op when unset or hdr is NULL. */
void film_exr_stage_export(Frame *f, int k, int w, int h);

#endif /* FILM_EXR_H */
