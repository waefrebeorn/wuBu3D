/* film_cast — one blocky character, rigged by the engine and posed by the engine.

   `wu_skin`, `wu_anim` and `wu_ik` have been dormant since they were written, with the recorded reason "no characters".
   This is the character: a six-box body in the references' proportions, auto-rigged by `skin_autorig`, weighted by
   distance to the bone segments, posed with forward kinematics down the hierarchy, skinned with `skin_lbs`, and drawn
   through the same deferred path every other mesh uses.

   Opaque handle: callers never touch the mesh, the weights or the joint arrays, and cannot accidentally draw an
   unposed body.
*/
#ifndef FILM_CAST_H
#define FILM_CAST_H

#include "../src/wu_mesh.h"   /* Mesh, for the accessor below */

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"
#include "../src/wu_mask.h"   /* the pixel-attribution rule lives in the engine, where the suite can test it */

/* What makes one character read as that character in these films: hair mass, face, and clothing colour. The body is the
   same six boxes for everyone (as in the references, where every character shares one body type). */
typedef struct {
    unsigned char shirt[3], pants[3], hair[3], skin[3];
    int hair_style;      /* 0 = none, 1 = curly mass (the protagonist), 2 = flat cap of hair */
    int face;            /* 0 = blank, 1 = eyes and a static mouth, 2 = eyes only (the animator draws the mouth) */
    int mood;            /* 0 neutral, 1 sad, 2 angry, 3 worried — brow angle and mouth curve. The references are
                            face close-ups: the expression IS the performance, and a neutral face reads as a mannequin */
    int pattern;         /* 0 = plain, 1 = vertical stripes, 2 = horizontal, 3 = plaid, 4 = check-with-dots
                            Drawn as thin boxes proud of the cloth: the references' charm is printed fabric — plaid,
                            floral, denim — and flat tinted slabs are the single biggest reason ours read as toys. */
} CastLook;

/* EVERY CastLook IS COMPLETE BEFORE IT IS HANDED OVER: call this first, then override. A caller that fills the
   fields it cares about and leaves the rest is not describing a look, it is handing over its stack — build_face
   reads `mood` for the brow and mk_torso reads `pattern` for the cloth, and both were being read from a look that
   was never defaulted (item 27: frame 720 of ./toon changed in a 24-px strip from run to run). */
void cast_look_default(CastLook *l);

typedef struct FilmCast FilmCast;

/* Build at an origin in metres, facing +z, one metre tall subject at scale 1.0. NULL when the rig fails. */
FilmCast *cast_new(V3 origin, float scale);
FilmCast *cast_new_look(V3 origin, float scale, const CastLook *look);
void      cast_free(FilmCast *);

/* Secondary-motion squash: post-skin scale about the ground pivot at the
   cast origin (volume-preserving pair sy/sxz, 1 = none). Set by the gait
   from body vertical velocity; cleared by cast_pose_clear. */
void cast_set_squash(FilmCast *c, float sy, float sxz);

/* Idle pose at time t: arms swing about the shoulder, head turns slightly. Returns the number of joints moved. */
int  cast_pose_idle(FilmCast *c, float t);
float cast_breath_phase(const FilmCast *c);   /* per-cast breath phase 0..1 (deterministic) */
float cast_breath01(const FilmCast *c, float t);       /* asymmetric breathing cycle, 0..1 */

/* A HELD POSE, for the second person in a two-hander: no clip, no clock, the same body every frame of the shot.
   1 arms crossed, 2 hands in pockets, 3 turned away (shoulders and head), 4 a phone held up in both hands.
   Returns the number of joints moved; 0 or an unknown id leaves the rig at idle(t=0), which is the standing pose. */
int  cast_pose_still(FilmCast *c, int id);
int  cast_pose_at(FilmCast *c, int id, float t);
int  cast_gesture(FilmCast *c, float t, float amp);   /* a periodic move laid on top of the pose */   /* the same pose, evaluated at the film clock: limbs keep moving */

/* The skinned, posed body in world space — what the shadow pass needs so the character casts instead of floating. */
const Mesh *cast_mesh(const FilmCast *c);

