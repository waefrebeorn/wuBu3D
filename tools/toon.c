/* clock_gettime is POSIX, and -std=c11 hides it unless the feature macro is set before every include. */
#define _POSIX_C_SOURCE 200809L
/* toon.c — the cartoon host.

film_cut renders a film whose content is one set, one camera and one character. A cartoon needs
three things it cannot express: more than one character in a shot, choreography the shot list can
name (point, shrug, walk, talk), and mouths that open on the actual syllables of the voice track.

So this host owns the staging: every shot carries where each actor stands, where it walks to, what
it is doing, and who is speaking. The edit itself — durations, captions, cue track — is still the
engine's WuFilm, because two copies of the schedule is the bug this tree keeps deleting.

The mouth is not a shader trick. The body carries eyes only (CastLook.face == 2) and the mouth is a
separate box, scaled in y by the RMS envelope of the line it is speaking, sampled at 60 Hz from the
real TTS wav by the Python that generated this script. A mouth that never closes or never opens is
the failure mode; the envelope is measured, so it does both.
*/
#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_light.h"
#include "../src/wu_frame.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_math.h"
#include "../src/wu_glow.h"
#include "../src/wu_y4m.h"
#include "../src/wu_shadow.h"
#include "../src/wu_text.h"

/* The projected silhouette is OFF by default. It draws the whole body flattened onto the road and, at the near-vertical
   key these lenses use, the projection is a wide rectangle lying behind the feet -- a grey slab on the pavement, which is
   what "odd lighting" looked like in the render. The contact blob does the grounding the silhouette was there for, and the
   set's own shadow map still handles anything with a real footprint. Set to 1 to bring the projection back. */
static int g_planar_shadow = 0;


#include "../src/wu_text.h"
#include "film_light.h"
#include "film_post.h"
#include "film_finish.h"
#include "film_sets.h"
#include "film_cast.h"
#include "film_framing.h"
#include "toon_hud.h"
#include "toon_titles.h"
#include "toon_sky.h"
/* The host is one file; the film is a generated header. `make short` compiles the same host against another
   script, which is the whole point of keeping the edit out of the renderer. */
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#ifndef TOON_FPS
#define TOON_FPS 30
#endif
#define FPS TOON_FPS

typedef struct {
    FilmCast *c;
    Mesh      mouth;
    float     s;          /* the scale the body was built at */
    int       arm_l, arm_r, head, spine, leg_l, leg_r;
} Actor;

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

static Actor *actor_new(const CastLook *look, float scale)
{
    Actor *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->c = cast_new_look(v3(0, 0, 0), scale, look);
    if (!a->c) { free(a); return NULL; }
    a->s = cast_scale(a->c);
    classify(a);
    /* one mouth, authored at the origin with a half-height of 0.05 m; the pose scales it. */
    mesh_init(&a->mouth);
    mk_box(&a->mouth, v3(0, 0, 0), v3(0.044f * a->s, 0.050f, 0.012f * a->s), 60, 36, 40);
    return a;
}

/* Poses. Every one of them is a function of time so nothing in the film is a still that got held. */
enum { P_STAND = 0, P_TALK, P_POINT, P_SHRUG, P_WALK, P_LEAN, P_LISTEN };

/* One dial for everything that moves inside a shot: the lens travel, the handheld sway and the body's idle. */
/* Reframing a shot that hides its subject is ON by default. A fix that only runs when someone remembers an environment
   variable is not a fix: the 0.01 shot shipped every time nobody set it. WU_NO_AUTOFIX is the escape hatch for gates that
   need the authored camera exactly (the street gate compares byte-for-byte against an unsplit build, and a reframe that
   depends on a depth measurement is not byte-stable across build layouts). */
static int autofix_on(void)
{
    return getenv("WU_NO_AUTOFIX") == NULL;
}

static float motion_dial(void)
{
    /* 5.0, and the number it buys is the point: 2.86 mean absolute frame difference inside a shot, against a form floor of
       2.67 and a median of 6.80. Five is where the picture starts moving like a film instead of a still with a camera on it;
       ten would reach the median and look like an earthquake, because what moves in the references is the PERFORMANCE --
       hands, weight shifts, cloth -- not the lens. The remaining gap to 6.8 is animation work, and buying it with camera
       travel would be gaming my own instrument. */
    const char *e = getenv("WU_MOTION");
    return (e && *e) ? (float)atof(e) : 5.0f;
}

