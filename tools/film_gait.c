/* film_gait — see film_gait.h. */
#include "film_gait.h"

#define GAIT_ARM_LAG_S 0.05f        /* secondary: arm curve sampled this far behind the legs (~1 frame) */
#define GAIT_SQUASH_K 0.30f         /* secondary: body-velocity -> squash gain (wu_cartoon squash_stretch) */
#define GAIT_SQUASH_DT_S 0.02f      /* central-difference step for the body_y velocity estimate */

#include "../src/wu_anim.h"
#include "../src/wu_cartoon.h"   /* EaseKind for the clip channels below */
#include "../src/wu_ik.h"

#include <math.h>
#include <string.h>

/* ---- the clip -------------------------------------------------------------------------------------

   One leg's cycle. Stance is the first 60% of it: foot_z falls in a straight line from +0.19 m in front of the hip
   to 0.19 m behind it, while the body advances 0.38 m in the same 0.72 s. Those two rates are the same rate, which
   is what "planted" means: in world space the ankle does not move at all. The other 40% is the swing, where the
   foot lifts and comes back to the front to be planted again.

   60% duty rather than 50%: with the legs half a cycle apart, a 50% duty gives exactly one instant of double
   support and a cartoon walk needs a beat where both feet are down, or the body appears to hop between steps.

   `body_y` is the drop, in metres, and it is NOT decoration — see gait_pose. The body is lowest when the stride is
   widest (t = 0, 0.6) and highest at mid-stance, which is also the order a real walk bobs in: twice per cycle.
*/

static Clip walk_clip;
static int  walk_ready;

static void keys(Channel *ch, const char *name, const float *t, const float *v, int n)
{
    ch->channel = name;
    ch->nkeys = n;
    for (int i = 0; i < n; ++i) { ch->t[i] = t[i]; ch->v[i] = v[i]; }
}

static void make_walk(void)
{
    if (walk_ready) return;
    memset(&walk_clip, 0, sizeof walk_clip);
    walk_clip.name = "walk";
    walk_clip.length = 1.2f;
    walk_clip.loop = 1;
    walk_clip.nch = 4;

    {   /* foot_z: straight through stance, fast through swing. LINEAR on purpose: the planted
           foot must advance at exactly the body's rate through stance or it skates, and easing
           the stance segment would break the plant the whole clip is built around. The swing
           speed is already shaped by the key times (0.72 -> 1.20 in four short segments). */
        static const float t[6] = { 0.00f, 0.72f, 0.84f, 0.96f, 1.08f, 1.20f };
        static const float v[6] = { 0.185f, -0.185f, -0.146f, 0.020f, 0.146f, 0.185f };
        keys(&walk_clip.ch[0], "foot_z", t, v, 6);
        walk_clip.ch[0].ease = EASE_LINEAR;
    }
    {   /* foot_lift: nothing while planted, an arc while swinging. Eased in-out: the foot
           leaves the ground and lands slowly, which is what makes the arc read as an arc
           instead of a triangle. */
        static const float t[6] = { 0.00f, 0.72f, 0.84f, 0.96f, 1.08f, 1.20f };
        static const float v[6] = { 0.0f, 0.0f, 0.055f, 0.070f, 0.030f, 0.0f };
        keys(&walk_clip.ch[1], "foot_lift", t, v, 6);
        walk_clip.ch[1].ease = EASE_INOUT;
    }
    {   /* body_y: the drop. Low at the widest stride, high at mid-stance. Eased: the bob is a
           pendulum-ish weight shift, slow at both extremes, fast through the middle. */
        static const float t[5] = { 0.00f, 0.30f, 0.60f, 0.90f, 1.20f };
        static const float v[5] = { 0.055f, 0.018f, 0.055f, 0.018f, 0.055f };
        keys(&walk_clip.ch[2], "body_y", t, v, 5);
        walk_clip.ch[2].ease = EASE_INOUT;
    }
    {   /* arm: the counter-swing. Eased for the same pendulum reason as body_y. */
        static const float t[5] = { 0.00f, 0.36f, 0.72f, 0.96f, 1.20f };
        static const float v[5] = { 0.300f, 0.0f, -0.300f, 0.0f, 0.300f };
        keys(&walk_clip.ch[3], "arm", t, v, 5);
        walk_clip.ch[3].ease = EASE_INOUT;
    }
    walk_ready = 1;
}

