/* toon_vis.h - the visibility and composition measurements, out of toon.c.

Both numbers are properties of a FINISHED frame, and until item 29 the host did not treat them that way: the
visibility line was measured before the second actor was drawn and from a mask rasterised at yaw 0, and the
composition line read the colour buffer before shade_pass had written it. They moved here so the ordering rule
lives in one place: measure the frame you shipped, from the body you drew.

This is also where toon.c's overage went -- the block was 55 of the 610 lines that failed size_gate.
*/
#ifndef TOON_VIS_H
#define TOON_VIS_H

#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_math.h"
#include "film_cast.h"
#include "toon_actor.h"
#include "film_gait.h"        /* gait_cycle: the loop's per-shot gait phase seed */
#include "film_sets.h"
#include "../src/wu_film.h"
#include "../src/wu_cut.h"

/* Which shot of which film is being measured, so a failing line names the frame a reader has to look at. */
typedef struct { unsigned frame; int shot; } ToonVisId;

/* A MASK THAT DOES NOT LAND ON THE DRAWN BODY IS A PHANTOM. 0.90 leaves room for antialiased edges and the
   millimetre-scale difference between two draw paths into one depth buffer; the observed failures sit at 0.61 and
   0.01, so the threshold is nowhere near either cluster. One constant, because the report's veto and the solver's
   veto have to be the same veto -- otherwise the search optimises a body the verdict would have discarded. */
#define TOON_VIS_FIT_FLOOR 0.90f

/* One measured body: what the mask covered, what the depth buffer hid, how much of the hidden part sat below the
   frame's midline, how much of the mask landed on the drawn body, and its height as a fraction of the frame. */
typedef struct {
    long  seen, hidden, below, fit;
    long  over, stray, touch; /* hidden behind the OTHER body / agreeing with no surface / touching it */
    float fh;
    /* THE FRACTION OF THE BODY'S PROJECTED BOX THAT LANDS INSIDE THE FRAME. A mask only contains in-frame pixels, so
       without this a body half outside the edge reads as fully visible -- measured: a clipped second person scored 1.00
       and the solver called the shot clear. Clip first, then measure (docs/research/CROP_BLIND_METRIC.md). 1.0 means no
       clipping, or nothing projected. */
    float crop;
    int   ok;                 /* the cast drew something, and it did not cover the whole frame */
} ToonVisBody;

/* Measure both actors in one finished frame, at the yaw each was drawn at, from the marks they were drawn at.
   Returns how many bodies were drawn. The report and the reframe solver both call this, so the instrument that
   scores a shot and the instrument that grades it cannot disagree about what was staged.

   BOTH MASKS GO IN, so a pixel that one body stands in front of is attributed to that body rather than to a
   tolerance: each body's own depth buffer says which of them owns the pixel (cast_mask_fit). Before that, two people
   6 cm apart each claimed the other's pixels -- the 10 cm band that absorbs "the same body drawn twice" swallowed
   both -- and both read 1.00 visible while one stood in front of the other. `over` names the occlusion; `touch`
   counts the pixels where the two surfaces are closer than a depth buffer can separate. */
int toon_vis_measure(const Frame *f, Cam *c, int W, int H,
                     Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw, ToonVisBody out[2]);

/* WHOSE VISIBILITY A NUMBER DESCRIBES. The larger drawn body, because a two-pixel speck of the other actor scores
   1.00 and would outrank a properly framed subject -- but fit is a VETO per body, not on the frame: a body whose
   mask lands on the scenery is not a candidate, and the other body is taken when only it fits. Returns 0 or 1 (the
   index into the two bodies), or -1 when neither body can be believed. */
int toon_vis_pick(const ToonVisBody b[2]);

/* The solver's deterministic negative control: a synthetic A-small/B-large pair through the WU_RF_BODYA veto and
   toon_vis_pick. Returns 0 when it picks B (correct), 1 under WU_RF_BODYA=1 (the control that must fail). */
int toon_rf_selftest(void);

/* Body's visibility, 0 when nothing was drawn. */
float toon_vis_value(const ToonVisBody *b);

/* WHAT IS SEEN. Both actors are measured at the yaw the lens drew them at, after both are in the depth buffer;
   the larger body counts, because a two-pixel speck of B scores 1.00 and would outrank a properly framed A.
   A reading whose mask does not agree with the drawn body's depth is printed as invalid and NOT as a number:
   it is the silhouette of a pose the frame does not contain.

   Returns 1 if some actor was measured with a mask that fits the drawn body. */
int toon_vis_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                    Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw);

/* WHAT IS BEHIND HIM. Must be called on the graded colour buffer (after shade_pass and the film's post), because
   before that the actor's pixels still hold the set's background: six attempts read a constant luma of 37.0 on
   every frame of every film, which is the machine telling you it read a buffer nobody had written.
   Returns 1 if an outline was measured, 0 if the cast drew nothing. */
int toon_clutter_report(const Frame *f, Cam *c, int W, int H, ToonVisId id,
                        Actor *A, V3 pa, float ayaw, Actor *B, V3 pb, float byaw);

/* ---- which frames anyone should look at -------------------------------------------------------------

   vis_gate chose six frames per film by index, a property of the film's LENGTH: on the four reels those six landed
   in 24 of 67 shots, never once in shot 0, and 43 shots were never measured while the gate printed PASS. The frames
   come out of the cut now (cut_plan, wu_cut.c) and this is the printing of them, so the gate reads a plan instead of
   inventing indices.

   toon_vis_plan prints one `plan frame <f> shot <s>` line per sample and a `plan:` summary; it renders nothing.
   toon_vis_args reads the host's three frame arguments in one place: --from=k, --to=k and --frames=12,40,88, where a
   frame list sets the range to its own ends so one process renders exactly the frames a gate named. Returns how many
   frames were named (0 = a plain range). */
