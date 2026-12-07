/* toon_actor — see toon_actor.h for why this is its own translation unit. */
#include "../src/wu_render.h"
#include "../src/wu_math.h"
#include "../src/wu_mesh.h"
#include "../src/wu_ink.h"
#include "film_cast.h"
#include "toon_actor.h"
#include "toon_grasp.h"
#include "film_gait.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Classify the auto-rig's joints once. The rig is generated, not authored, so the roles are inferred
   from rest geometry: arms live at torso height away from the spine, legs below the hips, the head is
   the highest joint. Any joint that fits nothing is simply never driven. */

static void classify(Actor *a)
{
    int n = cast_joint_count(a->c);
    float best_y = -1.0f;
    if (a->spine < 0) {
        int nz = cast_joint_count(a->c);
        for (int i = 0; i < nz; ++i) {
            const char *nm = cast_joint_name(a->c, i);
            if (nm && (strcmp(nm, "UpperTorso") == 0 || strcmp(nm, "Spine") == 0)) { a->spine = i; break; }
        }
    }
    for (int i = 0; i < n; ++i) {
        V3 r; int p;
        if (!cast_joint_rest(a->c, i, &r, &p)) continue;
        float y = r.y / (a->s > 0 ? a->s : 1.0f);
        float x = r.x / (a->s > 0 ? a->s : 1.0f);
        if (y > best_y) { best_y = y; a->head = i; }
        if (y > 0.85f && y < 1.40f) {
            if (x < -0.28f) a->arm_l = i;
            else if (x > 0.28f) a->arm_r = i;
            else a->spine = i;
        }
        if (y > 0.05f && y < 0.80f) {
            if (x < -0.05f) a->leg_l = i;
            else if (x > 0.05f) a->leg_r = i;
        }
    }
}

