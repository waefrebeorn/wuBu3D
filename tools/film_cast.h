/* film_cast — one blocky character, rigged by the engine and posed by the engine.

   `wu_skin`, `wu_anim` and `wu_ik` have been dormant since they were written, with the recorded reason "no characters".
   This is the character: a six-box body in the references' proportions, auto-rigged by `skin_autorig`, weighted by
   distance to the bone segments, posed with forward kinematics down the hierarchy, skinned with `skin_lbs`, and drawn
   through the same deferred path every other mesh uses.

   Opaque handle: callers never touch the mesh, the weights or the joint arrays, and cannot accidentally draw an
   unposed body.
*/
#ifndef FILM_CAST_H
#define FILM_CAST_H

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"

typedef struct FilmCast FilmCast;

/* Build at an origin in metres, facing +z, one metre tall subject at scale 1.0. NULL when the rig fails. */
FilmCast *cast_new(V3 origin, float scale);
void      cast_free(FilmCast *);

/* Idle pose at time t: arms swing about the shoulder, head turns slightly. Returns the number of joints moved. */
int  cast_pose_idle(FilmCast *c, float t);

/* Draw the posed body. Uses the deferred raster path, so lighting and shadows treat it like any other mesh. */
int  cast_draw(FilmCast *c, Frame *f, Cam *cam);

/* Read-back for tests: how many joints the rig found, and how far the hands moved between rest and the current pose. */
int   cast_joints(const FilmCast *c);
float cast_hand_lift(const FilmCast *c);

#endif /* FILM_CAST_H */
