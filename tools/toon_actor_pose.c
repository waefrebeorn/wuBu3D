/* toon_actor_pose.c - the poses, in their own translation unit.

   toon_actor.c builds the actor (meshes, look, free) and draws it; posing is a separate question —
   what the character is doing, as a function of time — and at 125 lines it was the difference between
   toon_actor.c being under the 600-line gate and over it once P_CARRY landed. The split is at the
   function seam: same code, same floats, one TU over. */

#include "toon_actor.h"
#include "film_gait.h"

/* Crossfade snapshot capacity: must not exceed the prev_* arrays in toon_actor.h [24]. */
#define POSE_BLEND_NJ  24
/* P_HOLD's raised-arm pitch (radians): written to both the joint and the arm drive. */
#define HOLD_ARM_PITCH (-0.55f)
#define POSE_PI 3.14159265f /* gait phase pi: stride rate + opposite-side offsets */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* SECONDARY + CROSSFADE FINISH (slice 3). Every pose branch computes primary joint values; this
   pass (a) lags the HEAD through a spring-damper toward its primary (w=2pi*2.2, zeta=0.55: the researched
   underdamped follow-through — secondary motion follows primary and never changes its goals), and
   (b) crossfades the whole joint array from the previous pose's snapshot over 0.12 s smoothstep on a
   pose change (short transitions only — long blends read robotic). Integration uses dt between pose
   calls; out-of-order or jumpy calls (solver probes, range renders) resync instead of integrating.
   The detached look pair (toon_actor_look) runs after posing and adds on top, so it is not lagged. */
static void pose_finish(Actor *a, float t)
{
    float hy = 0.0f, hp = 0.0f;
    cast_joint_rotation(a->c, a->head, &hy, &hp);
    float dt = t - a->last_t;
    if (!a->spring_init || dt <= 0.0f || dt > 0.25f) {
        a->head_sy = (Spring){ .x = hy, .v = 0.0f, .target = hy, .stiff = 0.0f, .damp = 0.0f };
        a->head_sp = (Spring){ .x = hp, .v = 0.0f, .target = hp, .stiff = 0.0f, .damp = 0.0f };
        a->spring_init = 1;
    } else {
        /* the head-lag spring IS wu_cartoon's spring_step (stiff = w^2, damp = 2*zeta*w,
           semi-implicit Euler) -- it was a hand-rolled copy of the same integrator; fold it
           onto the shared vocabulary so the two cannot drift. Same substepping (h <= ~0.0083). */
        const float w = 13.82f, z = 0.55f;
        a->head_sy.target = hy; a->head_sy.stiff = w * w; a->head_sy.damp = 2.0f * z * w;
        a->head_sp.target = hp; a->head_sp.stiff = w * w; a->head_sp.damp = 2.0f * z * w;
        int n = (int)(dt / 0.0083f) + 1;
        if (n > 8) n = 8;
        float h = dt / (float)n;
        for (int i = 0; i < n; ++i) {
            spring_step(&a->head_sy, h);
            spring_step(&a->head_sp, h);
        }
    }
    cast_joint_rotate(a->c, a->head, a->head_sy.x, a->head_sp.x - 0.16f * a->anticip);   /* post-spring anticipation 0.06->0.09 (env now smoothed, safe to push) */   /* post-spring anticipation (see Actor.anticip) */
    if (a->blend_on) {
        float u = (t - a->pose_t0) / 0.12f;
        if (u >= 1.0f || u < 0.0f) {
            a->blend_on = 0;
        } else {
            u = u * u * (3.0f - 2.0f * u);
            float cy[POSE_BLEND_NJ], cp[POSE_BLEND_NJ];
            int nj = cast_joint_count(a->c);
            if (nj > POSE_BLEND_NJ) nj = POSE_BLEND_NJ;
            cast_values(a->c, cy, cp);
            for (int i = 0; i < nj; ++i) {
                cy[i] = a->prev_rot[i] + (cy[i] - a->prev_rot[i]) * u;
                cp[i] = a->prev_pit[i] + (cp[i] - a->prev_pit[i]) * u;
            }
            cast_set_values(a->c, cy, cp);
            a->arm_pitch_l = a->prev_ap[0] + (a->arm_pitch_l - a->prev_ap[0]) * u;
            a->arm_pitch_r = a->prev_ap[1] + (a->arm_pitch_r - a->prev_ap[1]) * u;
            a->arm_yaw_l = a->prev_ap[2] + (a->arm_yaw_l - a->prev_ap[2]) * u;
            a->arm_yaw_r = a->prev_ap[3] + (a->arm_yaw_r - a->prev_ap[3]) * u;
        }
    }
    a->last_t = t;
}