Actor *toon_actor_new(const CastLook *look, float scale)
{
    Actor *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->c = cast_new_look(v3(0, 0, 0), scale, look);
    if (!a->c) { free(a); return NULL; }
    a->s = cast_scale(a->c);
    classify(a);
    /* one mouth, authored at the origin with a half-height of 0.05 m; the pose scales it. */
    mesh_init(&a->mouth);
    /* A MOUTH, NOT A HOLE. At 0.044 wide and 0.050 tall the animated mouth is a square, and in a close-up - which is
       most of this film - it reads as a black window punched in the face. A mouth is wider than it is tall: 0.056 by
       0.022, on the same half-height anchor, and warm-dark rather than near-black. */
    /* THE LIP, BEHIND THE OPENING. The mouth was a dark rectangle laid on a flat face - a slot, not a mouth, because
       nothing framed it. A slightly larger box in a muted version of the skin sits 4 mm behind it: when the mouth is shut
       the pair reads as a lipped line, and when it opens the dark opening sits inside the lip instead of on the cheek.
       Same mesh, same transform, same clock - the lip cannot drift from the mouth it frames. */
    /* THE LIP WAS A SCARLET BAR. skin x 92/56/56 keeps the red channel almost untouched and drops green and blue by
       half, which is a saturated orange-red on warm skin - so the framing shape was loud and the opening inside it was a
       0.056 x 0.011 slot, and what read at four metres was lipstick on two men. A lip is only a shadowed edge around a
       dark opening: 74/42/40 is a muted version of the skin, it is 4 mm narrower than it was, and the opening is wider
       and taller than before, so the dark shape carries the mouth and the lip just holds its edge. */
    /* MULTIPLYING CHANNELS UNEQUALLY IS HOW A LIP BECOMES LIPSTICK. skin x 92/56/56 drops green and blue by half and
       leaves red almost whole, so the result is a saturated orange-red whatever the numbers are; dulling it to 74/42/40
       changed the frame by twelve bytes and the bar stayed scarlet, which is the measurement that proved it. Multiplying
       all three channels by ONE factor darkens the skin without moving its hue, so the lip stays a lip.
       WU_NO_AMOUTH named this layer: with it off the face has brows, eyes and nose and no mouth at all, so the bar was
       never the static face. Cavity at 20% of the skin is a near-black brown on every tone this film uses - a hole, not a
       colour - and the lip at 62% is the same skin, shadowed. */
    mk_box(&a->mouth, v3(0, 0, -0.004f), v3(0.070f * a->s, 0.017f, 0.010f * a->s),
           (uint8_t)((int)look->skin[0] * 62 / 100), (uint8_t)((int)look->skin[1] * 62 / 100),
           (uint8_t)((int)look->skin[2] * 62 / 100));
    mk_box(&a->mouth, v3(0, 0, 0), v3(0.062f * a->s, 0.014f, 0.012f * a->s),
           (uint8_t)((int)look->skin[0] * 20 / 100), (uint8_t)((int)look->skin[1] * 20 / 100),
           (uint8_t)((int)look->skin[2] * 20 / 100));
    /* THE ARMS, IN SHOULDER-LOCAL SPACE. Hanging straight down from their own origin, so the draw transform IS the
       shoulder joint. Numbers from film_cast_body: hd 0.17 u, shoulder x +-1.505 hd = +-0.25585, shoulder y
       1.17 u + (0.151 u + 0.58 hd) = 1.4196, half-width 0.0986, half-length 0.2496. Sleeve = 82% of shirt, uniform. */
    for (int ai = 0; ai < 2; ++ai) {
        Mesh *am = ai ? &a->arm_mesh_r : &a->arm_mesh_l;
        mesh_init(am);
        mk_box(am, v3(0, -0.2496f * a->s, 0), v3(0.0986f * a->s, 0.2496f * a->s, 0.0986f * a->s),
               (uint8_t)((int)look->shirt[0] * 82 / 100),
               (uint8_t)((int)look->shirt[1] * 82 / 100),
               (uint8_t)((int)look->shirt[2] * 82 / 100));
        /* A SHOULDER, NOT A HINGE LINE. The sleeve's top face is exactly at this mesh's origin, which is the pivot, so
           the moment the arm swings the top face tips away from the torso and a notch opens between sleeve and shoulder -
           the arm reads as a slab in the air, which is what the frame showed at 55 degrees AND what it kept showing at
           25. A cap centred ON the pivot cannot do that: it is symmetric about the axis of rotation, so however far the
           arm turns the joint stays plugged. Sized just over the sleeve's own half-width so it reads as the shoulder of
           the garment, and rounded because a square cap tips its corners out at the extremes. */
        /* THE HAND BELONGS TO THE ARM. It has been drawn in the body mesh all this time, at a hip-height offset computed
           from the unposed sleeve - so when the arm swung, the sleeve went and the hand stayed where it was, and the
           frame showed a yellow block floating at the man's hip with a teal plank above it. A headless rig cannot have a
           hand that is not a child of its own arm. The mitt is now authored INSIDE the arm mesh at the sleeve's end, so
           it inherits the shoulder rotation by construction and there is no offset to drift. */
        if (look)
            /* THE SLEEVE IS 0.4992 LONG, NOT 0.2496. That number is its HALF-length (half-extents go to mk_box), so a hand
               placed at -(0.2496 + 0.052) sat squarely inside the arm and rendered as nothing at all - the first build of
               this fix removed the floating hip-mitts and produced men with no hands whatever. The end of the sleeve is
               2 x 0.2496; the mitt's centre goes 0.030 past it and is a little wider than the cuff so it reads. */
            /* A HAND IS NOT A CUBE. These half-extents were 0.101 on every axis, which is a 20 cm cube - a boxing glove
               at any distance - and darkening it to 78 % of skin only made a darker glove, which is what the frames said.
               A hand is about half as wide as it is long and thin through: 0.052 x 0.070 x 0.030, hung from the cuff so
               its top edge meets the sleeve end exactly (0.4992 + 0.070), with a wrist box bridging the join so the limb
               does not terminate in a floating block. */
            mk_rbox(am, v3(0, -(0.2496f * 2.0f + 0.070f) * a->s, 0.004f * a->s),
                    /* 0.052 READ AS A STUB and the cuff is why: arad is 0.099, a 20 cm sleeve, so an anatomically
                       correct 10 cm hand looked like a chip under a drainpipe. 0.072 is the compromise a blocky man needs -
                       wider than a hand, clearly narrower than the sleeve, and still not the glove the 0.101 cube was. */
                    v3(0.072f * a->s, 0.082f * a->s, 0.034f * a->s), 0.010f * a->s, 5,
                    (uint8_t)((int)look->skin[0] * 78 / 100),
                    (uint8_t)((int)look->skin[1] * 78 / 100),
                    (uint8_t)((int)look->skin[2] * 78 / 100));
            mk_rbox(am, v3(0, -(0.2496f * 2.0f - 0.018f) * a->s, 0.004f * a->s),
                    v3(0.044f * a->s, 0.020f * a->s, 0.026f * a->s), 0.008f * a->s, 5,
                    (uint8_t)((int)look->skin[0] * 70 / 100),
                    (uint8_t)((int)look->skin[1] * 70 / 100),
                    (uint8_t)((int)look->skin[2] * 70 / 100));
        /* 70 %, NOT 82 %. The 18 % split was measured against a flat-lit torso and is invisible in the street light:
           at 720x1280 the sleeve reads as a darker BAND painted on the torso, not as a limb hanging off it, because the
           value step is smaller than the shading gradient across the wall behind. 30 % is the smallest split that
           survives the rig - the arm keeps the shirt's colour family and gains an edge. */
        mk_rbox(am, v3(0, 0, 0), v3(0.1046f * a->s, 0.1046f * a->s, 0.1046f * a->s), 0.030f * a->s, 5,
                (uint8_t)((int)look->shirt[0] * 70 / 100),
                (uint8_t)((int)look->shirt[1] * 70 / 100),
                (uint8_t)((int)look->shirt[2] * 82 / 100));
    }
    /* DIGITS (toon_grasp): two segment meshes shared by both hands, drawn per hand with a solved curl
       against the set's grasp colliders. Same 78% skin as the mitt they grow out of. */
    grasp_build_segments(&a->finger_prox, &a->finger_dist, a->s,
                         (uint8_t)((int)look->skin[0] * 78 / 100),
                         (uint8_t)((int)look->skin[1] * 78 / 100),
                         (uint8_t)((int)look->skin[2] * 78 / 100));
    /* ONE EYELID, AUTHORED AT UNIT SCALE AT THE EYE'S OWN CENTRE, and squashed along y to blink. The numbers are the face
       build's: hw 0.250, hh 0.280, hdp 0.178, eyes at +-0.36 hw and 0.18 hh above the head's centre, radii 0.19 hw by
       0.20 hh, so the lid is 0.054 by 0.058 and sits 0.020 in front of the face plane, ahead of the pupil at 0.012.
       It cannot be hidden by sliding: the eye's top edge and the brow's underside are the same 0.056 above the eye centre,
       so there is no gap to tuck a lid into and a translated lid would either paint the forehead or half-close the eye.
       Squashing it is the shape a lid actually makes. */
    mesh_init(&a->lid);
    mesh_init(&a->hull);
    mk_box(&a->lid, v3(0, 0, 0), v3(0.072f, 0.044f, 0.012f)   /* 10% OVER THE SCLERA, on purpose: a shutter the exact size of an ellipse leaves a crescent
                                     at each corner, because an ellipse curves inside its bounding box. Overshooting the box
                                     is what makes the eye read as closed rather than as covered. */   /* THE SCLERA'S OWN SIZE: build_face draws each eye 0.26*hw x 0.26*hh with hw 0.250, hh 0.150
                                     -- 0.065 x 0.039. At 0.070 tall the shutter was twice the eye's height and a forced
                                     blink read as two square patches with white crescents at the outer corners. */, look ? look->skin[0] : 205,
            look ? look->skin[1] : 168, look ? look->skin[2] : 130);
    if (getenv("WU_LID_BUILD")) fprintf(stderr, "lid built: n %d\n", (int)a->lid.n);
    return a;
}