const Clip *gait_walk_clip(void) { make_walk(); return &walk_clip; }

float gait_cycle(void)
{
    make_walk();
    return walk_clip.length;
}

/* The ground speed is not a separate constant: it is the stance's stride divided by the stance's time, so the foot
   cannot be planted against one number and advanced by another. */
float gait_speed(void)
{
    make_walk();
    const Channel *fz = &walk_clip.ch[0];
    float stride = fz->v[0] - fz->v[1];              /* +0.19 -> -0.19 */
    float stance = fz->t[1] - fz->t[0];
    return stance > 0.0f ? stride / stance : 0.0f;
}

/* THE INTERVAL BETWEEN FOOTFALLS, TAKEN FROM THE CLIP. A walk lands one foot per stance, so the stance's own duration
   IS the step interval: the stride advances two stance-lengths per cycle, and a foot lands at the start of each. Derived
   the same way gait_speed() is, from the same two keyframes, so a change to the clip moves the sound with the leg. */
float gait_step_time(void)
{
    make_walk();
    const Channel *fz = &walk_clip.ch[0];
    return fz->t[1] - fz->t[0];
}

/* Knee bend at the posed joints: the angle between the thigh and the shin. 0 is a straight leg, and the gate prints
   the number so "the knee bends" is a measurement and not a claim. */
static float knee_angle(const FilmCast *c, int side)
{
    int hi = -1, ki = -1, fi = -1;
    if (!cast_leg_joints(c, side, &hi, &ki, &fi)) return 0.0f;
    V3 H, K, F;
    if (!cast_joint_now(c, hi, &H) || !cast_joint_now(c, ki, &K) || !cast_joint_now(c, fi, &F)) return 0.0f;
    V3 a = vsub(K, H), b = vsub(F, K);
    float la = vlen(a), lb = vlen(b);
    if (la < 1e-6f || lb < 1e-6f) return 0.0f;
    return acosf(clampf(vdot(a, b) / (la * lb), -1.0f, 1.0f));
}

