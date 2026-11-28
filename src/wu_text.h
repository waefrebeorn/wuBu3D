/* wu_text — module of the wu3d engine (ranges [(1146, 1303)] of the former single TU). */
#ifndef WU_WU_TEXT_H
#define WU_WU_TEXT_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include "wu_math.h"
#include "wu_scene.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_shade.h"
#include "wu_raster.h"



int glyph_index(char);
void node_face(Node *, float , float , float);
float text_width(const char *, float);
int draw_text3d(Frame *, Cam *, const char *, V3 , float , const uint8_t col[3], int);
int draw_caption(Frame *f, const char *s, float y_frac, float px, const uint8_t col[3]);
int draw_caption_o(Frame *f, const char *s, float y_frac, float px, const uint8_t col[3],
                   const uint8_t out_col[3], int thick);

#endif /* WU_WU_TEXT_H */