/* NOBODY OWNED THESE. `toon_actor_new` builds a rigged body, a mouth mesh and a lid mesh, and the film binary freed none of
   the three at exit -- the process was about to end, so nothing broke, but every one of them is a heap object with an owner
   written down. This is that owner. */
/* AN OUTLINE IS WHAT SEPARATES A SLEEVE FROM A TORSO. The cast is built from boxes and the sleeve is 78% of the shirt's
   albedo, which survives as a darker panel but not as a separate limb: in a 1080-wide frame the arms read as the edges of
   one wide slab. ink_hull draws the edge instead of looking for it -- it rasterises the mesh's back faces pushed out along
   the normal by a device-pixel width, so the shell pokes past the silhouette and the depth test hides everything inside.
   It wants world-space vertices, and `cast_mesh` hands back the posed body around its own origin, so this copies it into
   the actor's own scratch and transforms that (the scratch is the actor's, so the mesh has an owner). */
void toon_actor_outline(Frame *fr, Cam *cam, Actor *a, V3 pos, float yaw, float width_px)
{
    const Mesh *src;
    if (!fr || !cam || !a || !(width_px > 0.0f)) return;
    src = cast_mesh(a->c);
    if (!src || src->n <= 0) return;
    a->hull.n = 0;
    for (int i = 0; i < src->n; ++i) mesh_push(&a->hull, src->q[i]);
    mesh_transform(&a->hull, m4_trs(pos, yaw, 1.0f));
    ink_hull(fr, cam, &a->hull, width_px, v3(0.045f, 0.045f, 0.060f));
}

