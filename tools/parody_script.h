/* parody_script.h — parody-frame reconstruction batch 1: framing archetypes copied from the
   whole-series recap corpus (docs/research/PARODY_FRAMES.md).

   Mark semantics (toon_lens.h toon_cast_place): A walks (ax,az)->(bx,bz) over the shot, B stands
   at (cx,cz). Static A therefore sets start=end; a parked B goes to (-12,-12) (an authored mark
   past the set edge), never (40,40) — that placeholder snaps B a shoulder-width from A, in frame.
   TOON_NO_CAM_MOTION keeps the lens authored; want=-1 marks inserts (toon_insert.h) which the
   aim solver, autofix and feet-descent all leave alone; head_frame shots are solved last from
   the head measurement (toon_camera.c). Designated initializers: the record grows by appends. */
#ifndef PARODY_SCRIPT_H
#define PARODY_SCRIPT_H

#define TOON_NO_CAM_MOTION 1
#define TOON_SHOT_WANT 1
#define TOON_SHOT_N 19
#define TOON_W 540
#define TOON_H 960
#define TOON_ENV_RATE 60
#define TOON_TOTAL 18.000f
#define TOON_ENV_N 0

#include "toon_shot.h"

/* A static at (ax,az); B parked off-set at (-12,-12) unless a shot says otherwise via .cx/.cz */
#define P_BASE(ax_, az_, ay_) \
    .set = 5, .dur = 1.000f, .light_strength = 0.850f, .light_dist = 14.0f, .expo = 0.660f, \
    .tag_a = "", .tag_b = "", .panel = "", .line = 0, .talker = 0, \
    .ax = (ax_), .az = (az_), .bx = (ax_), .bz = (az_), .ayaw = (ay_), \
    .cx = -12.0f, .cz = -12.0f, .byaw = 0.0f, .pose_a = 0, .pose_b = 0

