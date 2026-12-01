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
#include "film_sets.h"
#include "../src/wu_film.h"
#include "../src/wu_cut.h"

/* Which shot of which film is being measured, so a failing line names the frame a reader has to look at. */
typedef struct { unsigned frame; int shot; } ToonVisId;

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
   applied to every frame of the shot, so the answer no longer depends on render order. */
typedef struct {
    const FilmShot *shot;        /* the shot's authored record (camera, fov, set) */
    const FilmSets *sets;
    Actor *actor;                /* the cast whose visibility is being protected */
    int   index, W, H;
    int   placeholder;           /* the row carried the (40,40) mark: standing room may move it */
    int   pose;                  /* the pose the shot draws the protected actor in (toon_actor_pose) */
    int   night;
    float dur;                   /* seconds */
    float t0;                    /* absolute film time the shot starts */
    float ax, az, bx, bz;        /* the two marks */
    float cx, cz;                /* the second framing mark (derived framing holds either) */
    float stand_y;               /* the surface the cast stands on in this set */
    float ayaw;                  /* the yaw the body will be drawn at */
    float motion;                /* the lens dial */
    const float *glow_gain;
} ToonReframeReq;

typedef struct {
    float az;                    /* orbit angle about the shot's mid mark, radians */
    float off_x, off_z;          /* standing room, metres, applied to every frame's mark */
    float vis;                   /* worst-case visibility over the shot's samples */
    int   samples;               /* samples measured per candidate (0 = the shot had no cast) */
    int   room;                  /* half-metre steps the mark was moved */
} ToonReframe;

/* Returns 1 when a decision was made (out is complete), 0 when the shot had no cast to measure and the caller must
   keep the authored camera. */
int toon_reframe_solve(const ToonReframeReq *rq, ToonReframe *out);

#endif /* TOON_VIS_H */
