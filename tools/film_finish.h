/* film_finish — everything applied to the image AFTER the scene is shaded.

There is a real order here and every step of it cost a render to learn:

  focus    First, ahead of every step that looks at a neighbour. Depth of field is not post — it is what the lens did —
           so it lands before FXAA hunts for edges (a defocused edge is a wide soft ramp, and sharpening its shoulder is
           the double-edge the step exists to avoid) and long before the caption, which is type laid on a finished
           picture and must stay crisp. Compiled out by -DWU_FILM_NO_DOF in the control `make dof_gate` builds.
  dust     Scene, not post. Splatted BEFORE anti-aliasing so the discs get the same edge treatment as geometry, and stepped
           once per DRAWN frame so a ten-sub-sample blur does not advance the particle system ten times.
  aa       One FXAA pass at 0.12.
  grade    `--ref` mean match, then the LUT. The mean match is skipped when the plate was drawn in a set other than the one
           the profile was measured on: set to magenta, the first woodland sequence matched a blue-sky plate to a warm
           interior's mean and the sky came out purple with a pink shirt. A mean match across different sets is a colour
           cast, not a grade.
  caption  Last, from the film's own track asked for by wall-clock time. A sentence running across a cut is the format's
           signature and cannot be expressed as a property of a shot. Drawn after the grade so the grade does not tint the
           white type.

`film_cut` used to hold all of this inside its frame loop, which meant the only test of the order was to render a film and
look at it. It is one function now, with one precondition: the Frame must already be shaded.
*/
#ifndef FILM_FINISH_H
#define FILM_FINISH_H

#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_particles.h"
#include "../src/wu_lut.h"
#include "../src/wu_camera.h"
#include "../src/wu_dof.h"
#include "film_light.h"

typedef struct {
    const WuFilm *fl;
    float t;                    /* wall clock: captions are asked for by time, like the picture */
    Cam *cam;                   /* for dust projection; NULL means no dust ... */
    ParticleSystem *dust;       /* ... and this NULL means the same */
    int fps;
    /* colour match: skipped unless ref is set AND the plate was drawn in the set the profile measures */
    int ref;
    int set_frame, set_own, set_override;
    const unsigned char *tgt;   /* the reference mean to match, already resolved by the caller */
    Lut3D *lut;
    float grade;
    const FilmShot *shot;       /* the frame's shot: its focus drives the pass; NULL = nothing to focus with */
    DofStats *dof_st;           /* out: what the pass did, printed once per shot by the caller; NULL = do not report */
} FilmFinishReq;

/* Finishes `f` in place. Returns the number of dust pixels splatted (0 when there is no dust). */
int film_finish_frame(Frame *f, const FilmFinishReq *r);

/* SSAA box downscale: mean of each SS x SS block of src (src_stride wide) into dst's W x H.
   Split out of toon_stage.c by the size gate; four samples per output pixel at SS=2, no kernel. */
void film_ssaa_box(Frame *dst, const Frame *src, int W, int H, int SS, int src_stride);

#endif