static const ToonShot TOON_SHOT[19] = {
    /* A1 ECU face-fill (ref ~18.2s): native head solve, fill 0.80 */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {0.150f, 1.620f, 0.780f}, .look = {0.150f, 1.560f, 0.150f}, .fov = 40.0f,
      .head_frame = 1, .head_fill = 0.800f },
    /* A2 worm's-eye (ref ~13.9s): insert, low lens looking up, subject towers against sky */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {0.150f, 0.180f, 3.400f}, .look = {0.150f, 2.100f, 0.150f}, .fov = 50.0f,
      .want = -1.0f },
    /* A3 over-shoulder FG (ref ~50.0s): B back-to-lens FG right-of-frame (screen-right is world -x
       on this lens), A beyond left; pose_b=1 keeps the reframe solver off the authored two-shot */
    { P_BASE(-0.450f, -0.900f, 0.100f),
      .cam = {0.100f, 1.520f, 3.000f}, .look = {-0.050f, 1.400f, -0.200f}, .fov = 44.0f,
      .cx = 0.550f, .cz = 0.900f, .byaw = 3.14159f, .pose_b = 1, .want = -1.0f },
    /* A4 torso fragment, no head (ref ~21.6s): insert, chest fills width, head cropped */
    { P_BASE(0.150f, 0.150f, 0.000f),
      .cam = {0.150f, 1.320f, 1.650f}, .look = {0.150f, 1.040f, 0.150f}, .fov = 36.0f,
      .want = -1.0f },
    /* A5 extreme face fragment (ref ~68.6s): insert lens at eye level, face cropped all edges
       (the head solve centres the skull; an authored insert can sit on the eye line) */
    { P_BASE(0.150f, 0.150f, 0.000f),
      .cam = {0.150f, 1.760f, 0.680f}, .look = {0.150f, 1.740f, 0.150f}, .fov = 30.0f,
      .want = -1.0f },
    /* A6 wide establishing (ref ~39.6s): insert, subject tiny in geography */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {3.400f, 2.600f, 7.500f}, .look = {0.000f, 1.000f, -2.000f}, .fov = 50.0f,
      .want = -1.0f },
    /* A7 profile duo (ref ~34.4s): profiles facing across the lens, faces cropped by the frame
       edges (portrait width at 2 m is ~0.9 m, so the duo stands +-0.5 m) */
    { P_BASE(-0.380f, 0.000f, 1.57080f),
      .cam = {0.000f, 1.450f, 2.300f}, .look = {0.000f, 1.320f, 0.000f}, .fov = 42.0f,
      .cx = 0.380f, .cz = 0.000f, .byaw = -1.57080f, .pose_b = 1, .want = -1.0f },
    /* A8 back-of-head POV (ref ~19.2s): A's back FG lower frame, B small beyond his shoulder
       (on-axis B hides behind A entirely — measured) */
    { P_BASE(0.000f, 1.300f, 3.14159f),
      .cam = {0.000f, 1.620f, 3.000f}, .look = {-0.150f, 1.350f, -3.000f}, .fov = 44.0f,
      .cx = 1.350f, .cz = -2.200f, .byaw = 0.0f, .pose_b = 1, .want = -1.0f },
    /* B1 inverted roll (ref ~16.4s): the fall shot turned upside-down, roll 165 */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {0.150f, 1.500f, 3.400f}, .look = {0.150f, 1.300f, 0.150f}, .fov = 44.0f,
      .want = -1.0f, .roll = 165.0f },
    /* B2 corridor charge (ref ~40.7s): telephoto stack — far lens (fov 24 at 12 m), walker on the
       axis, crowd ranks compressed behind him (compression is distance, not focal length) */
    { P_BASE(0.150f, -6.000f, 0.000f),
      .bx = 0.150f, .bz = 1.000f, .pose_a = 4, .crowd = 48,
      .cam = {0.150f, 1.450f, 9.500f}, .look = {0.150f, 1.200f, -2.000f}, .fov = 24.0f,
      .want = -1.0f },
    /* B3 crowd plaza wide (ref ~29.6s): elevated wide over the ranks */
    { P_BASE(0.000f, 0.000f, 0.400f),
      .crowd = 64,
      .cam = {1.500f, 3.400f, 7.500f}, .look = {0.000f, 0.900f, -2.000f}, .fov = 50.0f,
      .want = -1.0f },
    /* B4 underwater head ECU (ref ~34.6s block): head solve inside the water volume, bubbles up */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {0.150f, 1.620f, 0.780f}, .look = {0.150f, 1.560f, 0.150f}, .fov = 40.0f,
      .head_frame = 1, .head_fill = 0.700f, .uw = 1.0f },
    /* B5 boots fragment (ref ~4.6s): legs and street only, torso/head out of the top */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {0.150f, 0.620f, 1.700f}, .look = {0.150f, 0.350f, 0.150f}, .fov = 42.0f,
      .want = -1.0f },
    /* C1 location card on a wide (ref ~51.8s block): lower-third rides the establishing shot */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {3.400f, 2.600f, 7.500f}, .look = {0.000f, 1.000f, -2.000f}, .fov = 50.0f,
      .want = -1.0f, .loc = "SAKURA KINGDOM|CAPITAL OF THE CHERRY BLOSSOM KINGDOM",
      .loc_t0 = 0.050f, .loc_dur = 0.900f },
    /* C2 name card on a close-up introduction (ref frame 1554): the Dalton device — card low over
       the chin of a shouting ECU. Ours is plated where the ref is bare text (legibility delta). */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {0.150f, 1.620f, 0.780f}, .look = {0.150f, 1.560f, 0.150f}, .fov = 40.0f,
      .head_frame = 1, .head_fill = 0.650f,
      .loc = "THE CAPTAIN|OF THE S.S. JOLLY", .loc_t0 = 0.050f, .loc_dur = 0.900f },
    /* D1 logo bumper join (ref ~22s block): circular vignette + centred title over a wide */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .cam = {3.400f, 2.600f, 7.500f}, .look = {0.000f, 1.000f, -2.000f}, .fov = 50.0f,
      .want = -1.0f, .bump = "ONE PIECE", .bump_t0 = 0.050f, .bump_dur = 0.900f },
    /* E1 held-poster insert (ref frame 1801): poster fills ~90% of frame, tilted, cropped;
       card cradled in both hands, camera tight on the paper. roll carries the tilt. */
    { P_BASE(0.150f, 0.150f, 0.000f),
      .pose_a = 0, .poster_on = 1.0f, .roll = 12.0f,
      .cam = {0.200f, 1.350f, 1.000f}, .look = {0.150f, 0.960f, 0.240f}, .fov = 40.0f,
      .want = -1.0f },
    /* E2 dangling boots (ref frame 158): seated on a ledge, legs hanging, toes down over the
       ground — low insert on the boots only. Legs via cast_leg_ik seated target (batch 10). */
    { P_BASE(0.150f, 0.150f, 0.300f),
      .pose_a = 9, .sit_on = 0.55f,
      .cam = {0.650f, 0.950f, 1.850f}, .look = {0.150f, 0.780f, 0.320f}, .fov = 42.0f,
      .want = -1.0f },
    /* F1 B-face close-up (GAPS E subject key): head_frame on actor B -- the lens solves from B's mark/yaw,
       so the OTHER man's face fills the frame. Refusal mode: head_b=0 would frame A at (0.15,0.15). */
    { P_BASE(0.150f, 0.150f, 0.100f),
      .pose_b = 6, .cx = 1.350f, .cz = -2.200f, .byaw = 0.300f,
      .cam = {1.350f, 1.620f, -0.600f}, .look = {1.350f, 1.560f, -2.200f}, .fov = 40.0f,
      .head_frame = 1, .head_b = 1, .head_fill = 0.800f },
};
#undef P_BASE

static const ToonEnvSpan TOON_ENV_SPAN[1] = { { 0, 0 } };
static const float TOON_ENV[1] = { 0.0f };
#define TOON_CAPTION_N 0
static const ToonCaption TOON_CAPTION[1] = { { "", 0.0f, 0.0f } };

#endif