static void pose_actor(Actor *a, int pose, float t, float env)
{
    float s = a->s;
    cast_pose_clear(a->c);
    float sway = sinf(t * 1.7f) * motion_dial();   /* the body moves at the same dial as the lens */
    float sway2 = sinf(t * 2.3f + 0.7f) * motion_dial();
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
        float ph = t * 5.6f;
        cast_joint_rotate(a->c, a->leg_l, 0.55f * sinf(ph), 0);
        cast_joint_rotate(a->c, a->leg_r, -0.55f * sinf(ph), 0);
        cast_joint_rotate(a->c, a->arm_l, -0.40f * sinf(ph), -0.10f);
        cast_joint_rotate(a->c, a->arm_r, 0.40f * sinf(ph), -0.10f);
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
static void actor_draw(Actor *a, Frame *fr, Cam *cam, V3 pos, float yaw, float open)
{
    cast_draw_at(a->c, fr, cam, pos, yaw);
    /* The mouth is placed from the BODY GEOMETRY, not from the rig: the auto-rig puts its head joint at
       (0.00, 1.61, 0.11), 11 cm behind the face, and anchoring the mouth there floated it in front of the
       chin. The head box is authored at 1.52 with a half extent of 0.18, so the mouth lives at 1.462 on
       z = 0.19 — the numbers the face is actually built from. */
    /* the jaw has to stop at the chin: 0.030 + 0.050 put the open mouth below the head box, which reads as a
       hole in the neck. 0.026 + 0.034 keeps the lowest edge at 1.338 against a chin at 1.340. */
    /* Anchored to the head film_cast now builds: 4 studs of torso/legs up (4 x 0.34), a head half-height of 0.30, and
       the mouth sits 0.44 of a head below its centre on a front face at z = 0.17. The old 1.452 / 0.205 belonged to a
       head that no longer exists and put the animated mouth at hip height. */
    float hh = 0.022f + 0.030f * open;
    V3 local = v3(0.0f, (1.36f + 0.30f - 0.132f) * a->s - hh, 0.181f * a->s);
    M4 base = m4_trs(pos, yaw, 1.0f);
    V3 w = m4_point(base, local);
    M4 m = m4_trs(w, yaw, 1.0f);
    m.m[5] = hh / 0.05f;
    draw_mesh_deferred(fr, cam, &a->mouth, m, 0);
}



static float env_at(const ToonShot *sh, float local)
{
    if (sh->line < 0 || sh->line >= TOON_ENV_N) return 0.0f;
    float u = local - sh->line_t0;
    if (u < 0.0f) return 0.0f;
    const ToonEnvSpan *sp = &TOON_ENV_SPAN[sh->line];
    int k = (int)(u * (float)TOON_ENV_RATE);
    if (k < 0 || k >= sp->n) return 0.0f;
    return TOON_ENV[sp->off + k];
}

/* fade from black in and to black out: a cartoon that cuts from a black frame to a lit one at 30 fps
   reads as a dropout, not as an opening. */
static void fade(Frame *f, float k)
{
    if (k >= 0.999f) return;
    if (k < 0.0f) k = 0.0f;
    size_t n = (size_t)f->w * f->h * 3;
    for (size_t i = 0; i < n; ++i) f->rgb[i] = (uint8_t)((float)f->rgb[i] * k);
}

/* PHASE TIMER. gprof on this binary has twice named a function for time that belonged to inlined code next to
   it (a stale gmon.out, and an audio mixer that film10 never calls). These are wall-clock numbers taken inside the
   frame, so they cannot be attributed to the wrong symbol: WU_PROF=1 ./film10 ... prints one line per frame. */
static double wu_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9; }
#define WU_PROF_PHASE 1

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "toon.y4m";
    const char *wav = argc > 2 ? argv[2] : "toon_cues.wav";
    /* --from=k --to=k renders a frame range: checking one still per shot is how a shot list is judged,
       and re-rendering 47 s for one bad camera is how an afternoon disappears. */
    int k0 = 0, k1 = -1;
    for (int i = 3; i < argc; ++i) {
        if (!strncmp(argv[i], "--from=", 7)) k0 = atoi(argv[i] + 7);
        else if (!strncmp(argv[i], "--to=", 5)) k1 = atoi(argv[i] + 5);
    }

    const int W = TOON_W, H = TOON_H;
    WuFilm *fl = film_new(TOON_SHOT_N + 4, (float)FPS);
    if (!fl) { printf("toon: no film\n"); return 1; }
    for (int i = 0; i < TOON_SHOT_N; ++i) {
        const ToonShot *ts = &TOON_SHOT[i];
        FilmShot s;
        memset(&s, 0, sizeof s);
        s.set = ts->set;
        s.cam[0] = ts->cam[0]; s.cam[1] = ts->cam[1]; s.cam[2] = ts->cam[2];
        s.look[0] = ts->look[0]; s.look[1] = ts->look[1]; s.look[2] = ts->look[2];
        s.fov_deg = ts->fov;
        s.cue = WU_CUE_NONE; s.cue_gain = 0.0f;
        s.light.strength = ts->light_strength;
        s.light.dist = ts->light_dist;
        if (film_add(fl, ts->dur, 1, &s) < 0) { printf("toon: shot %d rejected\n", i); return 1; }
    }
    for (int i = 0; i < TOON_CAPTION_N; ++i)
        film_caption(fl, TOON_CAPTION[i].text, TOON_CAPTION[i].t0, TOON_CAPTION[i].t1 - TOON_CAPTION[i].t0);

    const float total = film_duration(fl);
    const int frames = (int)(total * FPS + 0.5f);
    printf("toon: %d shots, %.2f s, %d frames at %dx%d/%d fps\n", film_count(fl), (double)total, frames, W, H, FPS);

    Frame f;
    if (!frame_alloc(&f, W, H, 1)) { printf("toon: no frame\n"); return 1; }
    Y4mWriter yw;
    if (!y4m_open(&yw, out, W, H, FPS, 1)) { printf("toon: cannot open %s\n", out); return 1; }
    FilmSets *sets = film_sets_new();
    if (!sets) { printf("toon: no set\n"); return 1; }
    float glow_gain[3] = { 1.5f, 0.95f, 0.92f };
    float *lin = malloc((size_t)W * H * 3 * sizeof(float));
    if (!lin) return 1;

    CastLook james, wubu;
    cast_look_default(&james);
    james.face = 2;