/* THE SECOND ACTOR NEEDED THE SAME RULE as the lead: only the lead was turned to the lens, so the other figure in a
   two-shot could stand with its back to the camera for a whole scene and render as a pale, faceless slab. Both heads then
   turn toward the other mark -- 55% of the angle, clamped to 31 degrees, and only when the other person is within 92
   degrees of where the body already faces: past that a real person turns their body, and the staging already did that
   when it pointed them at the lens. */
void toon_look_pair(Actor *a, V3 pa, float ayaw, Actor *b, V3 pb, float byaw)
{
    if (!a || !b) return;
    for (int who = 0; who < 2; ++who) {
        V3 self = who ? pb : pa, other = who ? pa : pb;
        float body = who ? byaw : ayaw;
        float dx = other.x - self.x, dz = other.z - self.z;
        if (dx * dx + dz * dz < 0.25f) continue;      /* under half a metre apart there is nothing to look at */
        float want = atan2f(dx, dz) - body;
        while (want > 3.14159265f) want -= 6.2831853f;
        while (want < -3.14159265f) want += 6.2831853f;
        if (fabsf(want) > 1.6f) continue;
        float amt = 0.55f * want;
        if (amt > 0.55f) amt = 0.55f;
        if (amt < -0.55f) amt = -0.55f;
        toon_actor_look(who ? b : a, amt, 0.0f);
    }
}

void toon_actor_free(Actor *a)
{
    if (!a) return;
    mesh_free(&a->mouth);
    mesh_free(&a->arm_mesh_l);
    mesh_free(&a->arm_mesh_r);
    mesh_free(&a->finger_prox);
    mesh_free(&a->finger_dist);
    mesh_free(&a->lid);
    mesh_free(&a->hull);
    cast_free(a->c);
    free(a);
}