/* Silhouette measurement — the object-ID technique, not a colour test.

   The standard way to measure how much of frame an object covers is an ID/mask pass: render the object flat into its own
   buffer and count it. Colour thresholds were tried first and failed here for a concrete reason: the sign's red board and
   the character's orange hair overlap in RGB, so "orange pixels" measured the set. This renders the posed body into a
   scratch frame, clears it to the far sentinel, and reads the depth buffer — anything nearer than far is the character,
   whatever colour it happens to be.

   `place` is the displacement from the point the body was BUILT on, so the measurement draws the same body the
   renderer draws: measuring an unshifted mesh against a shifted camera is how a staged subject reports an empty frame
   while standing in the middle of it. Fills the top/bottom rows, the horizontal centre column, the coverage and the
   fraction of frame height. Returns 0 when there is nothing on screen. */
int cast_boundary_clutter(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, const struct Frame *scene,
                          const uint8_t *scene_rgb, float *frac);
int cast_visibility(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, const struct Frame *scene,
                    long *vis_px, long *occ_px, long *occ_below, long *fit_px, float *frac_h);

/* THE MASK ON ITS OWN, because one scratch frame and one tolerance cannot tell two bodies apart. cast_visibility
   rasterises this body and then throws the buffer away; a caller holding both bodies needs the two depth buffers side
   by side to say which of them owns a pixel. `m` must be allocated at w x h. The yaw is an argument for the reason item
   29 measured: at yaw 0 the mask is a body the lens never drew. Returns 1 when the buffer was filled -- the pixel
   counts in CastMask say whether the body landed in the frame. */
int cast_mask_depth(FilmCast *c, Cam *cam, int w, int h, V3 place, float yaw, Frame *m);

/* ONE BODY, ATTRIBUTED.

   WHY A SECOND MASK AND NOT A BIGGER TOLERANCE. The +-10 cm band in cast_visibility exists because the mask and the
   body in the scene are the same mesh drawn into two buffers, and they disagree by a few millimetres (0.005-0.047 m
   measured on the street shot: a different draw path, not a different body). BETWEEN TWO BODIES that band is a blind
   spot of exactly its own width: at 5 cm of separation the body in front sits inside the tolerance, so the body behind
   claims the front body's pixels as its own and both read 1.00 visible. The frame is not discarded -- it is measured
   wrongly, which a gate cannot see.

   With both masks the owner of a pixel is decided by the geometry instead of by the band: whichever body's surface is
   nearer at that pixel owns it, and a separation under TOUCH_EPS is counted as `touch` rather than being silently
   rounded into visibility. `over` is the part of `hidden` that is the OTHER body, so a report can say whose occlusion
   it is. `stray` is the part of `seen` that agrees with no surface at all -- a phantom mask, which is the only thing
   that can invalidate a reading, and seen = fit + stray is the arithmetic item 29 built the veto on. */
/* The counts are the engine's WuMask, not a second struct with the same fields: the film's veto and the unit test
   must read one implementation, or one of them is a copy that will drift. */
typedef WuMask CastMask;
#define CAST_FIT_EPS   WU_MASK_FIT_EPS     /* the same 10 cm the veto has always used: two draws of one body */
#define CAST_TOUCH_EPS WU_MASK_TOUCH_EPS   /* closer than this and the depth buffer cannot say which body owns it */

/* `mask` is this body's own depth (cast_mask_depth), `other` the other body's mask or NULL, `scene` the frame that was
   drawn. Returns 1 when the mask covered at least one pixel. WU_OVL_FLAT=1 ignores `other` and restores the
   single-mask arithmetic, so a gate can run the defect and the fix in one binary. */
int cast_mask_fit(const Frame *mask, const Frame *other, const Frame *scene, int w, int h, CastMask *out);
int cast_silhouette(FilmCast *c, Cam *cam, int w, int h, V3 place,
                    int *top, int *bottom, int *cx, long *pixels, float *frac_h);

/* Read-back for tests: how many joints the rig found, and how far the hands moved between rest and the current pose. */
int   cast_joints(const FilmCast *c);
float cast_hand_lift(const FilmCast *c);

