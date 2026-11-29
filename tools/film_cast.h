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

#include "../src/wu_mesh.h"   /* Mesh, for the accessor below */

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"

/* What makes one character read as that character in these films: hair mass, face, and clothing colour. The body is the
   same six boxes for everyone (as in the references, where every character shares one body type). */
typedef struct {
    unsigned char shirt[3], pants[3], hair[3], skin[3];
    int hair_style;      /* 0 = none, 1 = curly mass (the protagonist), 2 = flat cap of hair */
    int face;            /* 0 = blank, 1 = eyes and a static mouth, 2 = eyes only (the animator draws the mouth) */
} CastLook;

void cast_look_default(CastLook *l);

typedef struct FilmCast FilmCast;

/* Build at an origin in metres, facing +z, one metre tall subject at scale 1.0. NULL when the rig fails. */
FilmCast *cast_new(V3 origin, float scale);
FilmCast *cast_new_look(V3 origin, float scale, const CastLook *look);
void      cast_free(FilmCast *);

/* Idle pose at time t: arms swing about the shoulder, head turns slightly. Returns the number of joints moved. */
int  cast_pose_idle(FilmCast *c, float t);

/* Draw the posed body. Uses the deferred raster path, so lighting and shadows treat it like any other mesh. */
int cast_draw(FilmCast *c, Frame *f, Cam *cam);

/* The skinned, posed body in world space — what the shadow pass needs so the character casts instead of floating. */
const Mesh *cast_mesh(const FilmCast *c);

/* Silhouette measurement — the object-ID technique, not a colour test.

   The standard way to measure how much of frame an object covers is an ID/mask pass: render the object flat into its own
   buffer and count it. Colour thresholds were tried first and failed here for a concrete reason: the sign's red board and
   the character's orange hair overlap in RGB, so "orange pixels" measured the set. This renders the posed body into a
   scratch frame, clears it to the far sentinel, and reads the depth buffer — anything nearer than far is the character,
   whatever colour it happens to be.

   Fills top/bottom row and coverage in pixels. Returns 0 when there is nothing on screen. */
int cast_silhouette(FilmCast *c, Cam *cam, int w, int h,
                    int *top, int *bottom, long *pixels, float *frac_h);

/* Read-back for tests: how many joints the rig found, and how far the hands moved between rest and the current pose. */
int   cast_joints(const FilmCast *c);
float cast_hand_lift(const FilmCast *c);

/* ---- choreography ---------------------------------------------------------------------------------

   The canned idle is not enough for a cartoon: a character has to point at the other one, lean back,
   nod on the stressed word, walk. The caller owns the pose — these read/write the rig, then
   cast_apply_pose() rebuilds the skinned mesh. The weights never leave this module. */

int   cast_joint_count(const FilmCast *c);
int   cast_joint_rest(const FilmCast *c, int i, V3 *rest, int *parent);
int   cast_joint_now(const FilmCast *c, int i, V3 *pos);      /* posed position, after apply */
void  cast_pose_clear(FilmCast *c);
void  cast_joint_rotate(FilmCast *c, int i, float yaw, float pitch);
void  cast_apply_pose(FilmCast *c);

/* Draw the posed body at a world position and a yaw about y. The mesh is authored around the origin, so
   this is what puts two characters in one room without rebuilding either of them. */
int   cast_draw_at(FilmCast *c, Frame *f, Cam *cam, V3 pos, float yaw);

/* The scale the body was built at — mouth offsets and joint classification are in these units. */
float cast_scale(const FilmCast *c);

#endif /* FILM_CAST_H */
