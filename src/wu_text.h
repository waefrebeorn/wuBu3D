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

/* --- the display face -----------------------------------------------------------------------------
   Same call shape as draw_caption_o, but the glyphs come from a BAKED ANTON ATLAS (src/wu_font_anton.h)
   instead of the engine's 5x7 cell font. The 5x7 face is right for debug overlays and wrong for captions:
   the reference films set every caption in one condensed heavy lowercase face at roughly 5% of frame height,
   tight tracking, heavy dark outline, and a bitmap cell font cannot match that silhouette at any size.

   px is the CAP HEIGHT in pixels (the atlas was baked at 64px, so scale = px / 64). Returns the ink count. */
int  text_face_draw(Frame *f, const char *s, float y_frac, float px,
                    const uint8_t col[3], const uint8_t out_col[3], int thick);
/* width of `s` in pixels at that same scale, for centring and for fitting a caption to a narrow frame */
int  text_face_width(const char *s, float px);

/* Fit-to-frame caption, which is how the reference films actually set type: three films measured at 1080x1920
   give cap heights of 8.1% and 8.2% for one word, 4.5% and 3.5% for a two-word line — the size follows the
   LENGTH, so a long line shrinks instead of running off the frame. This picks px = min(max_frac_h * h,
   max_frac_w * w / width_at_max). Returns the ink count, and writes the px it chose to *used_px if given. */
int  text_face_fit(Frame *f, const char *s, float y_frac, float max_frac_h, float max_frac_w,
                   const uint8_t col[3], const uint8_t out_col[3], int thick, float *used_px);

#endif /* WU_WU_TEXT_H */