/* ---- choreography ---------------------------------------------------------------------------------

   The canned idle is not enough for a cartoon: a character has to point at the other one, lean back,
   nod on the stressed word, walk. The caller owns the pose — these read/write the rig, then
   cast_apply_pose() rebuilds the skinned mesh. The weights never leave this module. */

int   cast_joint_count(const FilmCast *c);
/* the autorig's name for joint i, or NULL — classify falls back to names because the positional pass
   put the spine on a joint that never existed */
const char *cast_joint_name(const FilmCast *c, int i);
int   cast_joint_rest(const FilmCast *c, int i, V3 *rest, int *parent);
int   cast_joint_now(const FilmCast *c, int i, V3 *pos);      /* posed position, after apply */
/* weight-averaged posed position of joint i's own vertices (the segment's visual centre): the FK
   joint sits at the parent origin for arm bones, so this is the point a QC overlay should draw */
int   cast_joint_centroid(const FilmCast *c, int i, V3 *out);
void  cast_pose_clear(FilmCast *c);
void  cast_joint_rotate(FilmCast *c, int i, float yaw, float pitch);
/* snapshot/restore the whole joint-value array (pose crossfade in toon_actor_pose): copies
   cast_joint_count values into caller buffers sized >= that count */
void  cast_values(const FilmCast *c, float *yaw, float *pitch);
void  cast_set_values(FilmCast *c, const float *yaw, const float *pitch);
int   cast_joint_rotation(const FilmCast *c, int i, float *yaw, float *pitch);
void  cast_apply_pose(FilmCast *c);

/* Draw the posed body at a world position and a yaw about y. The mesh is authored around the origin, so
   this is what puts two characters in one room without rebuilding either of them. */
int   cast_draw_at(FilmCast *c, Frame *f, Cam *cam, V3 pos, float yaw);
int   cast_draw_at_s(FilmCast *c, Frame *f, Cam *cam, V3 pos, float yaw, float dscale);

/* Translate the authored body by a delta. The film builds its body AT the spot the shot composed around, so the
   buffer the shadow pass reads is already in world space; a gait that moves the body is therefore a shift and not a
   placement, and the shadow has to be handed the same shift or the character walks out of his own shadow. */
int   cast_draw_shift(FilmCast *c, Frame *f, Cam *cam, V3 shift);

/* ---- the legs, solved ------------------------------------------------------------------------------

   A stride is not two arms swinging: it is a foot that does not slide, and the way to get that is to place the
   ANKLE and solve the knee, not to swing the whole leg about the hip. The engine's two-bone solver (`ik2`, in
   `wu_ik`) closes a limb analytically in a plane; a leg in a walk moves in the sagittal plane, so the plane is
   (z, y) and the solve is exact rather than iterative.

   The rig is found by NAME: `skin_autorig`'s joint order is that module's business, not this one's. Sides are
   0 = left, 1 = right. */

/* Which joints the leg/arm is. Returns 0 when the rig has no such names (a body the autorig resolved differently). */
int   cast_leg_joints(const FilmCast *c, int side, int *hip, int *knee, int *ankle);
/* The arm is a CHAIN of three joints (upper, lower, hand) and solve_pose() gives each joint its own ABSOLUTE angle,
   so an arm that swings has to write all three: rotating the shoulder alone moves the shoulder and leaves the rest of
   the arm hanging where it was. That is the rig's convention, not a bug — the first arm swing travelled 5 mm and the
   measurement is the only reason it was noticed. */
int   cast_arm_joints(const FilmCast *c, int side, int *upper, int *lower, int *hand);

/* Put one ankle at (target_z, target_y) in the body's own frame and solve the knee for it. Both rotations are
   written to the rig; the caller still calls cast_apply_pose(). Returns how far the ankle missed the target, in
   metres — 0 when the target was inside the leg's reach, and the straightening distance when it was not. A caller
   that ignores the return value cannot tell a solved step from a skate. */
float cast_leg_ik(FilmCast *c, int side, float target_z, float target_y);

/* The scale the body was built at — mouth offsets and joint classification are in these units. */
float cast_scale(const FilmCast *c);

#endif /* FILM_CAST_H */
