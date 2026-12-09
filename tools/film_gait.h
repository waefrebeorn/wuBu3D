/* film_gait — the walk: a clip from `wu_anim` and a stance from `wu_ik`, on the same body `film_cast` rigs.

   The cast could hold a pose and not keep one on the ground. `wu_anim` (6 API) and `wu_ik` (3) had never had a
   production caller, with the recorded reason "no skeleton to pose"; item 18 gave them one.

   The division of labour is the point:

     * the CLIP is the motion. One leg's cycle — where the foot is, how high it lifts — plus the arm swing and the
       body height that go with it, keyed by hand and sampled by absolute time.
     * the SOLVER is what keeps the foot planted. `ik2` places the ankle at the clip's keyframe and folds the knee
       to get there, so the stance is a planted foot instead of a leg swinging from the hip.

   A walk where the legs merely swing is the classic foot-skate: the foot traces an arc, so the character slides
   forward while the shoe slides back. The gate measures that in millimetres, and the FK-only control build prints
   what it costs.
*/
#ifndef FILM_GAIT_H
#define FILM_GAIT_H

#include "film_cast.h"
#include "../src/wu_anim.h"

/* What one instant of the walk is, as measured from the posed joints rather than from the constants — a caller that
   prints `drop` is printing what the body did, not what the clip asked for. */
typedef struct {
    V3    body;              /* shift to draw the authored body at: (0, -drop, +advance) */
    float advance;           /* metres travelled along +z since t = 0 */
    float drop;              /* metres the body sits below its standing height */
    float knee[2];           /* knee bend per side, radians, 0 = straight, measured on the pose */
    float arm;               /* the clip's arm channel this instant (side-0 shoulder pitch, cast-rig sign) */
    float squash_y;          /* secondary-motion squash/stretch pair applied post-skin (1 = none) */
    float squash_xz;
    float miss[2];           /* how far each ankle missed its IK target, metres */
    float foot[2][2];        /* world (z, y) of each ankle: the two numbers a skate shows up in */
} GaitFrame;

/* The walk, as a `wu_anim` clip: length 1.2 s, looping, four channels (foot_z, foot_lift, body_y, arm). Four is
   wu_anim's MAX_CH and it is enough: the second leg is this curve half a cycle out of phase, because a walk is
   symmetric and a second hand-authored curve would be a second thing to drift. */
const Clip *gait_walk_clip(void);

/* The clip's own numbers, so a caller does not restate them: cycle length in seconds and ground speed in m/s
   (the stride the stance covers divided by the time the stance takes). */
float gait_cycle(void);
float gait_speed(void);
/* Seconds between footfalls, derived from the walk clip's stance, so sound can share the leg's clock. */
float gait_step_time(void);

/* Pose the body at time t and fill `out` (may be NULL when only the pose is wanted). The body's own `body` field
   is the SHIFT to draw it at, not a world position: the cast's mesh is authored where the shot put it, so a walk is
   a delta and the same delta goes to the shadow pass. Returns the number of joints the gait drove, or 0 when the
   rig has no named legs. */
int gait_pose(FilmCast *c, float t, GaitFrame *out);

/* The same walk with the CLIP sampled at `t + phase` while the body still advances from `t`.
 *
 * WHY: cut_local_at() already makes gait time per-shot, so a cut cannot "jump the cycle" -- that ledger entry was wrong.
 * The real artifact is the opposite one: every shot starts at clip time 0, so two cuts of a walking actor land on the
 * SAME footfall, which reads as a stutter across a sequence of shots. A per-shot phase fixes it, and the phase must move
 * the joints only: `advance` has to stay a function of t or the body teleports at every cut. */
int gait_pose_phased(FilmCast *c, float t, float phase, GaitFrame *out);

#endif /* FILM_GAIT_H */
