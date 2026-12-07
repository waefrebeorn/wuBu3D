/* toon_actor_pose.c - the poses, in their own translation unit.

   toon_actor.c builds the actor (meshes, look, free) and draws it; posing is a separate question —
   what the character is doing, as a function of time — and at 125 lines it was the difference between
   toon_actor.c being under the 600-line gate and over it once P_CARRY landed. The split is at the
   function seam: same code, same floats, one TU over. */

#include "toon_actor.h"
#include "film_gait.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* Poses. Every one of them is a function of time so nothing in the film is a still that got held. */
void toon_actor_pose(Actor *a, int pose, float t, float env, float motion, float speed)
{
    float s = a->s;
    a->now = t;
    cast_pose_clear(a->c);
    a->arm_pitch_l = a->arm_pitch_r = 0.0f;
    a->arm_yaw_l = a->arm_yaw_r = 0.0f;
    float sway = sinf(t * 1.7f) * motion;   /* the body moves at the same dial as the lens */
    float sway2 = sinf(t * 2.3f + 0.7f) * motion;
    float breathe = 0.018f * sinf(t * 1.1f);
    if (pose == P_TALK) {
        /* the mouth is separate; the body answers to the same envelope so the line reads as effort */
        float bob = 0.045f * sinf(t * 3.1f) * (0.4f + env);
        cast_joint_rotate(a->c, a->spine, breathe, -0.02f - bob * 0.5f);
        cast_joint_rotate(a->c, a->head, 0.03f * sway + 0.05f * sway2, 0.06f * env - bob + 0.02f * sway2);
        cast_joint_rotate(a->c, a->arm_l, 0.08f * sway, -0.16f - 0.10f * env);
        cast_joint_rotate(a->c, a->arm_r, -0.08f * sway, -0.30f - 0.22f * env);
        cast_joint_rotate(a->c, a->leg_l, 0.02f * sway, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.02f * sway, 0);
    } else if (pose == P_POINT) {
        /* the right arm comes up and across at the other character: yaw across, pitch up */
        float k = 0.55f + 0.45f * sinf(t * 1.4f);
        cast_joint_rotate(a->c, a->spine, 0.05f, -0.03f);
        cast_joint_rotate(a->c, a->head, 0.05f, 0.02f);
        cast_joint_rotate(a->c, a->arm_l, 0.06f * sway, -0.10f);
        /* pitch carries the gesture: a hanging arm rotated about the vertical is a twist, and a twist is invisible
           at 540x960 — the point read as standing still until this went to 1.30 rad of pitch. */
        cast_joint_rotate(a->c, a->arm_r, -0.22f * k, -1.30f * k);
        cast_joint_rotate(a->c, a->leg_l, 0.01f, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.01f, 0);
    } else if (pose == P_CARRY) {
        /* BOTH ARMS FORWARD AND UNDER, hands toward the centreline: the cradle a carried dog (or any
           carried thing) rests in — chest support and hindquarter support, the dog's spine level. The
           yaw signs mirror the shrug's outward pair; pitch carries the arms forward-down under the load. */
        float settle = 0.03f * sinf(t * 1.1f);
        cast_joint_rotate(a->c, a->spine, 0.04f, 0.0f);
        cast_joint_rotate(a->c, a->arm_l, -0.28f, -0.95f + settle);
        cast_joint_rotate(a->c, a->arm_r, 0.28f, -0.95f - settle);
        /* the DRAWN arms (arm_mesh_l/r) do not read cast joints — they ride envelope sway in the draw —
           so the cradle also sets their pose drive or the sleeves hang at the sides under a bent body */
        a->arm_pitch_l = -0.95f + settle;  a->arm_yaw_l = 0.28f;
        a->arm_pitch_r = -0.95f - settle;  a->arm_yaw_r = -0.28f;
        cast_joint_rotate(a->c, a->leg_l, 0.01f, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.01f, 0);
    } else if (pose == P_SHRUG) {
        float k = 0.6f + 0.4f * sinf(t * 1.1f);
        cast_joint_rotate(a->c, a->spine, breathe, -0.05f * k);
        cast_joint_rotate(a->c, a->head, 0.0f, 0.12f * k);
        cast_joint_rotate(a->c, a->arm_l, 0.20f * k, -0.85f * k);
        cast_joint_rotate(a->c, a->arm_r, -0.20f * k, -0.85f * k);
    } else if (pose == P_WALK) {
        /* THE PLANTED-FOOT WALK, WHICH THE TOON PIPELINE COULD NOT REACH. `gait_pose` (film_gait.c) samples a keyed clip
           and folds the knee with `ik2` so the stance foot stays where it is; its gate measures the skate in millimetres
           and it has a control build that prints what the FK-only sine below costs. It was wired only into film_draw.c,
           which the TOON films do not link -- so every produced film walked on the sine, hip only, no planted foot. The
           rig is the same FilmCast, so the good walk was one call away the whole time. */
        a->gait_on = 0;
        a->gait_drop = 0.0f;
        {
            static int gait_enable = -1;
            if (gait_enable < 0) { const char *e = getenv("WU_TOON_GAIT"); gait_enable = (e && e[0] == '1') ? 1 : 0;  /* DEFAULT OFF: measured, the solver works and the SHOE detaches
                                                          from the ankle -- see the ledger entry. WU_TOON_GAIT=1 to watch it. */ }
            GaitFrame gf;
            /* MATCH THE CLIP RATE TO THE MARK. gait_speed() is the rate the stance foot travels back in body space; the
               mark moves at gait_rate m/s in world space. Playing the clip at 1:1 while the mark moves at any other speed
               skates the planted foot across the floor -- the exact artefact the solver exists to remove. */
            const float gs = gait_speed();
            float tt = t;
            if (a->gait_rate > 0.01f && gs > 0.01f) tt = t * (a->gait_rate / gs);
            if (gait_enable && gait_pose_phased(a->c, tt, a->gait_phase, &gf) > 0) {
                if (getenv("WU_GAITDBG2"))
                    fprintf(stderr, "gaitrate mps %.3f gait_speed %.3f clip_t %.3f\n", (double)a->gait_rate, (double)gs, (double)tt);
                a->gait_on = 1;
                a->gait_drop = gf.drop;
                if (getenv("WU_GAITDBG2"))
                    fprintf(stderr, "gait2 t %.3f drop %.3f advance %.3f miss %.3f/%.3f footL z%.3f y%.3f footR z%.3f y%.3f\n",
                            (double)t, (double)gf.drop, (double)gf.advance, (double)gf.miss[0], (double)gf.miss[1],
                            (double)gf.foot[0][0], (double)gf.foot[0][1], (double)gf.foot[1][0], (double)gf.foot[1][1]);
                return;   /* the solver posed every joint it owns, arms included */
            }
        }
        /* cast_joint_rotate(c, i, YAW, PITCH). The swing was being passed as yaw, and a leg rotated about the
           vertical axis is a leg twisted in place -- invisible in a front view, which is most of the film. The same
           mistake is documented two poses above for the pointing arm, and I repeated it here: 0.55 rad of "gait"
           that could not be seen. The stride belongs in pitch. */
        /* THE STRIDE HAS TO MATCH THE GROUND. This was t * 5.6 for every shot, so a figure crossing 4 m in 2 s
           (2 m/s) and one crossing 0.4 m in 2 s (0.2 m/s) took the same number of steps: one skated, the other
           marched on the spot. A cycle covers about 1.3 m of ground, so the rate is 4.83 * speed rad/s. */
        float rate = (speed > 0.15f) ? (2.0f * 3.14159265f * speed / 1.30f) : 5.6f;
        float ph = t * rate;
        float sw = 0.55f * sinf(ph);
        /* HIP ONLY -- the chain rotation was a REGRESSION. Joint rotations accumulate down the leg, so applying the same
           0.55 rad to hip, knee and foot bent the leg through 1.65 rad and folded it up inside the body: rendered, he
           has no legs at all in the walk shot. One joint, one swing. The shoe that then lags behind is a weighting
           problem and is still open in the ledger. */
        cast_joint_rotate(a->c, a->leg_l, 0.0f, sw);
        cast_joint_rotate(a->c, a->leg_r, 0.0f, -sw);
        cast_joint_rotate(a->c, a->arm_l, -0.10f, -0.40f * sinf(ph) - 0.10f);
        cast_joint_rotate(a->c, a->arm_r, 0.10f, 0.40f * sinf(ph) - 0.10f);
        cast_joint_rotate(a->c, a->spine, 0.03f * sinf(ph * 2.0f), -0.03f);
        cast_joint_rotate(a->c, a->head, 0.02f * sinf(ph), 0.02f);
    } else if (pose == P_LEAN) {
        /* leaning back away from the other one — the whole torso, which the spine joint carries */
        cast_joint_rotate(a->c, a->spine, 0.02f * sway, 0.20f);
        cast_joint_rotate(a->c, a->head, 0.02f * sway, -0.10f);
        cast_joint_rotate(a->c, a->arm_l, 0.12f, -0.05f);
        cast_joint_rotate(a->c, a->arm_r, -0.12f, -0.05f);
    } else if (pose == P_LISTEN) {
        cast_joint_rotate(a->c, a->spine, breathe * 0.5f, -0.02f);
        cast_joint_rotate(a->c, a->head, 0.06f * sway, 0.05f);
        cast_joint_rotate(a->c, a->arm_l, 0.03f * sway, -0.03f);
        cast_joint_rotate(a->c, a->arm_r, -0.03f * sway, -0.03f);
    } else {
        cast_joint_rotate(a->c, a->spine, breathe, -0.01f);
        cast_joint_rotate(a->c, a->head, 0.05f * sway, 0.01f);
        cast_joint_rotate(a->c, a->arm_l, 0.12f * sway, -0.06f);
        cast_joint_rotate(a->c, a->arm_r, -0.12f * sway, -0.06f);
    }
    (void)s;
    cast_apply_pose(a->c);
    if (getenv("WU_DUMP_POSE"))
        fprintf(stderr, "pose=%d t=%.3f arm_l=%d arm_r=%d spine=%d head=%d\n",
                pose, t, a->arm_l, a->arm_r, a->spine, a->head);
}