/* Poses. Every one of them is a function of time so nothing in the film is a still that got held. */
void toon_actor_pose(Actor *a, int pose, float t, float env, float env1, float motion, float speed)
{
    a->anticip = 0.0f;   /* poses that anticipate (P_TALK) set it below; pose_finish applies it post-spring */
    float s = a->s;
    a->now = t;
    if (pose != a->last_pose) {
        if (a->last_pose >= 0) {
            /* snapshot the outgoing pose BEFORE the clear wipes it (crossfade source) */
            float cy[POSE_BLEND_NJ], cp[POSE_BLEND_NJ];
            int nj = cast_joint_count(a->c);
            if (nj > POSE_BLEND_NJ) nj = POSE_BLEND_NJ;
            cast_values(a->c, cy, cp);
            for (int i = 0; i < nj; ++i) { a->prev_rot[i] = cy[i]; a->prev_pit[i] = cp[i]; }
            a->prev_ap[0] = a->arm_pitch_l; a->prev_ap[1] = a->arm_pitch_r;
            a->prev_ap[2] = a->arm_yaw_l;   a->prev_ap[3] = a->arm_yaw_r;
            a->pose_t0 = t;
            a->blend_on = 1;
            a->spring_init = 0;   /* head spring resyncs to the new primary, then settles */
        }
        a->last_pose = pose;
    }
    cast_pose_clear(a->c);
    a->arm_pitch_l = a->arm_pitch_r = 0.0f;
    a->arm_yaw_l = a->arm_yaw_r = 0.0f;
    a->gait_drop = 0.0f;
    a->gait_on = 0;
    float tt = t + cast_breath_phase(a->c) * 3.4f;   /* per-cast phase: A and B never sway/breathe in unison */
    float sway = sinf(tt * 1.7f) * motion;   /* the body moves at the same dial as the lens */
    float sway2 = sinf(tt * 2.3f + 0.7f) * motion;
    float breathe = (cast_breath01(a->c, t) - 0.38f) * 0.065f;   /* was 0.045: breath was subpixel at MCU scale (statue reads) */   /* asymmetric breath (inhale/hold/exhale/pause), not a sine */
    if (pose == P_TALK) {
        /* the mouth is separate; the body answers to the same envelope so the line reads as effort */
        float bob = 0.14f * sinf(t * 3.1f) * (0.4f + env);   /* heads bobbing sell lip-sync (researched); 0.065 was subpixel */   /* was 0.045 */
        /* ANTICIPATION (researched lane practice: a preparatory move ~4f before the hit, ~15% reversed):
           when the envelope is about to rise, the head/spine pull BACK first; the pull releases as the
           syllable lands, so the hit reads as thrust, not drift. Zero when the line is not rising. */
        float anticip = (env1 - env) * 3.0f; anticip = anticip < 0.0f ? 0.0f : (anticip > 1.0f ? 1.0f : anticip); a->anticip = anticip;
        cast_joint_rotate(a->c, a->spine, breathe, -0.02f - bob * 0.5f - 0.03f * anticip);
        cast_joint_rotate(a->c, a->head, 0.03f * sway + 0.05f * sway2, 0.22f * env - bob + 0.02f * sway2 - 0.06f * anticip);   /* env pitch gain 0.06->0.10: head was statue-frozen at MCU scale */
        cast_joint_rotate(a->c, a->arm_l, 0.08f * sway, -0.16f - 0.10f * env);
        cast_joint_rotate(a->c, a->arm_r, -0.08f * sway, -0.30f - 0.22f * env);
        /* the drawn sleeves take the same pitches (slice 4: gestures reach the meshes the lens sees) */
        a->arm_pitch_l = -0.16f - 0.10f * env;
        a->arm_pitch_r = -0.30f - 0.22f * env;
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
        a->arm_pitch_l = -0.10f;
        a->arm_pitch_r = -1.30f * k;  a->arm_yaw_r = -0.22f * k;
        cast_joint_rotate(a->c, a->leg_l, 0.01f, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.01f, 0);
    } else if (pose == P_HOLD) {
        /* ONE HAND UP HOLDING A FLAT CARD (extension/lateral grip: thumb opposed on the front
           face, fingers behind). Static by design — this pose exists for insert shots where the
           prop, not the gesture, carries the beat, so no oscillation. The right arm pitches
           forward-up to chest-face height; the hand lands in front of the torso front surface,
           which is where the poster staging puts the card (toon_props, measured). */
        cast_joint_rotate(a->c, a->spine, 0.03f, -0.02f);
        cast_joint_rotate(a->c, a->head, 0.04f, 0.01f);
        cast_joint_rotate(a->c, a->arm_l, 0.05f * sway, -0.12f);
        cast_joint_rotate(a->c, a->arm_r, -0.10f, HOLD_ARM_PITCH);
        a->arm_pitch_l = -0.12f;
        a->arm_pitch_r = HOLD_ARM_PITCH; a->arm_yaw_r = -0.10f;
        cast_joint_rotate(a->c, a->leg_l, 0.01f, 0);
        cast_joint_rotate(a->c, a->leg_r, -0.01f, 0);
    } else if (pose == P_SIT) {
        /* SEATED, FEET DANGLING (90-90-90 rule: hips ~90 deg flexion, knees ~90 deg, research):
           thighs forward horizontal, shins hanging down, toes pointed slightly down. Built for
           the boots insert — the seat height comes from the shot's sit_on root raise (props). */
        cast_joint_rotate(a->c, a->spine, 0.05f, -0.06f);
        cast_joint_rotate(a->c, a->head, 0.10f, 0.04f);
        cast_joint_rotate(a->c, a->arm_l, 0.04f * sway, -0.35f);
        cast_joint_rotate(a->c, a->arm_r, -0.04f * sway, -0.35f);
        if (a->elbow_l >= 0) cast_joint_rotate(a->c, a->elbow_l, 0.0f, -0.55f);
        if (a->elbow_r >= 0) cast_joint_rotate(a->c, a->elbow_r, 0.0f, -0.55f);
        a->arm_pitch_l = -0.35f; a->arm_pitch_r = -0.35f;
        /* Legs via the gait solver's own IK (cast_leg_ik): manual hip/knee pitches were tried
           both ways and the drawn legs stayed straight — the solver's ik2 writes (knee pitch =
           thigh, ankle pitch = shin: offsets are not cumulative, film_cast.c comment) are the
           proven path. Seated target: ankle one thigh-length forward of the hip and one
           shin-length below it (90-90 seat, research). Toes follow the shin; foot pitch is the
           sole child's, left at rest. */
        for (int side = 0; side < 2; ++side) {
            int hi = -1, ki = -1, fi = -1;
            V3 H = v3(0, 0, 0), K = v3(0, 0, 0), F = v3(0, 0, 0);
            if (!cast_leg_joints(a->c, side, &hi, &ki, &fi)) continue;
            if (!cast_joint_rest(a->c, hi, &H, NULL) || !cast_joint_rest(a->c, ki, &K, NULL)) continue;
            if (!cast_joint_rest(a->c, fi, &F, NULL)) continue;
            const float l1 = sqrtf((K.y - H.y) * (K.y - H.y) + (K.z - H.z) * (K.z - H.z));
            const float l2 = sqrtf((F.y - K.y) * (F.y - K.y) + (F.z - K.z) * (F.z - K.z));
            cast_leg_ik(a->c, side, H.z + l1 * 0.98f, H.y - l2 * 0.98f);
        }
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
        a->arm_pitch_l = -0.85f * k;  a->arm_yaw_l = -0.20f * k;
        a->arm_pitch_r = -0.85f * k;  a->arm_yaw_r = 0.20f * k;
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
            if (gait_enable < 0) { const char *e = getenv("WU_TOON_GAIT"); gait_enable = (e && e[0] == '0') ? 0 : 1;  /* DEFAULT ON (slice 2):
                                                          the old shoe-detach reason is fixed in the rig (zero-length sole bone at
                                                          each ankle, film_cast.c) and the strip shows shoes planted flat with the
                                                          solver on. WU_TOON_GAIT=0 falls back to the sine walk below. */ }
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
                /* the DRAWN sleeves ride envelope sway only, so the clip's arm channel must reach the
                   drive fields or the solver's cast arms swing invisibly (slice 2): side-0 pitch as authored,
                   side-1 negated, the same antiphase the cast joints just took. */
                a->arm_pitch_l = gf.arm;
                a->arm_pitch_r = -gf.arm;
                if (getenv("WU_GAITDBG2"))
                    fprintf(stderr, "gait2 t %.3f drop %.3f advance %.3f miss %.3f/%.3f knee %.1f/%.1f footL z%.3f y%.3f footR z%.3f y%.3f\n",
                            (double)t, (double)gf.drop, (double)gf.advance, (double)gf.miss[0], (double)gf.miss[1],
                            (double)(gf.knee[0] * 57.29578f), (double)(gf.knee[1] * 57.29578f),
                            (double)gf.foot[0][0], (double)gf.foot[0][1], (double)gf.foot[1][0], (double)gf.foot[1][1]);
                pose_finish(a, t);   /* head spring + crossfade on the solver's primaries */
                cast_apply_pose(a->c);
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
        float rate = (speed > 0.15f) ? (2.0f * POSE_PI * speed / 1.30f) : 5.6f;
        float ph = t * rate;
        /* THE PHASED GAIT (ANIMATION_OVERHAUL slice 1). The old sine walk rotated the hip only — a rigid
           pendulum scissoring with scuffing flat feet (measured on the profile strip, docs/research/
           ANIMATION_OVERHAUL.md). Per leg, phase phi = ph (+pi for the right leg):
             hip    0.50 sin(phi)                      stride, as before
             knee   flexion peaking in swing-through  (pow(sin(phi-0.9),1.5) clamped >= 0): the foot
                    clears because the leg shortens, not because the body lifts
             ankle  -(hip+knee)*0.6 + roll            keeps the foot near-level in stance and rolls
                    heel->toe through the step (research: Standard of Iron, Mesquida locomotion)
           The spine counter-rotates against the pelvis swing, the head counter-rotates ~70% of the
           spine's (stabilisation), and the DRAWN arms counter-swing on the pose-drive fields with a
           0.35 rad lag — the lag is the cheapest secondary motion there is and it reads instantly.
           Body drop twice per cycle (gait_drop, applied by the stage on this path too now). */
        for (int side = 0; side < 2; ++side) {
            float f = ph + (side ? POSE_PI : 0.0f);
            float hip = 0.50f * sinf(f);
            float sb = sinf(f + 2.2f);   /* peak just before the passing pose: mid-swing, not toe-off */
            float bend = sb > 0.0f ? 0.85f * powf(sb, 1.2f) : 0.0f;
            float knee = -bend;
            float strike = cosf(f - 1.35f);   /* toe-up bump just before heel strike (hip max at pi/2) */
            float sbump = strike > 0.0f ? powf(strike, 3.0f) : 0.0f;
            /* ankle compensation is phase-dependent: near-full in stance (foot flat while the shin travels
               over it), partial in swing (the trailing toe points down naturally and must not be levelled
               into the ground). comp blends 0.35 (swing, f=0) .. 0.80 (mid-stance, f=pi) smoothly. */
            float comp = 0.575f - 0.225f * cosf(f);
            float ankle = -(hip + knee) * comp + 0.10f * sinf(f + 1.2f) - 0.14f * sbump;
            int jhip = side ? a->leg_r : a->leg_l;
            int jknee = side ? a->knee_r : a->knee_l;
            int jank = side ? a->ankle_r : a->ankle_l;
            if (jhip >= 0) cast_joint_rotate(a->c, jhip, 0.0f, hip);
            if (jknee >= 0) cast_joint_rotate(a->c, jknee, 0.0f, knee);
            if (jank >= 0) cast_joint_rotate(a->c, jank, 0.0f, ankle);
        }
        {
            float apl = 0.55f * sinf(ph - 0.35f) - 0.08f;
            float apr = 0.55f * sinf(ph + POSE_PI - 0.35f) - 0.08f;
            a->arm_pitch_l = apl;  a->arm_yaw_l = -0.08f;
            a->arm_pitch_r = apr;  a->arm_yaw_r = 0.08f;
            if (a->arm_l >= 0) cast_joint_rotate(a->c, a->arm_l, -0.08f, apl);
            if (a->arm_r >= 0) cast_joint_rotate(a->c, a->arm_r, 0.08f, apr);
            if (a->elbow_l >= 0) cast_joint_rotate(a->c, a->elbow_l, 0.0f, -0.28f - 0.12f * sinf(ph - 0.35f));
            if (a->elbow_r >= 0) cast_joint_rotate(a->c, a->elbow_r, 0.0f, -0.28f - 0.12f * sinf(ph + POSE_PI - 0.35f));
        }
        cast_joint_rotate(a->c, a->spine, -0.10f * sinf(ph), -0.03f + 0.02f * sinf(ph * 2.0f));
        cast_joint_rotate(a->c, a->head, 0.07f * sinf(ph), 0.02f - 0.015f * sinf(ph * 2.0f));
        a->gait_drop = 0.022f * (0.5f + 0.5f * cosf(ph * 2.0f));
    } else if (pose == P_LEAN) {
        /* leaning back away from the other one — the whole torso, which the spine joint carries */
        cast_joint_rotate(a->c, a->spine, 0.02f * sway, 0.20f);
        cast_joint_rotate(a->c, a->head, 0.02f * sway, -0.10f);
        cast_joint_rotate(a->c, a->arm_l, 0.12f, -0.05f);
        cast_joint_rotate(a->c, a->arm_r, -0.12f, -0.05f);
        a->arm_pitch_l = a->arm_pitch_r = -0.05f;
    } else if (pose == P_LISTEN) {
        cast_joint_rotate(a->c, a->spine, breathe * 0.5f, -0.02f);
        cast_joint_rotate(a->c, a->head, 0.06f * sway, 0.05f);
        cast_joint_rotate(a->c, a->arm_l, 0.03f * sway, -0.03f);
        cast_joint_rotate(a->c, a->arm_r, -0.03f * sway, -0.03f);
        a->arm_pitch_l = a->arm_pitch_r = -0.03f;
    } else {
        cast_joint_rotate(a->c, a->spine, breathe, -0.01f);
        cast_joint_rotate(a->c, a->head, 0.05f * sway, 0.01f);
        cast_joint_rotate(a->c, a->arm_l, 0.12f * sway, -0.06f);
        cast_joint_rotate(a->c, a->arm_r, -0.12f * sway, -0.06f);
        a->arm_pitch_l = a->arm_pitch_r = -0.06f;
    }
    (void)s;
    pose_finish(a, t);
    cast_apply_pose(a->c);
    if (getenv("WU_DUMP_POSE")) {
        float p9 = 0, p10 = 0, p12 = 0, p13 = 0;
        cast_joint_rotation(a->c, a->leg_l, NULL, &p9);
        cast_joint_rotation(a->c, a->knee_l, NULL, &p10);
        cast_joint_rotation(a->c, a->leg_r, NULL, &p12);
        cast_joint_rotation(a->c, a->knee_r, NULL, &p13);
        fprintf(stderr, "pose=%d t=%.3f arm_l=%d arm_r=%d spine=%d head=%d leg_l=%d knee_l=%d ankle_l=%d leg_r=%d knee_r=%d ankle_r=%d ap=%.3f/%.3f pitL=%.2f/%.2f pitR=%.2f/%.2f\n",
                pose, t, a->arm_l, a->arm_r, a->spine, a->head, a->leg_l, a->knee_l, a->ankle_l, a->leg_r, a->knee_r, a->ankle_r,
                (double)a->arm_pitch_l, (double)a->arm_pitch_r, (double)p9, (double)p10, (double)p12, (double)p13);
    }
}
