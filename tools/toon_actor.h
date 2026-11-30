/* toon_actor — one character: its body, the rig roles the auto-rig implies, its poses, and its mouth.

   Split out of toon.c (item 27). The staging loop had grown to 764 lines and the size gate — the first gate in
   `make check` — refused to let anything after it run. The seam is the character: everything here answers "what is
   this body doing", and nothing here knows the shot list, the camera or the timeline. `toon.c` keeps the staging and
   passes the motion dial in, because the dial belongs to the film's look, not to the body. */
#ifndef TOON_ACTOR_H
#define TOON_ACTOR_H

#include "../src/wu_render.h"     /* Frame, Cam */
#include "../src/wu_mesh.h"       /* Mesh */
#include "film_cast.h"            /* FilmCast, CastLook */

typedef struct {
    FilmCast *c;
    Mesh      mouth;
    float     s;          /* the scale the body was built at */
    int       arm_l, arm_r, head, spine, leg_l, leg_r;
} Actor;

enum { P_STAND = 0, P_TALK, P_POINT, P_SHRUG, P_WALK, P_LEAN, P_LISTEN };

Actor *toon_actor_new(const CastLook *look, float scale);
/* Apply a named pose at time t; `env` is the mouth envelope and `motion` the film's motion dial (WU_MOTION). */
void   toon_actor_pose(Actor *a, int pose, float t, float env, float motion);
/* Draw the body, then the mouth in the same world transform. */
void   toon_actor_draw(Actor *a, Frame *fr, Cam *cam, V3 pos, float yaw, float open);

#endif /* TOON_ACTOR_H */