/* Poses. Every one of them is a function of time so nothing in the film is a still that got held. */
void toon_actor_pose(Actor *a, int pose, float t, float env, float motion, float speed)
{
    float s = a->s;
    a->now = t;
    cast_pose_clear(a->c);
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

/* draw the body, then the mouth in the same world transform. The mouth rides the head joint so a
   tilted head does not leave its mouth behind. */
/* THE BLINK. A character whose eyes never close is the difference between a drawing and a puppet, and it costs two quads.
   0.14 s closed, every 3.35 s, offset by a per-actor phase so two people in one shot never blink together -- a chorus of
   blinks reads as a mechanism. Everything is a function of the film clock, so a frame is still a pure function of its index. */
static float blink_at(float t, float phase)
{
    const float period = 3.35f, dur = 0.14f;
    float p = t + phase;
    float k = p - period * floorf(p / period);
    if (k >= dur) return 0.0f;
    float x = k / dur;
    /* A SHORT PLATEAU, because a blink that only passes through 1.0 has no frame that is fully closed: 0.14 s is 4.2 frames at
       30 fps and the peak lands between two of them, so every "closed" frame was 87% and left a white sliver under the lid --
       a sleepy look, not a blink. Fully shut from 0.35 to 0.55 of the duration puts at least one rendered frame at 1.0. */
    if (x < 0.35f) return x / 0.35f;
    if (x < 0.55f) return 1.0f;
    return (1.0f - x) / 0.45f;
}

void toon_actor_draw(Actor *a, Frame *fr, Cam *cam, V3 pos, float yaw, float open)
{
    if (getenv("WU_ENVDBG") && open > 0.02f) fprintf(stderr, "env %.3f t %.2f\n", (double)open, (double)a->now);
    cast_draw_at(a->c, fr, cam, pos, yaw);
    /* THE SWING, and the proof that a limb can move at all: a slow counter-phase sway about each shoulder. */
    {
        M4 base = m4_trs(pos, yaw, a->s);
        /* THE GESTURE. `open` is the speech envelope the mouth already rides, so the arm lifts with the voice and falls
           with it: 0.22 rad of breathing at rest, up to ~0.77 rad forward on a stressed syllable. One parameter, the
           same clock, no new state - and it is a pure function of the frame index like everything else here. */
        /* ONE HAND CARRIES THE LINE. Both arms lifting together is a dummy on strings; people gesture with the near arm
           and the far one follows. Same clock, two gains and a phase offset: the left arm leads with 62% of the envelope,
           the right takes 30% and trails by 1.1 rad of the breathing cycle, so they never move as a pair. */
        for (int sd = -1; sd <= 1; sd += 2) {
            /* A GESTURE IS NOT A JUMPING-JACK. The leading arm took 95% of the speech envelope on the same radian scale,
               so on a stressed syllable it swung a full radian - fifty-seven degrees - out to the side. It pivots at the
               shoulder exactly as designed, but the sleeve is a box with no shoulder cap, so at that angle the joint tears
               open and the limb reads as a slab floating clear of the body. This is what the frame showed and what
               WU_ARMS_ZERO could NOT show: that switch is not read anywhere in this path, so the control render was
               identical for a boring reason - the instrument was inert, not the arm. Real conversational gesture is
               15-25 degrees: 0.40 rad on the leading hand, 0.20 on the other, with the breathing sway on top. */
            /* ABDUCTION IS NOT A GESTURE. This rotation is about Z, which swings the arm SIDEWAYS out from the body -
               it is the axis a jumping jack uses. It was carrying 0.40 and 0.20 rad of the speech envelope plus 0.12 of
               sway, so on a stressed syllable the sleeve lifted 30 degrees clear of the torso and the frame read a man
               with two wings and a gap at each shoulder. People gesture FORWARD: that is the rotx term below, which
               already rides the same envelope. Z keeps only a breath of sway - enough that the arms are not bolted,
               not enough to leave the body. */
            float sw = (sd < 0 ? 0.10f : 0.06f) * open
                     + 0.05f * sinf(a->now * 1.9f + (sd < 0 ? 0.0f : 1.1f));
            V3 sh = m4_point(base, v3((float)sd * 0.25585f, 1.4196f, 0.0f));
            M4 m = m4_mul(m4_mul(m4_trs(sh, yaw, a->s), m4_rotz((float)sd * sw)), m4_rotx(0.35f * open));
            draw_mesh_deferred(fr, cam, sd < 0 ? &a->arm_mesh_l : &a->arm_mesh_r, m, 0);
            /* THE DIGITS ride the same arm matrix: knuckles at the mitt's end edge, curl solved against
               the set's grasp colliders (toon_grasp). No colliders registered = open hands. */
            grasp_draw_hand(fr, cam, &a->finger_prox, &a->finger_dist, m, sd, a->s, a->grasp);
        }
    }
    {
        float bl = blink_at(a->now, a->blink_phase);
        /* A SWITCH TO SEE THE LID. A blink is 4 frames in 100, so "the lid is fixed" can only be checked by hunting
           for one -- and a fix you cannot look at is a guess. WU_BLINK_FORCE holds the shutter shut on every frame. */
        if (getenv("WU_BLINK_FORCE")) bl = 1.0f;
        if (bl > 0.02f) {
            M4 baseL = m4_trs(pos, yaw, a->s);
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                /* THE LID BLINKED AT THE CHIN. 1.63 + 0.18*0.28 is eye height for a head centred at 1.52; the head is
                   built at 1.76, so every blink since that rebuild has drawn the shutter 0.24 m low -- below the eyes,
                   over the nose, invisible. Same stale-constant family as the mouth anchor: the head moved, the
                   offsets pinned to it did not. */
                /* THE LID NOW USES THE FACE BUILDER'S OWN NUMBERS. film_cast_body builds the head as hw 0.250, hh 0.150, hdp 0.178
                   and puts the eyes at o.x + 0.36*hw, cy + 0.18*hh, on the face at hdp + 6 mm. The lid had a copy of
                   that arithmetic with 0.28 where hh belongs -- 0.28 was a half-height from a head two rebuilds ago --
                   which put the shutter 23 mm high. Same constants, written once, here as literals with their source. */
                /* 4 mm IN FRONT OF THE SCLERA, not on it. The print shows the lid at local (-0.090, 1.787, 0.184) and the face
                   builder draws the eye at exactly the same place -- so the shutter and the eye are coplanar and the eye wins
                   the depth test. The orange tab I mistook for the lid in the last frame is the NOSE. A lid has to sit in front
                   of what it covers. */
                /* PLUS Z. The matrix print settles it: the mouth sits at world z 2.370 (in front of the head centre at 2.20) and the
                   lid printed 2.054 -- BEHIND the skull, where the head hides it at any size. build_face's own code puts fz at
                   o.z + hdp + 6 mm, which is +z, whatever its comment says. (its own comment: features on +z rendered a blank
                   skull, so the head is turned and the lens sees -z). The lid sat at +0.188 -- the back of the skull, inside
                   the geometry -- for as long as it has existed. Mirror it onto the face. */
                V3 lp = v3((float)s2 * (0.36f * 0.250f), 1.76f + 0.18f * 0.150f, (0.178f + 0.010f));   /* z 0.190, the plane build_face draws the eye on
                                                                      (depth 0.178 + 6 mm of proud); 0.205 floated the
                                                                      shutter 15 mm in front of the face */   /* 1.76 + 0.05 = the eye line, measured from the
                                                                                     lid print at 2.15 world with 1.87 */
                V3 wl = m4_point(baseL, lp);
                M4 m = m4_trs(wl, yaw, a->s);
                /* bl * s, not bl. m4_trs has already put the actor's scale in m[5]; assigning bl there alone threw the scale
                   away, and on a character whose cast_scale is not exactly 1.0 the lid closed 6% short of the eye's rim and
                   left a white sliver under it -- a squint instead of a blink. */
                m.m[5] = bl * a->s;
                /* A SIZE PROBE. Whether the shutter is culled, mis-scaled or never built cannot be told apart from a
                   0.1 m quad at the eye -- so WU_LID_BIG multiplies it six-fold. If a giant lid appears, the mesh and the
                   draw path are fine and the fault is size; if even a 0.6 m lid is invisible, it is culling or winding. */
                if (getenv("WU_LID_BIG")) { m.m[0] *= 6.0f; m.m[5] *= 6.0f; m.m[10] *= 6.0f; }
                /* WHICH HALF IS BROKEN, MESH OR TRANSFORM. With WU_LID_PROBE the shutter slot draws the MOUTH mesh at
                   the same matrix: if a red box appears over the eye, the transform is good and the lid mesh is the
                   fault; if nothing appears, draw_mesh_deferred itself is rejecting this call. */
                /* ORDERING EXPERIMENT: hold the shutter matrix and draw it again after the mouth. If a lid appears
                   only then, draw_mesh_deferred is order-dependent and the last draw at a pixel wins. */
                {
                    static M4 g_lidm[2]; static int g_nlid;
                    if (g_nlid < 2) g_lidm[g_nlid++] = m;
                }
                draw_mesh_deferred(fr, cam, getenv("WU_LID_PROBE") ? &a->mouth : &a->lid, m, 0);
                if (getenv("WU_LID_MAT"))
                    fprintf(stderr, "LIDMAT %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g\n",
                            (double)m.m[0],(double)m.m[1],(double)m.m[2],(double)m.m[3],
                            (double)m.m[4],(double)m.m[5],(double)m.m[6],(double)m.m[7],
                            (double)m.m[8],(double)m.m[9],(double)m.m[10],(double)m.m[11],
                            (double)m.m[12],(double)m.m[13],(double)m.m[14],(double)m.m[15]);
                if (getenv("WU_LID_DEBUG"))
                    fprintf(stderr, "lid s2 %d world (%.2f,%.2f,%.2f) scale y %.3f tris %d\n",
                            s2, (double)wl.x, (double)wl.y, (double)wl.z, (double)m.m[5],
                            (int)(a->lid.n / 3));
                if (getenv("WU_LID_DEBUG"))
                    fprintf(stderr, "lidmat s %.3f  m0 %.3f m5 %.3f m10 %.3f  wl.x %.3f local.x %.3f\n",
                            (double)a->s, (double)m.m[0], (double)m.m[5], (double)m.m[10],
                            (double)wl.x, (double)lp.x);
            }
        }
    }
    /* The mouth is placed from the BODY GEOMETRY, not from the rig: the auto-rig puts its head joint at
       (0.00, 1.61, 0.11), 11 cm behind the face, and anchoring the mouth there floated it in front of the
       chin. The head box is authored at 1.52 with a half extent of 0.18, so the mouth lives at 1.462 on
       z = 0.19 — the numbers the face is actually built from. */
    /* the jaw has to stop at the chin: 0.030 + 0.050 put the open mouth below the head box, which reads as a
       hole in the neck. 0.026 + 0.034 keeps the lowest edge at 1.338 against a chin at 1.340. */
    /* Anchored to the head film_cast now builds: 4 studs of torso/legs up (4 x 0.34), a head half-height of 0.30, and
       the mouth sits 0.44 of a head below its centre on a front face at z = 0.17. The old 1.452 / 0.205 belonged to a
       head that no longer exists and put the animated mouth at hip height. */
    /* THE JAW MOVED BUT NOBODY COULD SEE IT. 0.022 + 0.030*open means a mouth 0.044 tall becomes 0.058 at the loudest
       syllable in twobit (env 0.237) -- a 30% change on a feature 4 cm across, which at close range reads as a still
       mouth. Speech is a squashed signal: normal speech sits near 0.2 RMS, so an envelope mapped linearly spends its
       life in the bottom fifth of the range. sqrt puts the working band in the middle, and the closed mouth is thinner
       so the opening has somewhere to go. */
    float openc = open > 0.0f ? sqrtf(open) : 0.0f;
    if (openc > 1.0f) openc = 1.0f;
    float hh = 0.012f + 0.062f * openc;
    /* THE MOUTH SAT ON THE JAW LINE. Measured in the 1080-wide street frame 598: the jaw's lower edge is at y 575 and the
       animated mouth's dark box ran 560..585, so its bottom three pixels were over the collar and the whole feature read as a
       slot cut in the chin rather than a mouth on a face. The anchor was authored against a head that has since been rebuilt
       (head half-height 0.280, depth 0.178); the box hangs DOWN from its top edge, which the old numbers did not account for.
       0.045 is the measured miss at 1080, in actor metres. */
    /* THE ANCHOR WAS AUTHORED FOR A HEAD THAT NO LONGER EXISTS -- again. 1.36 + 0.30 - 0.132 is a head centred at
       1.53; build_face builds one at 1.76 (it prints its own hcy every run). So the animated mouth hung 0.23 m below
       the face, which is collar height, and only a close-up made that visible. Anchor it to the head the cast actually
       builds: hcy 1.76 less 0.44 of a head (0.132) puts the mouth on the lower face, and the box hangs down from its
       top edge, which is why hh is subtracted. */
    V3 local = v3(0.0f, (1.76f - 0.132f) * a->s - hh, 0.181f * a->s);
    M4 base = m4_trs(pos, yaw, 1.0f);
    V3 w = m4_point(base, local);
    M4 m = m4_trs(w, yaw, 1.0f);
    m.m[5] = hh / 0.05f;
    /* A MOUTH OPENS INTO A SHAPE, NOT A SLOT. The jaw box was scaled on Y only, so every talking frame showed the same
       width with a taller bar under it. Narrow when closed, wider as it opens: the corners move out with the jaw, which
       is what reads as a mouth working rather than a rectangle growing. */
    m.m[0] *= (0.82f + 0.26f * openc);
    /* WU_NO_AMOUTH names the layer. Two rounds of proportion edits changed the frame by nothing and by twelve bytes
       while the scarlet bar stayed exactly where it was, which means the visible mouth is not necessarily this one. A
       switch costs one build and answers in one render what a third estimate would not. */
    if (!getenv("WU_NO_AMOUTH")) draw_mesh_deferred(fr, cam, &a->mouth, m, 0);
    {
        static M4 g_lidm[2]; static int g_nlid;
        for (int i = 0; i < g_nlid; i++) draw_mesh_deferred(fr, cam, &a->lid, g_lidm[i], 0);
        g_nlid = 0;
    }
    if (getenv("WU_LID_MAT"))
        fprintf(stderr, "MOUTHMAT %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g\n",
                (double)m.m[0],(double)m.m[1],(double)m.m[2],(double)m.m[3],
                (double)m.m[4],(double)m.m[5],(double)m.m[6],(double)m.m[7],
                (double)m.m[8],(double)m.m[9],(double)m.m[10],(double)m.m[11],
                (double)m.m[12],(double)m.m[13],(double)m.m[14],(double)m.m[15]);
}

