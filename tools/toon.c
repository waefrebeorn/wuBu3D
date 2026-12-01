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
#include "toon_vis.h"
#include "toon_actor.h"
#include "toon_dial.h"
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
    /* EVERY LOOK IS BUILT FROM THE DEFAULT, even one that overrides most of it. `wubu` used to be filled field by
       field and never passed through cast_look_default, so `mood` and `pattern` were whatever was on the stack:
       build_face read a different brow per process and mk_torso read a different shirt pattern, and frame 720 changed
       in a 24-px strip from run to run (item 27). A struct that a reader consumes field by field has to be complete
       before it is handed over. */
    cast_look_default(&james);
    cast_look_default(&wubu);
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
    /* MID ALUMINIUM, NOT 214/218/224. At that value every channel clipped under the key light and B rendered as a white
       slab with no form -- a mannequin standing beside a saturated lead. 150/158/170 keeps the metal read (a slight blue
       bias in the shadow) and never clips; the shirt drops to steel blue so it stops matching the skin. */
    wubu.shirt[0] = 96;  wubu.shirt[1] = 112; wubu.shirt[2] = 138;
    wubu.pants[0] = 52;  wubu.pants[1] = 56;  wubu.pants[2] = 70;
    wubu.hair[0] = 26;   wubu.hair[1] = 28;   wubu.hair[2] = 34;
    wubu.skin[0] = 150;  wubu.skin[1] = 158;  wubu.skin[2] = 170;
    wubu.hair_style = 2; wubu.face = 2;

    Actor *A = toon_actor_new(&james, 1.0f);
    Actor *B = toon_actor_new(&wubu, 1.06f);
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
        int placeholder = (sqrtf(shc.ax * shc.ax + shc.az * shc.az) > 15.0f &&
                           sqrtf(shc.bx * shc.bx + shc.bz * shc.bz) > 15.0f);
        /* BOTH MARKERS OUTSIDE THE SET is the (40,40) placeholder: no mark of the shot's own. The snap below puts the
           cast at the look point so the camera has a target; `placeholder` says the position is the renderer's, which
           is what lets the standing-room search move it and forbids it from touching an authored mark. */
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
        /* A LENS THAT ALREADY HOLDS THE SUBJECT IS THE SHOT. Derived framing exists for a camera that does not hold one:
           it re-aims at the actor and pulls in to 0.62 of frame height, which is what the shot list's own rows measure
           0.21-0.98 of. Applied unconditionally it overrode the deliberate wides (shot 0 opens at 0.37, shot 12 at 0.21),
           so the authored lens is measured first -- feet and head projected, both inside the frame, figure 15-95% of its
           height -- and kept when that holds for either actor. Otherwise: re-aim along the authored ray (the angle is a
           deliberate three-quarter/side/behind choice; only the distance was wrong) unless the new eye is in the stand. */
        {
            float frac = 0.62f, hf = 0.0f;
            float sx = 0.5f * (sh->ax + sh->bx), sz = 0.5f * (sh->az + sh->bz);
            V3 subj = v3(sx, 1.05f, sz);
            Cam hold = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, W, H);
            if (!toon_framing_holds(&hold, sx, sz, &hf) && !toon_framing_holds(&hold, sh->cx, sh->cz, &hf)) {
                V3 d0 = v3(cam[0] - subj.x, cam[1] - subj.y, cam[2] - subj.z);
                float dl = sqrtf(d0.x * d0.x + d0.y * d0.y + d0.z * d0.z);
                if (dl > 1e-3f) {
                    float want = 2.11f / (2.0f * tanf(sh->fov * 3.14159265f / 360.0f) * frac);
                    float nx = subj.x + d0.x / dl * want, ny = subj.y + d0.y / dl * want,
                          nz = subj.z + d0.z / dl * want;
                    if (!film_set_stand_blocks(sh->set, nx, ny, nz)) {
                        cam[0] = nx; cam[1] = ny; cam[2] = nz;
                        look[0] = subj.x; look[1] = subj.y; look[2] = subj.z;
                    }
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
        /* BACK OUT ALONG THE VIEW RAY, never toward the look point: stepping at the subject cannot leave an occluder
           standing between the two. When the box wrongly contained the actor's mark (see film_set_stand_blocks) every
           step stayed blocked and the eye finished 0.3 m from the head it was framing; backing away exits any box. */
        for (int guard = 0; guard < 20 && film_set_stand_blocks(sh->set, cam[0], cam[1], cam[2]); ++guard) {
            cam[0] += (cam[0] - look[0]) * 0.10f;
            cam[1] += (cam[1] - look[1]) * 0.10f;
            cam[2] += (cam[2] - look[2]) * 0.10f;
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
        float fx = dx / dist, fz = dz / dist;
        float rx = fz, rz = -fx;                       /* horizontal right vector: cross(fwd, up) with up=+y */
        float rl = sqrtf(rx * rx + rz * rz);
        if (rl < 1e-4f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; }
        rx /= rl; rz /= rl;
        /* A probe is not a film: props_probe.h defines TOON_NO_CAM_MOTION, because its shots are pairs that differ in
           NOTHING but one prop switch, and a handheld sway that depends on the global clock puts a 1-2 px shift in
           both frames of the pair - measured as a bus that repainted 37267 px of the frame instead of its own area.
           The diagnostic keeps the camera the shot list names; the films keep the motion. */
        /* The dial is read once, before the camera switch: the BODY's idle uses it too, and a probe that compiles the
           lens motion out must still get the same performance (the probe's shots differ only in a prop switch). */
        float motion = toon_motion_dial();
#ifndef TOON_NO_CAM_MOTION
        /* IN-SHOT MOTION, measured. Across 17 reference clips the mean absolute frame-to-frame difference inside a shot is
           8.32 (median 6.80, minimum 2.67). Our three shipped examples measure 0.85, 1.07 and 0.66 -- an eighth of the form
           and below even its quietest clip. A shot that does not move inside itself reads as a still with a camera on it,
           which is the difference between "a render" and "a film". WU_MOTION scales the travel and the handheld sway until
           the number lands in range; the constant that ships is the measured one. */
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
        /* THE STREET LANE'S FLOOR IS NOT THE ROOM'S. The city and rail sets paint their near pavement at y = 0.22; the
           cast has always stood at 0.034, so in every street shot the pavement plane cut the legs off at the knee and the
           contact cone under the feet sat 19 cm underground -- which is why the hero looked like he was floating while the
           crowd (drawn by the street module, at the pavement's own height) had contact. Stand on the surface you are in. */
        const int street_lane = (sh->set == WU_SET_CITY || sh->set == WU_SET_RAIL || sh->set == WU_SET_WORKSHOP);
        const float stand_y = street_lane ? 0.226f : 0.034f;
        V3 pa = v3(sh->ax + (sh->bx - sh->ax) * u, stand_y, sh->az + (sh->bz - sh->az) * u);
        if (getenv("WU_YAW_DEBUG") && k == k0)
            fprintf(stderr, "shot %d ayaw %.2f rad (%.0f deg) az %.2f cam z %.2f  facing %s\n", (int)fr.shot,
                    (double)sh->ayaw, (double)(sh->ayaw * 57.2958f), (double)sh->az, (double)c.eye.z,
                    cosf(sh->ayaw) > 0 ? "AWAY from camera" : "TOWARD camera");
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
        /* The character is NOT put in the shadow map: he is inside his own map at 512-1024 texels, and the blocky
           self-shadow crawling over his face is the "all of the shadows look weird" complaint. NULL means cast none,
           receive none; a flat-lit figure with a clean contact shadow reads better in this style. */
        const int prof = getenv("WU_PROF") != NULL;
        double pt0 = prof ? wu_now() : 0.0;
        /* REFRAME A SHOT THAT HIDES ITS SUBJECT: on the first frame of a shot, if the lens puts him behind scenery, orbit
           the eye in 25-degree steps and keep the first angle clearing 0.90. Each candidate renders the SET into a scratch
           frame -- once per shot, not per frame -- and the angle is remembered for the shot, because applying it to one
           frame made the subject visible for one frame in sixty (0.98, then 0.01 on every frame after). */
        static float g_az_fix[128];
        static int g_az_done[128];
        if (toon_autofix_on() && sets && !g_az_done[fr.shot & 127]) {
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
                    long seen = 0, hid = 0, below = 0, fit = 0;
                    float fh = 0.0f;
                    if (!cast_visibility(A->c, &tc, W, H, pa, sh->ayaw, &probe, &seen, &hid, &below, &fit, &fh)) continue;
                    float vis = (float)seen / (float)(seen + hid);
                    if (vis > best_vis) { best_vis = vis; best_a = a; }
                    if (vis >= 0.90f) break;
                }
                /* STANDING ROOM. The angle search can fail: why's shot 1 stands the cast behind a building at all five
                   angles (best 0.27; the frame is a wall with a head above it). The mark is the other free variable, so
                   when no angle clears 0.90 and the row carried no mark of its own, walk him toward the lens in half-metre
                   steps and keep the first spot it can see -- but never move an authored mark, and never past 95% height. */
                if (best_vis < 0.90f && placeholder) {
                    float rx0 = cam[0] - sx, rz0 = cam[2] - sz, a = best_a;
                    float ex = sx + rx0 * cosf(a) - rz0 * sinf(a);
                    float ez = sz + rx0 * sinf(a) + rz0 * cosf(a);
                    Cam tc = cam_make(v3(ex, cam[1], ez), v3(look[0], look[1], look[2]), sh->fov, W, H);
                    float dx = ex - pa.x, dz = ez - pa.z, dl = sqrtf(dx * dx + dz * dz);
                    if (dl > 0.1f) {
                        dx /= dl; dz /= dl;
                        for (int si = 1; si <= 7; ++si) {
                            V3 cand = v3(pa.x + dx * 0.5f * si, pa.y, pa.z + dz * 0.5f * si);
                            long seen = 0, hid = 0, below = 0, fit = 0;
                            float fh = 0.0f;
                            frame_clear(&probe, 0, 0, 0);
                            film_build_set(&probe, &tc, &drawn_shot, sets, fr.local, sh->dur, glow_gain, NULL, cand, sh->night);
                            if (!cast_visibility(A->c, &tc, W, H, cand, sh->ayaw, &probe, &seen, &hid, &below, &fit, &fh))
                                continue;
                            float vis = (float)seen / (float)(seen + hid);
                            if (vis >= 0.90f && fh <= 0.95f) {
                                fprintf(stderr, "standing room: shot %d, no angle cleared it; mark moved %.1f m "
                                                "toward the lens, subject %.2f visible\n",
                                        fr.shot, 0.5 * (double)si, (double)vis);
                                pa = cand; best_vis = vis; break;
                            }
                        }
                    }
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
        if (toon_autofix_on() && g_az_done[fr.shot & 127] && g_az_fix[fr.shot & 127] != 0.0f) {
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
        toon_actor_pose(A, sh->pose_a, t, envA, motion);
        toon_actor_pose(B, sh->pose_b, t, envB, motion);
        if (getenv("WU_ACTOR_DEBUG")) {
            const Mesh *mm = cast_mesh(A->c);
            float ylo = 1e9f, yhi = -1e9f, xlo = 1e9f, xhi = -1e9f;
            for (int q = 0; q < mm->n; ++q) for (int k = 0; k < 4; ++k) {
                V3 w = m4_point(m4_trs(pa, sh->ayaw, 1.0f), mm->q[q].v[k]);
                if (w.y < ylo) ylo = w.y;
                if (w.y > yhi) yhi = w.y;
                if (w.x < xlo) xlo = w.x;
                if (w.x > xhi) xhi = w.x;
            }
            fprintf(stderr, "actor at (%.2f,%.2f) scale=%.3f  world x %.2f..%.2f y %.2f..%.2f  cam (%.2f,%.2f,%.2f) fov %.1f\n",
                    (double)pa.x, (double)pa.z, (double)cast_scale(A->c), (double)xlo, (double)xhi,
                    (double)ylo, (double)yhi, (double)c.eye.x, (double)c.eye.y, (double)c.eye.z, (double)sh->fov);
        }
        if (getenv("WU_MOUTH_DEBUG") && (fr.frame % 10) == 0)
            fprintf(stderr, "frame %u shot %d talker %d line %d local %.2f env %.3f envA %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)env, (double)envA);
        /* A TALKING CHARACTER MUST NOT HAVE HIS BACK TO THE LENS. Shot 2 staged the lead at yaw -143 deg with the camera
           at +z, so his local +z -- the face -- pointed away from the camera and every frame of that shot showed the back
           of a blank skull. The face was in the mesh the whole time; the geometry was 90 quads that were simply behind his
           head. If his facing disagrees with the direction to the eye by more than a right angle, turn him to the lens. */
        float ayaw = sh->ayaw;
        {
            float fx = sinf(ayaw), fy = cosf(ayaw);
            float dx = c.eye.x - pa.x, dz = c.eye.z - pa.z;
            float dl = sqrtf(dx * dx + dz * dz);
            if (dl > 1e-4f && (fx * dx + fy * dz) / dl < -0.15f) {
                ayaw = atan2f(dx, dz);
                if (getenv("WU_FACE_DEBUG"))
                    fprintf(stderr, "shot %d: actor turned %.0f deg to face the lens\n", (int)fr.shot,
                            (double)((ayaw - sh->ayaw) * 57.2958f));
            }
        }
        toon_actor_draw(A, &f, &c, pa, ayaw, envA);
        /* THE SECOND ACTOR NEEDED THE SAME RULE. Only the lead was turned to the lens, so the other figure in a two-shot
           could stand with its back to the camera for the whole scene and render as a pale, faceless slab -- the grey
           mannequin at frame right. The pixel picker proved it was mesh-drawn, not a textured prop, because it reported the
           facade 27 m BEHIND that figure rather than the figure. */
        float byaw = sh->byaw;
        {
            float fx = sinf(byaw), fy = cosf(byaw);
            float dx = c.eye.x - pb.x, dz = c.eye.z - pb.z;
            float dl = sqrtf(dx * dx + dz * dz);
            if (dl > 1e-4f && (fx * dx + fy * dz) / dl < -0.15f) byaw = atan2f(dx, dz);
        }
        toon_actor_draw(B, &f, &c, pb, byaw, envB);
        /* SUBJECT VISIBILITY, FROM THE FRAME AS DRAWN. It used to run between the two draws and with the mask at
           yaw 0: B's body was not in the depth buffer when B was measured, so every B reading was 1.00 visible with
           0 hidden, and on a turned character A was measured from a pose nothing rendered (shot 14: 0.67 reported,
           1.00 for the body the lens drew). toon_vis.c owns the rule and the reasoning; this loop only says when. */
        ToonVisId vid = { (unsigned)fr.frame, fr.shot };
        if (getenv("WU_VIS"))
            toon_vis_report(&f, &c, W, H, vid, A, pa, sh->ayaw, B, pb, sh->byaw);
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
        /* COMPOSITION, measured AFTER the frame is shaded and graded. Six earlier attempts read rgb before shade_pass
           ran, which is why the actor's mean luma came back as exactly 37.0 on every frame of every film -- a constant,
           not a scene. It reads the graded buffer here, before titles and fades, so a caption is not counted as scenery. */
        if (getenv("WU_VIS"))
            toon_clutter_report(&f, &c, W, H, vid, A, pa, sh->ayaw, B, pb, sh->byaw);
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
        film_post_fade(&f, fk);

        if (!y4m_frame(&yw, &f)) { printf("toon: frame %d failed\n", k); break; }
        drawn++;
        if ((k % 60) == 0) printf("toon: frame %d/%d\n", k, frames);
    }
    y4m_close(&yw);
    if (!film_cues_to_wav(fl, 48000.0f, wav)) printf("toon: cue track failed\n");
    double dt = now_ms() - t0;
    printf("toon: wrote %s (%d frames) and %s in %.0f ms (%.1f ms/frame)\n",
           out, drawn, wav, dt, drawn ? dt / (double)drawn : 0.0);
    (void)toon_actor_new;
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
