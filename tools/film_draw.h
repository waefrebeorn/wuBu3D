/* film_draw — draw one sub-frame of one shot at one camera, and hand back linear pixels.

This is the middle of the render, and it is the part that has to happen in this order for the picture to be right at all:

  1. the SET is built at the sub-frame's instant (its own props animate on `local`)
  2. the CAST is posed and drawn INTO that set, before shading, so the character is lit and shadowed by the same lights as
     the ground it stands on — drawn after shading it would be a sticker
  3. shade_pass runs once over both
  4. film_post_frame does the sRGB decode, glow, ACES and encode, with the exposure that was calibrated against the
     reference renders

`film_cut` held all of this inline. What the caller still owns is the timeline: which shot, which instant, which camera, and
whether the result goes straight out or into a shutter accumulator for a motion blur.

The sub-frame's own instant is passed in, not computed here: sub-frame timing is a shutter question (`shutter_time`), and
putting it here would give the blur a second place to be wrong.
*/
#ifndef FILM_DRAW_H
#define FILM_DRAW_H

#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_camera.h"
#include "../src/wu_sky.h"
#include "film_sets.h"
#include "film_cast.h"

typedef struct {
    const WuFilm *fl;
    const FilmShot *shot;        /* already carries the set override */
    int   shot_idx;              /* index into the film's shot list, for diagnostics (the shot pointer alone cannot say it) */
    FilmSets *sets;              /* build_set may cache geometry on first use, so not const */
    FilmCast *cast;              /* NULL: no character in frame */
    int cast_walk;               /* 1: the cast walks (it stands on its mark otherwise) */
    V3  stage;                   /* subject displacement from where the cast was BUILT; zero = its own mark */
    float local, dur;            /* the sub-frame's instant within the shot, and the shot's length */
    int   frame;                 /* quantised frame number, for the WU_VIS report only */
    const float *glow_gain;      /* 3 floats */
    float t;                     /* wall clock, for the cast's idle pose */
    int night;                   /* exterior lit as night */
    float expo;
    unsigned seed;               /* post's dither/noise seed */
    /* Out: what the shot's backdrop wrote this sub-frame (0 when the shot has none). The caller prints it once per
       shot, because a count that only exists in a render loop is a count nobody reads. */
    SkyStats *sky_st;
    /* THE SECOND BODY. NULL whenever the shot has no B mark with a pose on it, and every film that exists today has
       none -- so this is inert for them and cannot change a frame they draw. A two-hander fills cast2 with a body built
       from its own CastLook (a different shirt, hair, face) and a held pose (cast_pose_still), because two people in a
       shot have to be two people: the same look twice reads as a mirror, which is the defect this field exists to fix. */
    FilmCast *cast2;
    V3   stage2;
    float yaw2;
    int  pose2;                  /* 0 = nothing drawn */
    int  cast2_walk;             /* 1: the second body walks its own mark, like cast_walk */
} FilmDrawReq;

/* Draws into `f` and leaves linear pixels in `lin`. `cam` is the camera for this sub-frame. */
void film_draw_subframe(Frame *f, Cam *cam, const FilmDrawReq *r, float *lin, int w, int h);

#endif