#ifdef TOON_HAIR
    james.hair_style = TOON_HAIR;         /* 1 curly, 3 bob, 4 spiky, 5 side-part */
#endif
#ifdef TOON_MOOD
    james.mood = TOON_MOOD;               /* per-film emotional register: 1 sad, 2 angry, 3 worried */
#endif
    james.pattern = 1;                    /* checked cloth: the references all wear printed fabric */                       /* the mouth is the animator's */
    james.shirt[0] = 44; james.shirt[1] = 116; james.shirt[2] = 126;   /* teal: the room's walls are pale violet */

    /* WUBU, the agent: aluminium body, a flat cap of a head-top, no hair mass. Identity beyond colour is
       height (1.06) and the cap, because a recolour is not a character. */
    wubu.shirt[0] = 118; wubu.shirt[1] = 126; wubu.shirt[2] = 140;
    wubu.pants[0] = 60;  wubu.pants[1] = 64;  wubu.pants[2] = 74;
    wubu.hair[0] = 30;   wubu.hair[1] = 32;   wubu.hair[2] = 38;
    wubu.skin[0] = 214;  wubu.skin[1] = 218;  wubu.skin[2] = 224;
    wubu.hair_style = 2; wubu.face = 2;

    Actor *A = actor_new(&james, 1.0f);
    Actor *B = actor_new(&wubu, 1.06f);
    if (!A || !B) { printf("toon: no cast\n"); return 1; }

    WuRig *rig = rig_new(4);
    double t0 = now_ms();
    int drawn = 0;

    if (k1 < 0 || k1 >= frames) k1 = frames - 1;
    for (int k = k0; k <= k1; ++k) {
        float t = (float)k / (float)FPS;
        FilmFrame fr = film_at(fl, t);
        if (fr.shot < 0) break;
        /* SANITISE THE SHOT BEFORE ANYTHING USES IT. Several rows stage their cast at (40.00, 40.00) -- a placeholder, 56 m
           from a six-metre set. The camera block runs BEFORE the actor position is computed, so it derived the lens from that
           placeholder and put the eye 37 m out, where film_build_set drew nothing and every ground strip wrote zero pixels.
           Fixing it after the fact (clamping the eye, snapping pa) could not work: both read a value that had already been
           used. The row is copied once, placeholders are replaced with the shot's own look point, and every later consumer --
           camera, cast, shadow, debug -- sees the same corrected shot. */
        ToonShot shc = TOON_SHOT[fr.shot];
        {
            float oa = sqrtf(shc.ax * shc.ax + shc.az * shc.az);
            float ob = sqrtf(shc.bx * shc.bx + shc.bz * shc.bz);
            if (oa > 15.0f || ob > 15.0f) {
                if (getenv("FILM_FRAMING_DEBUG"))
                    printf("toon: shot %d stages its cast at (%.0f,%.0f)/(%.0f,%.0f); snapped to the look point\n",
                           fr.shot, (double)shc.ax, (double)shc.az, (double)shc.bx, (double)shc.bz);
                if (oa > 15.0f) { shc.ax = shc.look[0]; shc.az = shc.look[2]; }
                if (ob > 15.0f) { shc.bx = shc.look[0]; shc.bz = shc.look[2]; }
                if (fabsf(shc.cx) > 15.0f) shc.cx = shc.look[0];
                if (fabsf(shc.cz) > 15.0f) shc.cz = shc.look[2];
            }
        }
        const ToonShot *sh = &shc;
        FilmShot fs;
        if (!film_shot(fl, fr.shot, &fs)) break;

        float u = fr.local / (sh->dur > 0 ? sh->dur : 1.0f);
        /* MEASURED: the references change 45.5 (mean abs frame difference at 180x320, 2 fps) inside a shot; our films
           measured 1.37 — thirty-three times less. A 4% push-in is not motion, it is a still with a slow zoom. Every
           shot now TRUCKS sideways by 12% of the subject distance and carries a two-frequency handheld sway, so the
           picture is always moving even when the actor is standing. */
        float cam[3] = { sh->cam[0], sh->cam[1], sh->cam[2] };
        float look[3] = { sh->look[0], sh->look[1], sh->look[2] };
#ifndef TOON_NO_CAM_MOTION
        /* GUARDED like the truck and the sway: a probe is not a film. props_probe.h compiles with
           TOON_NO_CAM_MOTION because its shots are pairs that differ in nothing but one prop switch, and a camera
           derived from the actors moves the bus and the beacons out from under that measurement (measured: the bus
           repainted 181 px instead of its own area). The diagnostic keeps the camera the shot list names. */
        /* DERIVED FRAMING. The camera the shot list authors framed the figure at about 0.40 of frame height with the
           bottom half of the frame empty road, and WU_ACTOR_DEBUG showed it was not even aimed at the body (authored eye
           looking at a spot 1.5 m from where the actor is drawn). A character shot's subject is a fact - where the actor
           stands and how tall it is - so the camera comes from that and from a framing fraction. 0.62 is the middle of
           the 60-90% band the reference frames occupy. */
        {
            /* Move the camera ALONG ITS AUTHORED RAY until the subject fills the frame. The shot list's angle is a
               deliberate choice (three-quarter, side, from behind); only the distance was wrong. Calling framing_cam
               here instead would force azimuth 0 and put the lens inside whatever prop sits on the +z side of the actor --
               it did exactly that, filling the bottom half of the frame with the inside of a bench. */
            float frac = 0.62f;
            V3 subj = v3(0.5f * (sh->ax + sh->bx), 1.05f, 0.5f * (sh->az + sh->bz));
            V3 d0 = v3(cam[0] - subj.x, cam[1] - subj.y, cam[2] - subj.z);
            float dl = sqrtf(d0.x * d0.x + d0.y * d0.y + d0.z * d0.z);
            if (dl > 1e-3f) {
                float want = 2.11f / (2.0f * tanf(sh->fov * 3.14159265f / 360.0f) * frac);
                float nx = subj.x + d0.x / dl * want;
                float ny = subj.y + d0.y / dl * want;
                float nz = subj.z + d0.z / dl * want;
                /* ...unless the position is inside the stand. A long shot pulled to 0.62 framing landed the eye inside
                   the stand's own box and a cream card filled a third of the frame; the authored distance is a worse
                   composition but a legible one, so it wins when the derived one is not clear. */
                if (!film_set_stand_blocks(nx, ny, nz)) {
                    cam[0] = nx; cam[1] = ny; cam[2] = nz;
                    look[0] = subj.x; look[1] = subj.y; look[2] = subj.z;
                }
            }
        }
#endif
        /* THE LENS CLEARS THE STAND. This did NOT fix frame 1090: the volume test never fires there, so that frame's
           brown lower half is not the stand at all -- it is the verge/ground plane seen at a grazing angle from a camera
           authored too low and too far back, with the canopy edge-on to its left. The guard stays because the collision it
           describes is real (a derived eye inside the canopy filled a third of a frame with yellow earlier today), but the
           1090 complaint is a bad authored camera and needs a different fix. Walking the eye toward its target is the
           fallback: closer than authored is a framing choice, a slab of scenery across the subject is not. */
        for (int guard = 0; guard < 20 && film_set_stand_blocks(cam[0], cam[1], cam[2]); ++guard) {
            cam[0] += (look[0] - cam[0]) * 0.10f;
            cam[1] += (look[1] - cam[1]) * 0.10f;
            cam[2] += (look[2] - cam[2]) * 0.10f;
        }
        /* HARD BOUND ON THE EYE (toon host). No camera leaves the world: the rail lane rendered a character on flat indigo
           with the eye 37 m from a set six metres across, and film_build_set answered by drawing nothing. Twenty metres is
           outside every set in this build, so anything further is a bug -- pull it back along its own view ray. */
        {
            float bx = cam[0] - look[0], by = cam[1] - look[1], bz = cam[2] - look[2];
            float bd = sqrtf(bx * bx + by * by + bz * bz);
            if (bd > 20.0f) {
                float k3 = 20.0f / bd;
                cam[0] = look[0] + bx * k3; cam[1] = look[1] + by * k3; cam[2] = look[2] + bz * k3;
                if (getenv("FILM_FRAMING_DEBUG"))
                    fprintf(stderr, "toon: eye %.1f m from the look point, clamped to 20\n", (double)bd);
            }
        }
        float dx = look[0] - cam[0], dy = look[1] - cam[1], dz = look[2] - cam[2];
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist < 0.05f) dist = 0.05f;
        float fx = dx / dist, fy = dy / dist, fz = dz / dist;
        float rx = fz, rz = -fx;                       /* horizontal right vector: cross(fwd, up) with up=+y */
        float rl = sqrtf(rx * rx + rz * rz);
        if (rl < 1e-4f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; }
        rx /= rl; rz /= rl;
        /* A probe is not a film: props_probe.h defines TOON_NO_CAM_MOTION, because its shots are pairs that differ in
           NOTHING but one prop switch, and a handheld sway that depends on the global clock puts a 1-2 px shift in
           both frames of the pair - measured as a bus that repainted 37267 px of the frame instead of its own area.
           The diagnostic keeps the camera the shot list names; the films keep the motion. */