/* LOOK AT SOMETHING. Adds to whatever the pose already did to the head rather than replacing it, because the pose's head
   turn is the character's attitude and this is only where his attention is. Clamped by the caller: a head cannot swivel. */
void toon_actor_look(Actor *a, float add_yaw, float add_pitch)
{
    if (!a || a->head < 0) return;
    float y = 0.0f, p = 0.0f;
    if (!cast_joint_rotation(a->c, a->head, &y, &p)) return;
    /* THE CLAMP LIVES HERE, NOT IN THE CALLER. This function's own header says "clamped by the caller: a head cannot
       swivel", and no caller did it: frame 30 came back with both men's heads turned about ninety degrees off a
       front-facing body, which rotates the face plane - eyes, nose, mouth - out of view and leaves an eyeless yellow slab
       under a hair cap. A head turns 55 degrees from the body at most before the neck is doing the work, so the total is
       clamped to that here, where the joint is actually set. Looking at a person a metre away from a body facing front
       needs 60-70 degrees; at 55 the head is turned toward him and still a face. */
    {
        const float lim = 0.96f;   /* 55 degrees */
        float tot = y + add_yaw;
        if (tot > y + lim) tot = y + lim;
        if (tot < y - lim) tot = y - lim;
        cast_joint_rotate(a->c, a->head, tot, p + add_pitch);
    }
    cast_apply_pose(a->c);
}

