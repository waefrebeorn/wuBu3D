/* film_cast_priv.h -- the FilmCast layout, shared by the cast TUs (film_cast.c rig construction and
   film_cast_pose.c posing). It was defined inside film_cast.c until the pose cluster moved out; the
   pose TU then saw only the opaque typedef from film_cast.h. Nothing outside the cast module includes this. */
#ifndef FILM_CAST_PRIV_H
#define FILM_CAST_PRIV_H

#include "film_cast.h"
#include "../src/wu_mesh.h"
#include "../src/wu_skin.h"
#include "../src/wu_ik.h"

struct FilmCast {
    Mesh      body;        /* rest mesh, 36 quads */
    Mesh      posed;       /* same topology, vertices moved by skinning */
    Skeleton  sk;
    V3        rest[WU_SKIN_JOINTS];
    V3        posed_j[WU_SKIN_JOINTS];
    float     rot[WU_SKIN_JOINTS];      /* per-joint yaw about y, radians (forward/back swing) */
    float     pit[WU_SKIN_JOINTS];      /* per-joint pitch about x, radians (raise/lower) */
    float    *W;                       /* n_slots * bones */
    float    *mats;                    /* 16 * bones */
    float    *pos;                     /* 3 * n_slots */
    float    *outbuf;                  /* 3 * n_slots posed scratch, allocated once (was calloc per apply) */
    int       slots;
    V3        origin;
    float     scale;
    float     squash_y;    /* post-skin volume-preserving squash (1 = none), set by the gait */
    float     squash_xz;
    int       leg[2][4];   /* hip, knee, ankle, and the SOLE this module adds at the ankle — see cast_new */
    int       arm[2][3];   /* upper arm, lower arm, hand — the swing needs all three (see cast_arm_joints) */
};

#endif
