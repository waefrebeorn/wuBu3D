/* film_cast_body.h - the figure, in its own translation unit.

film_cast.c grew past the 600-line gate as the model was retuned against references: the hair styles, the mood
system on the face and the plaid cloth front are all geometry, and none of them touch the skeleton, the skinning
or the posing the rest of that file is about. So the geometry is here and film_cast.c keeps the rig.

The one entry point is the whole build: cast_new calls it once, on a Mesh and a CastLook it already owns. The
builders stay static, because a caller that can push half a torso is a caller that will.
*/
#ifndef FILM_CAST_BODY_H
#define FILM_CAST_BODY_H

#include "film_cast.h"
#include "../src/wu_mesh.h"

/* Fill m with the whole figure at origin o and scale s: legs, torso, arms, head, hair, face. */
void cast_build_body(Mesh *m, V3 o, float s, const CastLook *look);
void mk_torso(Mesh *m, V3 c, V3 half, const unsigned char *col, int mix);   /* defined here, called from film_cast_torso.c */
void cast_build_torso_arms(Mesh *m, V3 o, float u, float hd, float hy, float tst, const CastLook *look);

#endif