#ifndef TOON_NO_CAM_MOTION
        /* IN-SHOT MOTION, measured. Across 17 reference clips the mean absolute frame-to-frame difference inside a shot is
           8.32 (median 6.80, minimum 2.67). Our three shipped examples measure 0.85, 1.07 and 0.66 -- an eighth of the form
           and below even its quietest clip. A shot that does not move inside itself reads as a still with a camera on it,
           which is the difference between "a render" and "a film". WU_MOTION scales the travel and the handheld sway until
           the number lands in range; the constant that ships is the measured one. */
        float motion = motion_dial();
        float truck = 0.12f * motion * dist * (u - 0.5f);   /* travel 12% of the distance across the shot, times the dial */
        float swayx = 0.020f * motion * sinf(6.2831853f * t / 2.70f);
        float swayy = 0.012f * motion * sinf(6.2831853f * t / 3.90f + 1.1f);
        cam[0] += rx * truck + swayx;  cam[1] += swayy;  cam[2] += rz * truck;
        look[0] += rx * truck * 0.45f; look[1] += swayy * 0.35f; look[2] += rz * truck * 0.45f;
        cam[0] += dx * 0.02f * u; cam[1] += dy * 0.02f * u; cam[2] += dz * 0.02f * u;   /* and a gentle push */