/* Does this lens hold a mark? Feet and head are projected through the real camera and the figure has to be in front of
   the eye, inside the frame, and 15-95% of the frame's height. The bounds are deliberately loose: this answers "is the
   authored lens a composition, or an accident", not "is the composition good". Item 28: derived framing was re-aiming
   every shot to 0.62, including the wides the shot list writes on purpose (shot 0 opens at 0.37 of frame height, shot 12
   at 0.21); asked in that order, the authored lens was never even tried. 0.15-0.95 is wide enough to keep every authored
   row in ./toon and narrow enough to reject a camera pointed 23 degrees off the subject or standing inside it (height
   9.4, and 5053 on the frame that framed nobody). */
/* IS THE HEAD IN THE PICTURE? head 1.58..2.11, both ears (0.30 m) inside with a 2% margin. Nothing here says the feet
   are, because in a close-up they are not meant to be. */
int toon_head_framed(const Cam *cam, float x, float z)
{
    Cam c = *cam;
    for (int end = 0; end < 2; ++end) {
        float y = end ? 2.11f : 1.58f;
        V3 p = cam_view(&c, v3(x, y, z));
        float px, py, pz;
        cam_project(&c, p, &px, &py, &pz);
        if (pz < 0.4f) return 0;
        if (py < (float)c.h * 0.02f || py > (float)c.h * 0.98f) return 0;
        for (int side = -1; side <= 1; side += 2) {
            V3 e = cam_view(&c, v3(x + 0.30f * (float)side, y, z));
            float ex, ey, ez;
            cam_project(&c, e, &ex, &ey, &ez);
            if (ez < 0.4f) return 0;
            if (ex < (float)c.w * 0.02f || ex > (float)c.w * 0.98f) return 0;
        }
    }
    return 1;
}

