/* toon_actor — one character: its body, the rig roles the auto-rig implies, its poses, and its mouth.

   Split out of toon.c (item 27). The staging loop had grown to 764 lines and the size gate — the first gate in
   `make check` — refused to let anything after it run. The seam is the character: everything here answers "what is
   this body doing", and nothing here knows the shot list, the camera or the timeline. `toon.c` keeps the staging and
   passes the motion dial in, because the dial belongs to the film's look, not to the body. */
#ifndef TOON_ACTOR_H
#define TOON_ACTOR_H

#include "../src/wu_render.h"     /* Frame, Cam */
#include "../src/wu_mesh.h"       /* Mesh */
#include "../src/wu_cartoon.h"    /* Spring (head secondary, stepped by spring_step) */
#include "film_cast.h"            /* FilmCast, CastLook */

typedef struct {
    FilmCast *c;
    Mesh      mouth;
    Mesh      arm_mesh_l, arm_mesh_r;   /* separate meshes so a shoulder can hinge (arm_l/arm_r are rig bone ids) */
    Mesh      finger_prox, finger_dist; /* digit segments, drawn per hand by toon_grasp (curl against colliders) */
    Mesh      lid;        /* one eyelid, authored at the eye's centre and squashed to blink; drawn twice */
    Mesh      hull;       /* world-space copy of the posed body, extruded by ink_hull for the outline */
    float     now;        /* the film clock, stamped by toon_actor_pose -- the blink is a function of it */
    float     grasp;      /* pose grasp amount 0..1 from the shot record: intent curl, contact-clamped at draw */
    float     arm_pitch_l, arm_pitch_r;   /* drawn-arm pose drive (toon_actor_pose -> toon_actor_draw);
                                             0 = envelope sway only, as every pose before P_CARRY worked */
    float     arm_yaw_l, arm_yaw_r;
    /* pose crossfade + head secondary spring (toon_actor_pose): on a pose change the previous joint
       array is snapshotted and blended over 0.12 s; the head lags its primary through a spring-damper
       (w = 2pi*2.2 Hz, zeta 0.55) so cuts settle instead of popping. State is per-actor and fully
       initialised in toon_actor_new (det_gate: pattern-init builds must not leak). */
    float     prev_rot[24], prev_pit[24], prev_ap[4];
    int       last_pose, blend_on, spring_init;
    float     pose_t0, last_t;
    Spring    head_sy, head_sp;   /* head-lag springs (wu_cartoon spring_step): x lag angle, v velocity */
    float     anticip;            /* P_TALK anticipation 0..1 this frame: applied POST-spring in pose_finish (speech-rate hits must not be spring-filtered to invisibility) */
    float     blink_phase;
    float     s;          /* the scale the body was built at */
    float     gait_drop;  /* metres the planted-foot solver lowered the body this frame (0 = the sine walk is driving) */
    float     gait_phase; /* per-shot clip phase seed, so consecutive cuts do not land on the same footfall */
    float     gait_rate;  /* metres per second the mark travels; the clip plays at the rate that keeps the stance foot planted */
    int       gait_on;    /* 1 when gait_pose drove the legs this frame */
    float     mouth_jaw, mouth_round, mouth_wide;   /* viseme from the word track (film_viseme_at), set per frame
                                                       by the stage; jaw 1.0/round 0/wide 0 = neutral (the old
                                                       envelope-only mouth) — initialised in toon_actor_new */
    int       arm_l, arm_r, head, spine, leg_l, leg_r;
    int       knee_l, knee_r, ankle_l, ankle_r, elbow_l, elbow_r;   /* named-joint ids (classify in toon_actor.c) */
} Actor;

enum { P_STAND = 0, P_TALK, P_POINT, P_SHRUG, P_WALK, P_LEAN, P_LISTEN, P_CARRY, P_HOLD, P_SIT };

Actor *toon_actor_new(const CastLook *look, float scale);
/* Release the actor, its two meshes and its rigged body. */
void   toon_actor_free(Actor *a);
/* Apply a named pose at time t; `env` is the mouth envelope and `motion` the film's motion dial (WU_MOTION). */
/* speed is metres per second along the shot's path: the stride has to match the ground, or the feet skate. */
void   toon_actor_pose(Actor *a, int pose, float t, float env, float env1, float motion, float speed);  /* env1 = envelope 4f ahead (anticipation) */

/* Per-shot clip phase for the walking pose: without it every shot starts at clip time 0, so a sequence of cuts lands on
   the same footfall and reads as a stutter across the cut. */
void  toon_actor_gait_phase(Actor *a, float phase);
/* The world speed the mark is travelling at, in metres per second. The clip plays at exactly the rate that makes its
   stance foot travel backwards at that speed, so the planted foot stays planted on screen and not merely in body space.
   Zero or unset plays the clip at 1:1, which is right when nobody is translating the mark. */
void  toon_actor_gait_rate(Actor *a, float mps);
/* The drop the planted-foot solver applied, in metres, so the caller can lower the mark it draws at. Zero when the sine
   walk drove the pose (no named legs, or WU_TOON_GAIT=0). */
float toon_actor_gait_drop(const Actor *a);
int   toon_actor_gait_on(const Actor *a);
/* Draw the body, then the mouth in the same world transform. */
void   toon_actor_draw(Actor *a, Frame *fr, Cam *cam, V3 pos, float yaw, float open);
void   toon_actor_draw_s(Actor *a, Frame *fr, Cam *cam, V3 pos, float yaw, float open, float dscale);
float  toon_actor_shrink_scale(float t);   /* WU_SHRINK_TEST scream-shrink staging (1.0 when off) */
/* Two actors in one shot look at each other: 55% of the angle, clamped to 31 degrees, only inside 92 degrees of
   where each body already faces. */
void   toon_look_pair(Actor *a, V3 pa, float ayaw, Actor *b, V3 pb, float byaw);
/* Turn this actor's head by (yaw, pitch) on top of the pose it is already in. */
void   toon_actor_look(Actor *a, float add_yaw, float add_pitch);
/* Draw a device-pixel-constant outline around this actor. Call after toon_actor_draw, before shading. */
void   toon_actor_outline(Frame *fr, Cam *cam, Actor *a, V3 pos, float yaw, float width_px);
/* Is the mark (x, z) held by this lens: in front, inside the frame, figure 15-95% of frame height? `frac` gets the
   measured height fraction whether or not it holds. */
int    toon_framing_holds(const Cam *cam, float x, float z, float *frac);
/* A CLOSE-UP CROPS THE BODY ON PURPOSE. toon_framing_holds insists the figure is whole -- both feet and both shoulders
   inside -- which makes a close-up impossible at eye level: at 0.88 of the frame height the picture is 2.18 m of world
   and the figure is 2.08 m of it, so one end is always outside. Every shot in film2 therefore framed a whole body and
   the film had no coverage. This asks the question a close-up actually has to answer: is the HEAD inside, with margin. */
int    toon_head_framed(const Cam *cam, float x, float z);

#endif /* TOON_ACTOR_H */