int gait_pose_phased(FilmCast *c, float t, float phase, GaitFrame *out)
{
    if (!c) return 0;
    make_walk();
    const Clip *cl = &walk_clip;
    const float T = cl->length;

    float fz[2], lift[2];
    for (int s = 0; s < 2; ++s) {
        float ts = t + phase + (s == 1 ? T * 0.5f : 0.0f);   /* the second leg is the same curve half a cycle later */
        fz[s]   = clip_channel(cl, "foot_z", ts);
        lift[s] = clip_channel(cl, "foot_lift", ts);
    }
    const float drop = clip_channel(cl, "body_y", t + phase);
    /* SECONDARY MOTION (overlapping action), seek-deterministic form: the arm
       curve is the SAME F-curve delayed by ~1 frame (research: overlapping
       action = phase-shifted copies; a stateful spring chase would break
       --from seeking and the det gate, a pure delay cannot). Squash is
       derived from the body's vertical velocity (central difference of the
       clip itself, still a pure function of t) through wu_cartoon's
       volume-preserving squash_stretch. WU_SECONDARY=0 turns both off. */
    const char *sece = getenv("WU_SECONDARY");
    const int secondary = !(sece && sece[0] == '0');
    const float arm = clip_channel(cl, "arm", t + phase - (secondary ? GAIT_ARM_LAG_S : 0.0f));

    cast_pose_clear(c);
    float squash_y = 1.0f, squash_xz = 1.0f;
    if (secondary) {
        const float dt = GAIT_SQUASH_DT_S;
        float vy = (clip_channel(cl, "body_y", t + phase + dt) - clip_channel(cl, "body_y", t + phase - dt)) / (2.0f * dt);
        Squash sq = squash_stretch(vy, GAIT_SQUASH_K);
        squash_y = sq.sy;
        squash_xz = sq.sx;
        cast_set_squash(c, squash_y, squash_xz);
    }

    int drove = 0;
    GaitFrame g;
    memset(&g, 0, sizeof g);
    for (int s = 0; s < 2; ++s) {
        int hi = -1, ki = -1, fi = -1;
        V3 H, K, F;
        if (!cast_leg_joints(c, s, &hi, &ki, &fi)) continue;
        if (!cast_joint_rest(c, fi, &F, NULL) || !cast_joint_rest(c, hi, &H, NULL) ||
            !cast_joint_rest(c, ki, &K, NULL)) continue;
        (void)H; (void)K;
        /* The target is in the BODY's frame. The body is lowered by `drop`, so the ground in that frame is `drop`
           higher than it is in the world; a planted ankle therefore targets rest height + drop, and the planted
           foot stays on the ground while the knee bends to absorb the difference. Without that term the body would
           drop through the floor and the IK would straighten the legs to reach DOWN, which is the opposite. */
        float tz = F.z + fz[s];
        float ty = F.y + drop + lift[s];
#ifdef WU_GAIT_NO_IK
        /* THE CONTROL BUILD, and the model this item replaces: the stride as an ANGLE applied to a rigid leg with a
           locked knee. It is what "swing the legs" means before a foot has to stay on the ground — the ankle travels
           on an arc of radius l1+l2 while the body travels in a straight line at a constant speed, so the two can only
           agree at one instant and the foot slides the rest of the stance. `make gait_gate` prints the millimetres. */
        {
            int ki2 = -1, fi2 = -1;
            if (cast_leg_joints(c, s, NULL, &ki2, &fi2)) {
                /* The angle-keyed walk: a sine on the hip, 17 degrees either way, knee locked. This is the cycle every
                   animation tutorial teaches and it is why foot-skate exists — the foot travels on an arc at the
                   clip's own rhythm, the body travels in a straight line at a constant speed, and the ground is the
                   difference. The first control attempt drove the angle from the keyed foot Z, which is
                   asin(fz / leg) and therefore only differs from the keyed position by the sine's third-order term:
                   4 mm, which is not a defect anybody would ship a solver for. */
                float th = 0.30f * sinf(TAU * (t + phase) / gait_cycle() + (s == 1 ? PI : 0.0f));
                cast_joint_rotate(c, ki2, 0.0f, -th);  /* the thigh and the shin turn by the SAME absolute angle: no knee */
                cast_joint_rotate(c, fi2, 0.0f, -th);
            }
            g.miss[s] = 0.0f;
        }
#else
        g.miss[s] = cast_leg_ik(c, s, tz, ty);
#endif
        (void)tz; (void)ty;
        drove++;

        int ua = -1, la = -1, ha = -1;
        if (cast_arm_joints(c, s, &ua, &la, &ha)) {
            /* The arm on the side whose foot is BACK goes forward: same-side leg and arm in antiphase is what makes
               a walk read as a walk and not as a marching band. The clip's arm channel is authored for one side, so
               the other is its negation — a symmetric walk has no second arm curve to disagree with.
               All three joints of the chain get the same angle, because each is absolute: the shoulder's angle alone
               would swing the shoulder and leave the forearm and the hand behind it. */
            float th = (s == 0 ? arm : -arm);
            cast_joint_rotate(c, ua, 0.0f, th);
            if (la >= 0) cast_joint_rotate(c, la, 0.0f, th);
            if (ha >= 0) cast_joint_rotate(c, ha, 0.0f, th);
            drove += 3;
        }
    }

    cast_apply_pose(c);

    const float speed = gait_speed();
    g.advance = speed * t;          /* the body travels at exactly the rate the stance foot travels back */
    g.arm = arm;
    g.squash_y = squash_y;
    g.squash_xz = squash_xz;
    g.drop = drop;
    g.body = v3(0.0f, -drop, g.advance);
    for (int s = 0; s < 2; ++s) {
        int fi = -1;
        V3 F;
        if (cast_leg_joints(c, s, NULL, NULL, &fi) && cast_joint_now(c, fi, &F)) {
            g.foot[s][0] = F.z + g.body.z;
            g.foot[s][1] = F.y + g.body.y;
        }
        g.knee[s] = knee_angle(c, s);
    }
    if (out) *out = g;
    return drove;
}

/* gait_pose: phase 0, the form every existing caller uses. Kept as a wrapper so the seeded form is additive. */
int gait_pose(FilmCast *c, float t, GaitFrame *out)
{
    return gait_pose_phased(c, t, 0.0f, out);
}