int toon_framing_holds(const Cam *cam, float x, float z, float *frac)
{
    Cam c = *cam;                                  /* cam_view/cam_project take a non-const Cam */
    V3 feet = cam_view(&c, v3(x, 0.034f, z));      /* the stand height the staging uses, not y = 0 */
    V3 head = cam_view(&c, v3(x, 2.110f, z));
    float fx, fy, fz, hx, hy, hz;
    cam_project(&c, feet, &fx, &fy, &fz);
    cam_project(&c, head, &hx, &hy, &hz);
    float hf = (fy - hy) / (float)c.h;
    if (frac) *frac = hf;
    if (fz < 0.4f || hz < 0.4f) return 0;          /* behind the lens, or the eye is inside the body */
    if (fx < 0.0f || fx > (float)c.w) return 0;
    if (hx < 0.0f || hx > (float)c.w) return 0;
    /* COMPOSITION, NOT ONLY SIZE. hf in [0.15, 0.95] tests how big the figure is and nothing about where it sits, so a
       shot passed with the head at the top edge and the feet below the bottom one -- the figure was cropped through the
       knees in two of eight sampled frames of a full render, while this function reported the framing held. A figure has
       to be inside the frame at both ends to be framed. */
    if (fy > (float)c.h * 0.98f) return 0;
    if (hy < (float)c.h * 0.02f) return 0;
    /* AND THE BODY'S WIDTH. Feet and head are both on the centre line, so a figure whose centre sits just inside the frame
       passed while half its shoulders hung outside -- frame 900 shipped actor B cropped down his right side for exactly
       this. 0.42 m is half a shoulder span at this rig's scale; both edges have to be inside too. */
    for (int side = -1; side <= 1; side += 2) {
        /* 0.48 m AT 1.25 m UP, NOT 0.42 m AT 1.05. The widest thing on this rig is not the hips, it is the two box sleeves, which
           reach 0.50 m from the centre line at chest height -- so the old probe tested the narrow part of the body and passed
           shots where the sleeve was cut. 0.42 m at 1.05 m is a bare torso; the actor wears arms. Slack cut from 12% to 6%
           as well: frame 720 shipped with his right sleeve outside the frame on a 12% graze. */
        V3 edge = cam_view(&c, v3(x + 0.48f * (float)side, 1.25f, z));
        float ex, ey, ez;
        cam_project(&c, edge, &ex, &ey, &ez);
        if (ez < 0.4f) return 0;
        if (ex < (float)c.w * -0.06f || ex > (float)c.w * 1.06f) return 0;   /* 6%: a body may graze the edge, it may not lose a sleeve */
    }
    return hf >= 0.15f && hf <= 0.92f;
}

void toon_actor_gait_phase(Actor *a, float phase) { if (a) a->gait_phase = phase; }
void toon_actor_gait_rate(Actor *a, float mps) { if (a) a->gait_rate = mps; }
float toon_actor_gait_drop(const Actor *a) { return a ? a->gait_drop : 0.0f; }
int toon_actor_gait_on(const Actor *a) { return a ? a->gait_on : 0; }
