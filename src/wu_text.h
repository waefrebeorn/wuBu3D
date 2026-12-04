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
/* Where the glyphs land. A frame is one of these; so is a texture tile. The blitter below takes this and
   nothing else, which is the whole point: the frame path and the texture path cannot drift, because there is
   only one of them. `px` is 3 bytes per pixel, tightly packed. */
typedef struct { uint8_t *px; int w, h; } TextTarget;

/* The one blitter. Draws `s` centred on `t`, cap height `px`, fill `col`, outline `out_col` `thick` px round,
   with the cap top at `y_frac` of the target's height. Returns ink pixels. */
int  text_face_blit(TextTarget *t, const char *s, float y_frac, float px,
                    const uint8_t col[3], const uint8_t out_col[3], int thick);

int  text_face_draw(Frame *f, const char *s, float y_frac, float px,
                    const uint8_t col[3], const uint8_t out_col[3], int thick);

/* The same caption into a caller's RGB buffer — a texture tile for in-world signage. Signs are how the reference
   films actually tell their stories (docs/STYLE_JUSTBLOX.md measures a pay table, a phone screen and a school
   name all delivered as legible surfaces), and a caption drawn onto the finished frame cannot be put on a wall in
   perspective. Fill the tile with the board colour first; this blends on top, it does not clear. */
int  text_face_to_buffer(uint8_t *rgb, int w, int h, const char *s, float y_frac, float px,
                         const uint8_t col[3], const uint8_t out_col[3], int thick);
/* width of `s` in pixels at that same scale, for centring and for fitting a caption to a narrow frame */
int  text_face_width(const char *s, float px);
/* --- keyword runs ------------------------------------------------------------------------------------
   Both reference shorts colour one word of the caption and leave the rest white ("work has been CRAZY" with CRAZY in
   red, "I gave you EVERYTHING" with EVERYTHING in yellow). One fill colour per line cannot express that, so the line
   is drawn as runs: text between asterisks is drawn in `hi`, everything else in `col`, and the whole line stays
   centred as one string. The asterisks are markup and never draw. */
int  text_face_draw_runs(Frame *f, const char *s, float y_frac, float px,
                         const uint8_t col[3], const uint8_t hi[3],
                         const uint8_t out_col[3], int thick);
/* Same, fitted to (max_frac_h, max_frac_w) of the frame like text_face_fit. */
int  text_face_fit_runs(Frame *f, const char *s, float y_frac, float max_frac_h, float max_frac_w,
                        const uint8_t col[3], const uint8_t hi[3],
                        const uint8_t out_col[3], int thick, float *used_px);

/* Fit-to-frame caption, which is how the reference films actually set type: three films measured at 1080x1920
   give cap heights of 8.1% and 8.2% for one word, 4.5% and 3.5% for a two-word line — the size follows the
   LENGTH, so a long line shrinks instead of running off the frame. This picks px = min(max_frac_h * h,
   max_frac_w * w / width_at_max). Returns the ink count, and writes the px it chose to *used_px if given. */
int  text_face_fit(Frame *f, const char *s, float y_frac, float max_frac_h, float max_frac_w,
                   const uint8_t col[3], const uint8_t out_col[3], int thick, float *used_px);

#endif /* WU_WU_TEXT_H */
