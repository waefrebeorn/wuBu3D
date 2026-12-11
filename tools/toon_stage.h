#ifndef TOON_STAGE_H
#define TOON_STAGE_H
/* toon_stage.h -- everything one frame of the toon staging loop touches outside itself. toon.c's main was a
   1400-line function with the shot loop inline; the loop body now lives in toon_stage.c and reads its state
   through this struct (the FilmDrawReq pattern from film_cut). Locals the loop itself declares (the shot copy,
   placements, envelope values, camera) stay local to the staged frame. */
#include "../src/wu_render.h"   /* Frame */
#include "../src/wu_y4m.h"      /* Y4mWriter */
#include "../src/wu_film.h"     /* WuFilm */
#include "film_sets.h"          /* FilmSets */
#include "toon_actor.h"         /* Actor */
#include "film_dog.h"           /* Dog */
#include "film_monitor.h"       /* Monitor */
#include "film_keyboard.h"      /* Keyboard */
#include "../src/wu_light.h"     /* WuRig */
#include "../src/wu_camera.h"    /* Cam */
#include "../src/wu_math.h"      /* V3 */

typedef struct {
    Frame *f;
    Frame *fo;
    Y4mWriter *yw;
    FilmSets *sets;
    Actor *A, *B;
    Dog *dog;              /* built lazily on the first shot that stages one (film_dog) */
    Monitor *mon;          /* the screen in the set, likewise lazy (film_monitor) */
    Keyboard *kb;          /* the keyboard platform, likewise lazy (film_keyboard) */
    int prop_dog_pose;     /* toon_props pre/post scratch (set in pre, read in post) */
    V3 prop_dog_pos;
    float prop_dog_yaw;
    int prop_kb_on;
    float prop_sit_on;   /* ledge-seat raise (set in pre, read in post) */
    V3 prop_kb_pos;
    float prop_kb_yaw, prop_kb_tilt, prop_kb_press;
    float prop_uw;         /* underwater amount resolved this frame (shot field or WU_UW_TEST) */
    WuRig *rig;
    float *lin;
    float *glow_gain;
    WuFilm *fl;
    int frames;
    float total;
    int SS;
    int k0;      /* first frame of the requested range (wet-debug samples it) */
    int W, H, RW, RH;   /* output and supersampled frame sizes (main locals in toon.c) */
    float INK_W;       /* outline width in device px */
    int card_mode;     /* caption lane selector (main local in toon.c) */
    int done;      /* the loop body asked to stop: end of film, bad shot record, or a failed frame write */
    int have_prev; /* a previous frame was actually rendered (held-frame reuse is only sound then) */
    int last_k;    /* the last rendered frame index */
    int last_shot; /* the last rendered shot index */
    int nowrite;      /* rasterise normally but suppress the y4m write (pre-roll seed frame) */
    int preroll;      /* pose-only pass: advance integrator state (head spring, crossfade) without rasterising */
    int held_count;/* frames written without rendering (on-twos holds) */
    int *drawn;    /* main's drawn-frame counter (incremented by the loop body, read by the tail) */
    Cam c;         /* the solved lens for this frame (toon_camera.c writes, the draw half reads) */
    V3 pa, pb;     /* cast placements for this frame */
    float ayaw, byaw, envA, envB, envA1, envB1;   /* envA1/envB1: lead envelope (t + 4 frames) for anticipation */
    float env;       /* raw envelope value at the frame clock (camera half computes, draw half reads) */
    int prof;        /* WU_PROF phase timing on/off */
    double pt0, pt1; /* profile timers crossing the camera/stage boundary */
} ToonStageCtx;

void toon_stage_frame(ToonStageCtx *x, int k);

extern int g_labels;
extern int g_planar_shadow;

/* Camera solve constants (values unchanged): the reframe cache capacity (shots, indexed
   by shot & (CAM_RF_N-1)) and the ladder aim curve (want fraction where the aim starts
   lifting, the span to full head aim, and the head-top aim height for tight shots). */
#define CAM_RF_N          128
#define CAM_FULL_DEG      360.0f /* full circle: both fov half-angle conversions */
#define LADDER_WANT_LO    0.30f
#define LADDER_WANT_SPAN  0.35f
#define LADDER_AIM_HEAD   1.62f

#endif