int toon_vis_plan(const WuCut *cut, float fps, int per_shot, int total_frames);
int toon_vis_args(int argc, char **argv, int *k0, int *k1, int *list, int max);
int toon_vis_frames(const char *spec, int *out, int max);
int toon_vis_wanted(const int *list, int n, int frame);

/* ---- the reframe decision ---------------------------------------------------------------------------

   THE BUG THIS EXISTS TO END. The host picked a shot's orbit angle on the first frame of that shot IT HAPPENED TO
   RENDER, from that frame's lens and that frame's mark, and remembered the angle for the shot. So `./film10
   --from=110 --to=110` and frame 110 of a full render were two different pictures: shot 0 of ./film10 chose 0 deg
   when frame 0 was rendered first (0.51 visible by frame 110, most of the body behind the bench) and 50 deg when
   frame 110 was rendered first (1.00 visible). The film's camera depended on which frame the process was asked for.
   Standing room had the same shape and worse: it moved the mark for the ONE frame that triggered the search.

   The decision is a property of the SHOT now. solve() measures the first, middle and last frame of the shot for each
   orbit angle and keeps the first angle that clears 0.90 at ALL THREE; when none does it walks the mark toward the
   lens in half-metre steps (placeholder marks only) and measures again. out->az and out->off_x/off_z are then
   applied to every frame of the shot, so the answer no longer depends on render order.

   WHICH BODY IS PROTECTED. Item 30's solver took one Actor and protected him for the whole shot, while the verdict
   takes the larger body that fits the frame. On `why` shot 3 that meant the solver scored A at 0.93 and orbited the
   camera -25 degrees, while every frame's verdict named B at 1.00 -- the camera moved 25 degrees to rescue a body the
   gate was not grading, and the number the autofix line printed described nobody in the report. The solver now
   places both bodies (toon_cast_place), measures both per sample (toon_vis_measure) and scores the sample with the
   same pick the report uses (toon_vis_pick), so the number it prints is the number the frame will be graded on.
   out->who names the body it protected, and the standing-room offset is applied to THAT body's mark. */
typedef struct {
    const FilmShot *shot;        /* the shot's authored record (camera, fov, set) */
    const FilmSets *sets;
    Actor *actor;                /* the lead (A): walks his authored path */
    Actor *actor_b;              /* the second body (B), standing on the shot's look point */
    int   pose_b;                /* the pose B is drawn in */
    float byaw;                  /* the yaw B is authored at */
    int   index, W, H;
    int   placeholder;           /* the row carried the (40,40) mark: standing room may move it */
    int   pose;                  /* the pose the shot draws the protected actor in (toon_actor_pose) */
    int   night;
    float dur;                   /* seconds */
    float t0;                    /* absolute film time the shot starts */
    float ax, az, bx, bz;        /* the two marks */
    float cx, cz;                /* the second framing mark (derived framing holds either) */
    float bx2, bz2;              /* B's end mark: probe places B on his walk, as the loop draws him */
    float stand_y;               /* the surface the cast stands on in this set */
    float ayaw;                  /* the yaw the body will be drawn at */
    float ayaw1;                 /* head-turn end yaw (0 = no turn); probe interpolates ayaw->ayaw1 at sample u,
                                    exactly as toon_stage does per frame (hold 0.34, smoothstep over 0.30) */
    float motion;                /* the lens dial */
    float want;                  /* the authored frame fraction (the size ladder); 0 = host has no ladder */
    int   want_on;               /* the host HAS a ladder (TOON_SHOT_WANT in the camera TU); carried because the
                                    per-film script header never reaches toon_vis.c, so the define is absent here */
    int   ins;                   /* the shot is an insert (want < 0); same reason, same carrier */
    float roll;               /* Dutch tilt degrees (probe must roll the same way) */
    float fps;                /* film frame rate: probe samples land on the frames the loop draws (see rf_worst) */
    int   hold;               /* shot hold (frames per drawing): probe samples quantize like the shipped pose */
    const WuFilm *fl;         /* the film: probe samples the caption envelope at sample time, as the loop does */
    int   talker;             /* who speaks (sh->talker): gates the envelope per body, as the loop does */
    const float *glow_gain;
} ToonReframeReq;

typedef struct {
    float az;                    /* orbit angle about the shot's mid mark, radians */
    float off_x, off_z;          /* standing room, metres, applied to every frame's mark */
    float vis;                   /* worst-case visibility over the shot's samples */
    int   samples;               /* samples measured per candidate (0 = the shot had no cast) */
    int   room;                  /* half-metre steps the mark was moved */
    char  who;                   /* 0 = A's mark carries the standing-room offset, 1 = B's (placement) */
    char  vis_who;               /* 0 = the printed number is A's visibility, 1 = B's */
    float worst_u;               /* shot-local progress of the sample the worst number came from */
} ToonReframe;

/* The size ladder (eye distance + aim for the authored frame fraction), shared by the shipped camera and the
   reframe solver's probe: the search must measure the camera the frame ships, ladder included. */
void toon_ladder_apply(Cam *c, const float look[3], float ax, float az, float want, float fov, int W, int H);

/* Returns 1 when a decision was made (out is complete), 0 when the shot had no cast to measure and the caller must
   keep the authored camera. */
int toon_reframe_solve(const ToonReframeReq *rq, ToonReframe *out);

#endif /* TOON_VIS_H */