#endif
        Cam c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, W, H);

        float env = env_at(sh, fr.local);
        /* TIMELINE DUMP. The frame numbers in this file have been quoted in reports while the engine's own shot index and
           frame counter disagreed with a parse of toon_script.h -- "shot 8, local 3.01" where the parse said shot 1, and
           --from=200 printing frame 20. Rather than keep reasoning from a parse, this walks the real loop and prints what
           the renderer believes, one line per frame, and renders nothing. */
        if (getenv("WU_DUMP_TIMELINE")) {
            fprintf(stderr, "t %u shot %d talker %d line %d local %.3f env %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)env);
            continue;
        }
        if (k == k0 && getenv("TOON_PROBE")) {
            float sx0, sy0, sz0, sx1, sy1, sz1;
            V3 v0 = cam_view(&c, v3(sh->ax, 0.0f, sh->az));
            V3 v1 = cam_view(&c, v3(sh->ax, 1.92f, sh->az));
            cam_project(&c, v0, &sx0, &sy0, &sz0);
            cam_project(&c, v1, &sx1, &sy1, &sz1);
            printf("toon: shot %d feet y=%.1f head y=%.1f of %d (frac %.2f) dist %.2f\n",
                   fr.shot, (double)sy0, (double)sy1, H, (double)((sy0 - sy1) / (double)H),
                   (double)vlen(vsub(v3(sh->ax, 1.0f, sh->az), c.eye)));
        }

        /* staging: walk shots interpolate between the two marks, standing shots have them equal */
        /* stand ON the road, not behind it. Road and crossing paint sit at y = 0.02-0.032, the cast was placed at
           y = 0, so every foot was buried under the surface and the pavement drew in front of it — which reads as
           the character floating a few centimetres above the street. */
        const float stand_y = 0.034f;
        V3 pa = v3(sh->ax + (sh->bx - sh->ax) * u, stand_y, sh->az + (sh->bz - sh->az) * u);
        /* THE ACTOR MUST STAND IN THE WORLD HE IS IN. Several rail shots stage the cast at (40.00, 40.00) -- a placeholder
           mark, 56 m from a set six metres across -- so the camera followed him out there and the frame was a character on
           flat indigo with every ground strip writing zero pixels. A mark that far from the set is not a position, it is a
           missing value; the shot's own look point is the standing room it meant. */
        {
            float off = sqrtf(pa.x * pa.x + pa.z * pa.z);
            if (off > 15.0f) {
                if (getenv("FILM_FRAMING_DEBUG"))
                    fprintf(stderr, "toon: actor staged %.0f m from the set at (%.1f,%.1f); moved to the shot's look point\n",
                            (double)off, (double)pa.x, (double)pa.z);
                pa.x = sh->cx; pa.z = sh->cz;
            }
        }
        V3 pb = v3(sh->cx, stand_y, sh->cz);

        frame_clear(&f, 34, 38, 46);
        glow_clear(&f);
        if (!sh->night) toon_sky_paint(&f, t);

        FilmLightReq lr;
        lr.set = sh->set; lr.night = sh->night;
        lr.strength = film_world_light_strength(sh->set, sh->night, sh->light_strength);
        lr.dist = film_world_light_dist(sh->set, sh->night, sh->light_dist);
        lr.key_gain = 1.0f; lr.bounce = 14.0f; lr.bounce_y = -1.0f;
        /* the key sits in front of whoever is talking, at head height and a little above: a key between two
           people at waist height lights the floor and leaves both faces in shadow, which is what the first
           pass of this film actually rendered. */
        V3 talk_at = (sh->talker == 2) ? pb : pa;
        lr.key_pos[0] = talk_at.x * 0.6f;
        lr.key_pos[1] = 2.55f;
        lr.key_pos[2] = talk_at.z + 2.1f;
        if (sh->set == WU_SET_WOODS) lr.key_pos[0] = lr.key_pos[1] = lr.key_pos[2] = 0.0f;
        lr.key[0] = 1.0f; lr.key[1] = 0.96f; lr.key[2] = 0.90f;
        lr.fill[0] = 0.62f; lr.fill[1] = 0.68f; lr.fill[2] = 0.82f;
        lr.rim[0] = 0.78f; lr.rim[1] = 0.80f; lr.rim[2] = 0.92f;
        rig_free(rig);
        rig = film_light_build(&f, &c, &lr);
        rig_apply(rig, &f);
        film_light_after(&f, &c, sh->set, sh->night);

        FilmShot drawn_shot = fs;
        film_set_lamp(sh->lamp);
        film_set_train(sh->train_x10, sh->train_two);
        film_set_car(sh->car_x);
        film_set_stand(sh->stand_on);
#ifdef TOON_HAS_COVER
        film_set_cover(sh->cover_on);
        film_set_signmode(sh->signmode);
#endif
#ifdef TOON_HAS_HYDRANT
        film_set_hydrant(sh->hy_body, sh->hy_cap);
#endif
#ifdef TOON_HAS_CENTRE
        film_set_centre(sh->centre_mode);
#endif
#ifdef TOON_HAS_CROSSWALK
        film_set_crosswalk(sh->cross_on, sh->beacon_on);
#endif
#ifdef TOON_HAS_BUS
        film_set_bus(sh->bus_mode);
#endif
        /* The character is NOT put in the shadow map. He is inside his own map, at 512 or 1024 texels, and the result is a
           blocky self-shadow crawling over his face and shirt — the "all of the shadows look weird" complaint. In this
           style a character reads better flat-lit with a clean contact shadow on the ground than self-shadowed at
           shadow-map resolution. NULL here means: cast no shadow, receive none. */
        const int prof = getenv("WU_PROF") != NULL;
        double pt0 = prof ? wu_now() : 0.0;
        /* REFRAME A SHOT THAT HIDES ITS SUBJECT. The measurement existed for hours before it changed anything: it reported
           "why shot 4: 0.01 visible" and a human still had to act. Here the number acts, at the last moment the camera is
           still adjustable. On the first frame of a shot, if the authored camera puts the subject behind scenery, rotate the
           eye around him in 25-degree steps and keep the first angle that clears 0.90. Each candidate renders the SET into a
           scratch frame -- paid once per shot, not per frame. */
        /* The chosen angle is remembered per shot: measuring on the first frame and applying it only to that frame meant the
           subject was visible for one frame in sixty (0.98 then 0.01 on every frame after). */
        static float g_az_fix[128];
        static int g_az_done[128];
        if (autofix_on() && sets && !g_az_done[fr.shot & 127]) {
            static const float DA[5] = { 0.0f, 0.4363f, -0.4363f, 0.8727f, -0.8727f };   /* 0, +-25, +-50 degrees */
            float best_vis = -1.0f, best_a = 0.0f;
            float sx = 0.5f * (sh->ax + sh->bx), sz = 0.5f * (sh->az + sh->bz);
            Frame probe;
            if (frame_alloc(&probe, W, H, 1)) {
                for (int ti = 0; ti < 5; ++ti) {
                    float a = DA[ti];
                    float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
                    float rx = rx0 * cosf(a) - rz0 * sinf(a);
                    float rz = rx0 * sinf(a) + rz0 * cosf(a);
                    Cam tc = cam_make(v3(sx + rx, cam[1], sz + rz), v3(look[0], look[1], look[2]), sh->fov, W, H);
                    frame_clear(&probe, 0, 0, 0);
                    film_build_set(&probe, &tc, &drawn_shot, sets, fr.local, sh->dur, glow_gain, NULL, pa, sh->night);
                    long seen = 0, hid = 0, below = 0;
                    float fh = 0.0f;
                    if (!cast_visibility(A->c, &tc, W, H, pa, &probe, &seen, &hid, &below, &fh)) continue;
                    float vis = (float)seen / (float)(seen + hid);
                    if (vis > best_vis) { best_vis = vis; best_a = a; }
                    if (vis >= 0.90f) break;
                }
                frame_release(&probe);
                g_az_fix[fr.shot & 127] = best_a;
                g_az_done[fr.shot & 127] = 1;
                if (0) {
                    float rx0 = cam[0] - sx, rz0 = cam[2] - sz;
                    float rx = rx0 * cosf(best_a) - rz0 * sinf(best_a);
                    float rz = rx0 * sinf(best_a) + rz0 * cosf(best_a);
                    cam[0] = sx + rx; cam[2] = sz + rz;
                    c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, W, H);
                }
                fprintf(stderr, "autofix shot %d: chose %.0f deg, subject %.2f visible\n",
                        fr.shot, (double)(best_a * 57.2958f), (double)best_vis);
            }
        }
        if (autofix_on() && g_az_done[fr.shot & 127] && g_az_fix[fr.shot & 127] != 0.0f) {
            float sx = 0.5f * (sh->ax + sh->bx), sz = 0.5f * (sh->az + sh->bz);
            float rx0 = cam[0] - sx, rz0 = cam[2] - sz, a = g_az_fix[fr.shot & 127];
            cam[0] = sx + rx0 * cosf(a) - rz0 * sinf(a);
            cam[2] = sz + rx0 * sinf(a) + rz0 * cosf(a);
            c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, W, H);
        }
        film_build_set(&f, &c, &drawn_shot, sets, fr.local, sh->dur, glow_gain, NULL, pa, sh->night);
        double pt1 = prof ? wu_now() : 0.0;

        float envA = (sh->talker == 1) ? env : 0.0f;
        float envB = (sh->talker == 2) ? env : 0.0f;
        pose_actor(A, sh->pose_a, t, envA);
        pose_actor(B, sh->pose_b, t, envB);
        if (getenv("WU_ACTOR_DEBUG")) {
            const Mesh *mm = cast_mesh(A->c);
            float ylo = 1e9f, yhi = -1e9f, xlo = 1e9f, xhi = -1e9f;
            for (int q = 0; q < mm->n; ++q) for (int k = 0; k < 4; ++k) {
                V3 w = m4_point(m4_trs(pa, sh->ayaw, 1.0f), mm->q[q].v[k]);
                if (w.y < ylo) ylo = w.y; if (w.y > yhi) yhi = w.y;
                if (w.x < xlo) xlo = w.x; if (w.x > xhi) xhi = w.x;
            }
            fprintf(stderr, "actor at (%.2f,%.2f) scale=%.3f  world x %.2f..%.2f y %.2f..%.2f  cam (%.2f,%.2f,%.2f) fov %.1f\n",
                    (double)pa.x, (double)pa.z, (double)cast_scale(A->c), (double)xlo, (double)xhi,
                    (double)ylo, (double)yhi, (double)c.eye.x, (double)c.eye.y, (double)c.eye.z, (double)sh->fov);
        }
        if (getenv("WU_MOUTH_DEBUG") && (fr.frame % 10) == 0)
            fprintf(stderr, "frame %u shot %d talker %d line %d local %.2f env %.3f envA %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)env, (double)envA);
        actor_draw(A, &f, &c, pa, sh->ayaw, envA);
        /* SUBJECT VISIBILITY, from the depth buffer after the frame is drawn: exact, and the only signal of the three I have
           tried that is not a guess. Both actors are measured and the better one counts, because reporting only A made the
           gate cry "subject not in frame" on every shot where B is on stage -- a false alarm that trains a reader to ignore
           the gate. */
        if (getenv("WU_VIS")) {
            long seen = 0, hidden = 0, below = 0;
            float fh = 0.0f;
            int got = 0;
            char who = 'A';
            long s2 = 0, h2 = 0, b2 = 0;
            float f2 = 0.0f;
            if (cast_visibility(A->c, &c, W, H, pa, &f, &seen, &hidden, &below, &fh)) got = 1;
            /* A reading that covers every pixel is not a body, it is a degenerate mesh (B's cast is not built for every
               shot). Anything claiming more than 95% of the frame is rejected rather than believed. */
            if (B->c && cast_visibility(B->c, &c, W, H, pb, &f, &s2, &h2, &b2, &f2) &&
                (s2 + h2) < (long)(0.95 * (double)(W * H))) {
                float vb = (s2 + h2) ? (float)s2 / (float)(s2 + h2) : 0.0f;
                float va = (seen + hidden) ? (float)seen / (float)(seen + hidden) : -1.0f;
                /* Prefer the actor with more pixels, not the higher fraction: a two-pixel speck of B scores 1.00 and would
                   outrank a properly framed A at 0.90. The subject is the big one. */
                if ((s2 + h2) > (seen + hidden)) { seen = s2; hidden = h2; below = b2; fh = f2; got = 1; who = 'B'; }
            }
            /* composition: what is standing right behind his outline */
            {
                float cf = 0.0f;
                if (cast_boundary_clutter(A->c, &c, W, H, pa, &f, f.rgb, &cf))
                    fprintf(stderr, "clutter frame %u shot %d: %.2f of silhouette boundary has high-contrast geometry within 1.5 m\n",
                            (unsigned)fr.frame, fr.shot, (double)cf);
            }
            if (!got || (seen + hidden) == 0) {
                fprintf(stderr, "vis frame %u shot %d: SUBJECT NOT IN FRAME\n", (unsigned)fr.frame, fr.shot);
            } else {
                float vis = (float)seen / (float)(seen + hidden);
                fprintf(stderr, "vis frame %u shot %d actor %c: %.2f visible (%ld/%ld) height %.2f, hidden %ld, %ld of it below midline\n",
                        (unsigned)fr.frame, fr.shot, who, (double)vis, seen, seen + hidden, (double)fh, hidden, below);
            }
        }
        actor_draw(B, &f, &c, pb, sh->byaw, envB);
        double pt2 = prof ? wu_now() : 0.0;

        shade_pass(&f, &c);
        double pt3 = prof ? wu_now() : 0.0;

        /* captions are NOT drawn here: they are drawn after the tonemap, or ACES eats the white and the
           type comes out grey. Dust and AA still belong before it. */
        FilmFinishReq fq;
        memset(&fq, 0, sizeof fq);
        fq.fl = NULL; fq.t = t; fq.cam = &c; fq.fps = FPS;
        film_finish_frame(&f, &fq);
        double pt4 = prof ? wu_now() : 0.0;

        /* post last: exposure is the calibrated film value, then the fades on top of display bytes */
        film_post_frame(&f, lin, W, H, sh->set, sh->night, sh->expo, (unsigned)(fr.shot * 31 + fr.frame));
        if (prof) {
            double pt5 = wu_now();
            fprintf(stderr, "PROF set %6.1f  actor %6.1f  shade %6.1f  finish %6.1f  post %6.1f  ms\n",
                    1000*(pt1-pt0), 1000*(pt2-pt1), 1000*(pt3-pt2), 1000*(pt4-pt3), 1000*(pt5-pt4));
        }

        /* CONTACT SHADOWS. The room sets have no shadow map, so without this both characters hover a
           centimetre above their own floor. A planar projection is the right tool: hard-edged, one pass,
           and it lands exactly where the key says it should.
           NOT on the street sets. Those hand the cast mesh to film_build_set and get a real shadow map, so the
           planar pass was a second shadow drawn on top of the first — and at the shallow angles these lenses use
           its projection clipped, leaving a spiked black shape lying across the pavement by the character's hand. */
        /* The contact blob lives in the cast mesh (film_cast_body.c), not here: shadow_planar refuses to draw a projected
           surface within 3 cm of its own plane -- 4, 6 and 20 mm all produced zero pixels, 36 mm drew -- so the gap under
           the shoes cannot be closed by lowering the projection, and a hand-rolled raster through shade_tri_x drew nothing
           in either winding. A shallow cone at the feet, inside the mesh, is the one path that works. */
        V3 ld = vnorm(v3(0.0f, -1.0f, -0.45f));
        /* The planar contact shadow is back ON for the street sets. It was disabled when the cast also sat in the
            shadow map — two shadows over each other, the planar one clipping into spikes. The cast is out of the map
            now (its self-shadow was the blocky mess), so this is the only shadow he has and it is the thing that
            stops him floating. */
        int outdoor_set = 0; (void)outdoor_set;
        /* The shadow plane sat 3.6 cm above the road. That lift was there to stop the projected silhouette fighting the
           pavement, but a shoe is thinner than a shoe-and-a-bit, so the figure stood on a shadow it was not touching:
           a gap you read instantly as floating even when nothing else is wrong. 4 mm is above the road, below the
           sole, and the renderer tests depth per pixel, so there is nothing to fight. */
        /* Only an actor the lens can see gets a shadow. A close-up on one of them still had the other's
           silhouette lying across the bottom of the frame, which reads as a hole in the floor. */
        {
            float sx, sy, sz;
            V3 va_ = cam_view(&c, v3(pa.x, 0.9f, pa.z));
            cam_project(&c, va_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -40.0f && sx < (float)W + 40.0f && sy > -40.0f && sy < (float)H + 40.0f)
                if (g_planar_shadow) shadow_planar(&f, &c, cast_mesh(A->c), m4_trs(pa, sh->ayaw, 1.0f), ld, 0.004f, 0.30f);
            V3 vb_ = cam_view(&c, v3(pb.x, 0.9f, pb.z));
            cam_project(&c, vb_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -40.0f && sx < (float)W + 40.0f && sy > -40.0f && sy < (float)H + 40.0f)
                if (g_planar_shadow) shadow_planar(&f, &c, cast_mesh(B->c), m4_trs(pb, sh->byaw, 1.0f), ld, 0.004f, 0.30f);
        }

        if (sh->fx == 1 && (k % 3) == 0) toon_hud_glitch(&f, (unsigned)(k / 3));

        /* TITLES. Moved to toon_titles.c (item 25): the caption line, the nametag plates and the diagnostic
           panel. The references carry no plates and no panel, but the positioning lived in this loop; the device
           now takes the head anchors and the strings and owns the switches. */
        {
            ToonTitles tq;
            float cap_a = 0.0f;
            memset(&tq, 0, sizeof tq);
            tq.cam = &c; tq.a = pa; tq.b = pb;
            tq.c = v3(sh->tagc[0], sh->tagc[1], sh->tagc[2]);
            tq.tag_a = sh->tag_a; tq.tag_b = sh->tag_b; tq.tag_c = sh->tag_c;
            tq.panel = sh->panel;
            tq.cap = film_caption_at(fl, t, &cap_a);
            toon_titles_draw(&f, &tq);
        }

        float fade_in = 0.25f, fade_out = 0.5f;
        float fk = 1.0f;
        if (t < fade_in) fk = t / fade_in;
        if (total - t < fade_out) fk = (total - t) / fade_out;
        fade(&f, fk);

        if (!y4m_frame(&yw, &f)) { printf("toon: frame %d failed\n", k); break; }
        drawn++;
        if ((k % 60) == 0) printf("toon: frame %d/%d\n", k, frames);
    }
    y4m_close(&yw);
    if (!film_cues_to_wav(fl, 48000.0f, wav)) printf("toon: cue track failed\n");
    double dt = now_ms() - t0;
    printf("toon: wrote %s (%d frames) and %s in %.0f ms (%.1f ms/frame)\n",
           out, drawn, wav, dt, drawn ? dt / (double)drawn : 0.0);
    (void)actor_new;
    /* The frame, the linear buffer and the record are heap objects and this is the only exit that owns them.
       alloc_check caught the frame (521 functions checked elsewhere; this tool is new in the box tree and not yet
       published), and the same function was dropping the other two: 47 s of frames is not a leak anybody notices
       until a batch run does. */
    free(lin);
    frame_release(&f);
    film_sets_free(sets);
    film_free(fl);
    return 0;
}
