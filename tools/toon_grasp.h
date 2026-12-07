/* toon_grasp — fingers that feel what they touch.

   The cast's drawing hand was a mitt: one rounded box at the sleeve end, no digits, so a hand near a prop
   could only intersect it or float beside it (the gap AutoPose 2.5's finger-and-grasp update demos in
   Blender: move the hand, the fingers curl and stop at the surface). This module adds the digits to the
   arm-local hand and solves their curl against world-space colliders:

     - five digits per hand (four fingers + thumb), two segments each, authored in arm space at the mitt's
       end edge so they inherit the shoulder swing by construction, exactly as the mitt does;
     - a signed-distance field per collider kind (sphere, yawed box, cone, torus), and a curl solver:
       for each digit it finds the smallest/largest joint-1 curl whose sampled segment points keep
       clearance >= -1.5 mm from every collider — wrapping into a surface curls until contact,
       resting on a surface curls only enough to stop penetrating it (the two regimes are told apart by
       the sign of the clearance slope, measured, not assumed);
     - a small per-frame collider registry, cleared by toon_stage_frame before the set is built and
       filled by sets that own graspable props (rail: signal head, bench seat, lamp post). Empty
       registry = open hands, so no film changes unless a set registers its props.

   WU_NO_GRASP=1 forces every curl to zero (the A/B control). WU_GRASP_DEBUG prints the solved curls. */
#ifndef TOON_GRASP_H
#define TOON_GRASP_H

#include "../src/wu_frame.h"   /* Frame, Cam */
#include "../src/wu_math.h"
#include "../src/wu_mesh.h"    /* Mesh */

typedef enum { GRASP_SPHERE = 0, GRASP_BOX, GRASP_CONE, GRASP_TORUS } GraspKind;

typedef struct {
    GraspKind kind;
    V3 c;          /* centre (cone: base centre; apex at c + (0, r2, 0)) */
    V3 half;       /* BOX: half extents */
    float r1;      /* SPHERE radius / CONE base radius / TORUS ring radius */
    float r2;      /* CONE height / TORUS tube radius */
    float yaw;     /* BOX only: rotation about Y */
} GraspCollider;

/* Signed distance to a collider surface: negative inside, positive outside, metres. */
float grasp_sdf(const GraspCollider *col, V3 p);

/* The per-frame registry. grasp_clear() at frame start; sets register what a hand can touch. */
void grasp_clear(void);
void grasp_add(const GraspCollider *col);
int grasp_count(void);
const GraspCollider *grasp_colliders(void);

/* Segment meshes for one actor's digits, authored extending -Y from their joint origins at scale s,
   in the mitt's skin tone. Proximal length GRASP_LEN1*s, distal GRASP_LEN2*s (before per-digit scale). */
#define GRASP_LEN1 0.052f
#define GRASP_LEN2 0.044f
void grasp_build_segments(Mesh *prox, Mesh *dist, float s, uint8_t r, uint8_t g, uint8_t b);

/* Solve joint-1 curl (radians) for one digit. handM maps arm-local to world exactly as the draw uses it;
   knuckle is the digit's arm-local joint origin; thumb_yaw pre-rotates the digit plane (0 for fingers).
   Joint 2 rides at GRASP_JOINT2_RATIO x joint 1 in both the solve and the draw — one synergy, so the
   number the solver clears is the pose the frame draws. */
#define GRASP_JOINT2_RATIO 1.35f
#define GRASP_MAX_CURL 1.45f
float grasp_solve_curl(const GraspCollider *cols, int ncols, M4 handM, V3 knuckle, float thumb_yaw,
                       float len_scale, float radius);

/* Pose-driven variant (the autograsp blend: open->closed by amount, stopped by the surface). amount<=0
   defers to the contact solver above; amount>0 curls toward amount*GRASP_POSE_CURL but never past the
   contact boundary the solver measured — wrapping stops at first contact, resting stops at the smallest
   feasible curl, and a final clearance check falls the answer back to the contact curl if the intent
   would penetrate. Free air curls to the intent, which is how a hand holds something staging put there
   without a registered collider. */
#define GRASP_POSE_CURL 1.15f
float grasp_solve_curl_pose(const GraspCollider *cols, int ncols, M4 handM, V3 knuckle, float thumb_yaw,
                            float len_scale, float radius, float amount);

/* Draw one hand's five digits under the arm matrix handM (side sd: -1 left, +1 right), solving each
   digit's curl against the registry with the pose intent amount (0..1; WU_GRASP_POSE overrides when set).
   Knuckle positions are arm-local at actor scale s. */
void grasp_draw_hand(Frame *fr, Cam *cam, const Mesh *prox, const Mesh *dist, M4 handM, int sd, float s,
                     float intent);

#endif /* TOON_GRASP_H */
