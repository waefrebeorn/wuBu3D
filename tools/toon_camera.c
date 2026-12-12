/* toon_stage -- one frame of the toon staging loop, moved out of toon.c main by the size gate. The body
   is verbatim except main's locals arriving through ToonStageCtx and the loop's own breaks becoming
   done-flag returns. det_gate (zero- vs pattern-initialised builds) is the guard that this changed
   nothing in the picture. */
#define _POSIX_C_SOURCE 200809L
#ifndef TOON_FPS
#define TOON_FPS 30
#endif
#define FPS TOON_FPS
#define WU_PROF_PHASE 1
#include "toon_stage.h"
#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_light.h"
#include "../src/wu_frame.h"
#include "toon_ink.h"
#include "toon_grasp.h"
#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_math.h"
#include "../src/wu_glow.h"
#include "../src/wu_y4m.h"
#include "../src/wu_shadow.h"
#include "../src/wu_sky.h"
#include "../src/wu_text.h"
#include "../src/wu_text.h"
#include "film_light.h"
#include "film_post.h"
#include "film_finish.h"
#include "wu_dof.h"
#include "film_sets.h"
#include "film_cast.h"
#include "film_framing.h"
#include "toon_hud.h"
#include "toon_titles.h"
#include "toon_vis.h"
#include "toon_actor.h"
#include "film_gait.h"
#include "film_shadow.h"
#include "toon_dial.h"
#include "toon_lens.h"
#include "toon_sky.h"
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE
#include "toon_insert.h"
#include "toon_size.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "toon_env.h"
/* toon_camera -- the lens/head/placement solve, split out of toon_stage.c by the size gate (the stage TU was
   1050 lines). State the draw half needs (camera, placements, envelope values) returns through
   ToonStageCtx; the shot copy itself stays owned by toon_stage_frame and arrives by pointer. */
/* THE SIZE LADDER, SHARED BY THE SHIP CAMERA AND THE SOLVER'S PROBE. It lived only in the frame path above,
   after the solver had chosen its angle -- so the probe measured the pre-ladder camera while the shipped frame
   got the ladder's eye move and re-aim on top: on why shot 12 the solver read 0.78 at u 1.00 for a frame that
   shipped the man mostly out of frame left (0.15 measured), because the ladder pulled the eye and aimed past
   him after the solve. One function, called at the same point in both paths (after the azimuth), so the number
   the search optimises is the number the verdict measures. Callers guard on TOON_SHOT_WANT / rq.want_on exactly
   as the inline block did; `want` is the authored frame fraction. (Defined here, declared in toon_vis.h, because
   toon_vis.c is at the size limit.) */
void toon_ladder_apply(Cam *c, const float look[3], float ax, float az, float want, float fov, int W, int H)
{
    if (want > 0.02f) {
        for (int it = 0; it < 7; ++it) {
            float fa = 0.0f;
            if (!toon_framing_holds(c, ax, az, &fa)) break;
            if (fabsf(fa - want) < 0.025f) break;
            const float d = sqrtf((c->eye.x - ax) * (c->eye.x - ax) +
                                  (c->eye.z - az) * (c->eye.z - az));
            if (d < 0.10f) break;
            float nd = d * (fa / want);          /* the fraction goes as 1/distance for a fixed subject */
            if (nd > d + 2.0f) nd = d + 2.0f;
            if (nd < d - 2.0f) nd = d - 2.0f;
            if (nd < 0.55f) nd = 0.55f;             /* never inside the subject */
            const float k = nd / d;
            c->eye.x = ax + (c->eye.x - ax) * k;
            c->eye.z = az + (c->eye.z - az) * k;
            /* AIM HIGHER AS THE SHOT GETS TIGHTER: pulling the eye in to reach a close frame without lifting the
               aim put the top of the man's head through the top edge. Wide shots sit low: aim 30 cm above the
               chest. */
            float aimy = look[1] + (want < LADDER_WANT_LO ? LADDER_WANT_LO : 0.0f);
            if (want > LADDER_WANT_LO) {
                float f2 = (want - LADDER_WANT_LO) / LADDER_WANT_SPAN;
                if (f2 > 1.0f) f2 = 1.0f;
                aimy = look[1] + (LADDER_AIM_HEAD - look[1]) * f2;   /* 1.62, not 1.52: at 1.52 the hair still touched the top edge */
            }
            *c = cam_make(c->eye, v3(look[0], aimy, look[2]), fov, W, H);
        }
    }
    /* THE AIM HAS TO BE APPLIED EVEN WHEN THE SIZE IS ALREADY RIGHT (the loop above exits on its first test when
       the framing already matches the ask, and the aim was never recomputed -- proven by a byte-identical frame
       after the change). Applied here, once, outside the loop. */
    {
        float ay = look[1];
        if (want < LADDER_WANT_LO) ay = look[1] + LADDER_WANT_LO;
        else {
            float f2 = (want - LADDER_WANT_LO) / LADDER_WANT_SPAN;
            if (f2 > 1.0f) f2 = 1.0f;
            ay = look[1] + (LADDER_AIM_HEAD - look[1]) * f2;
        }
        *c = cam_make(c->eye, v3(look[0], ay, look[2]), fov, W, H);
    }
}
void toon_solve_camera(ToonStageCtx *x, ToonShot *shc, const FilmShot *fs, FilmFrame fr, float u, float t,
                       float cam[3], float look[3], int placeholder, float motion, int ins, int k)
{
    const ToonShot *sh = shc;
        /* THE GROUND CONTACT POINT MUST BE IN THE FRAME. Measured: the ballast bed tinted pure green produced 0 green
           pixels in a whole 720x1280 frame, because the lens aims at a face from 6 m and the ground a few metres ahead
           projects below the bottom edge. A shot whose subject has no visible ground under him stands in a void, and
           nothing done to the ground can fix that. Guidance for 9:16 is explicit: the tall frame defaults to
           head-to-waist and you have to leave canvas for the feet. So aim lower until they are inside it. */
        /* ...BUT NOT ON AN INSERT. The rule above is about an actor's feet, and an insert is a shot of an OBJECT: it has
           no feet to protect, and the descent still ran, pulling the lens down by up to 1.6 m toward the actor's mark.
           Measured on themark's mark insert (frame 627): the camera was aimed at the roots, the chalk board that was
           raycast onto the bark landed at y 0.14 instead of the chest height the shot asks for, and six placements
           along the shot's own look direction left the top of the frame for that reason. An insert aims at its subject. */
        if (!ins) {
            float ly = look[1];
            V3 fp = v3(sh->ax + (sh->bx - sh->ax) * u, 0.0f, sh->az + (sh->bz - sh->az) * u);   /* CURRENT ground point: the camera travelled with the walk, the start mark did not (why shot 5 at u=1) */
            for (int it = 0; it < 20; ++it) {
                Cam t = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], ly, look[2]), sh->fov, x->RW, x->RH);
                float px, py, pz;
                cam_project(&t, cam_view(&t, fp), &px, &py, &pz);
                if (py < (float)x->RH * 0.97f) break;
                ly -= 0.08f;
            }
            look[1] = ly;
        }
        /* AN INSERT IS AIMED AT ITS SUBJECT, NOT AT A GUESSED POINT. The authored look point is where the shot's
           author thought the object was; when the set's own geometry disagrees, the object sits off-centre and a board
           loses a word off the edge (measured on THE CLOSED frame 27: "THE ROOM" clipped to "THE ROO"). The set knows
           where its fixed objects are, so for inserts the camera asks it. */
        if (ins) { float aim[3]; if (film_insert_aim(sh->set, aim)) { look[0] = aim[0]; look[1] = aim[1]; look[2] = aim[2]; } }
        x->c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, x->RW, x->RH);
        /* AIM BY MEASUREMENT, not by authored numbers. Every camera experiment this project tried in the builder
           changed nothing, because the lens is derived here; and the guard only asks whether feet and head are
           inside the frame, which a body standing at the right edge with a shoulder outside still passes. So when
           the finished camera -- motion included, at this frame's own time -- puts the subject's head outside the
           middle band of the frame, the camera is yawed about its eye until it does not. Measured on film4 frame
           600: subject centre x 0.78 with the right edge cut, against a probe that said 0.59 from the marks.
           The vertical is left alone (headroom is composition); only the horizontal is corrected, and only for a
           subject actually in front of the lens. WU_AIM=0 renders the uncorrected control. */
        {
            const char *aim = getenv("WU_AIM");
            /* AN INSERT IS THE SHOT THAT DELIBERATELY LEAVES HIM OUT -- the re-aim below turns the lens from the
               authored subject onto the actor, at the insert's own distance, so a cutaway onto the sign board
               rendered as a portrait of the boy 2.47 m away. The eye was already right; only the aim was stolen.
               toon_lens.h documents the same decision for the framing guard ("before this flag the camera was
               re-aimed onto the actor and the insert rendered as another portrait of him"); the aim solver needed
               the same guard and did not have it. */
            if (!ins && !(aim && aim[0] == '0')) {
                /* A TWO-SHOT IS CENTRED ON THE PAIR. This loop yaws the lens until the subject's head sits in the middle
                   band of the frame -- and "the subject" was always A's mark. A document could therefore aim its lens
                   between two people, emit a correct camera row, survive every guard, and still ship a frame with A
                   dead centre and B clipped by the right edge: measured on twobit, cam(0.81,1.57,11.25) look(0.81,...)
                   as written, and the drawn frame with A at x 0.49 of width and B cut. The centre of a two-shot is the
                   midpoint of the two marks; with no second body this reduces to exactly what it was. */
                const int two = sh->pose_b > 0 && (sh->cx * sh->cx + sh->cz * sh->cz) < 225.0f;
                const float cur_ax = sh->ax + (sh->bx - sh->ax) * u, cur_az = sh->az + (sh->bz - sh->az) * u;   /* current A position, as the descent */
                const float tgx = two ? 0.5f * (cur_ax + sh->cx) : cur_ax;
                const float tgz = two ? 0.5f * (cur_az + sh->cz) : cur_az;
                for (int it = 0; it < 6; ++it) {
                    V3 sv = cam_view(&x->c, v3(tgx, 1.05f, tgz));
                    if (sv.z <= 0.20f) break;                 /* behind or on the lens: nothing to frame */
                    float px = 0.0f, py = 0.0f, pz = 0.0f;
                    cam_project(&x->c, sv, &px, &py, &pz);
                    float xf = px / (float)x->RW;
                    if (xf >= 0.45f && xf <= 0.55f) break;
                    float focal = 0.5f * (float)x->RW / tanf(0.5f * sh->fov * 0.017453293f);
                    /* DAMPED, because the first version overshot: 0.80 -> 0.27 -> 0.70 in three passes. The
                       projection's effective focal is not the one this estimates from the horizontal fov, so the
                       step is taken at 55% and repeated until the error is inside 0.05 of centre. */
                    float err = 0.55f * atan2f(px - 0.5f * (float)x->RW, focal);
                    /* rotate the aim about the eye's vertical axis: the eye does not move, the shot stays its size */
                    float tx = look[0] - x->c.eye.x, tz = look[2] - x->c.eye.z;
                    float se = sinf(err), ce = cosf(err);
                    look[0] = x->c.eye.x + tx * ce - tz * se;
                    look[2] = x->c.eye.z + tx * se + tz * ce;
                    x->c = cam_make(x->c.eye, v3(look[0], look[1], look[2]), sh->fov, x->RW, x->RH);
                    if (getenv("WU_CAMDBG"))
                        fprintf(stderr, "aim: x was %.2f, yawed %.1f deg\n", (double)xf, (double)(err * 57.29578f));
                }
            }
        }
        /* THE ENVELOPE COMES FROM THE WORD ON SCREEN, NOT FROM A STALE TABLE. TOON_ENV is 1555 samples at 60 Hz for a
           25.9 s film - correct length, wrong content: nothing in the C build regenerates it, so at 30 fps frame 210
           indexes TOON_ENV[420] which is 0.000 while the caption reads "louder". tools/audio_rms.c measured the result
           as correlation 0.031 and nobody could see why from the picture. film_caption_at is the authority on which word
           is live - the same call the caption target uses - so the envelope is that word's window times a syllable
           shape. The table stays for the films that still generate one; this film asks the document. */
        /* env lives in the ctx now (x->env): declared by the branch below */
        {
            float al = 0.0f;
            const char *cap = film_caption_at(x->fl, t, &al);   /* kept for the debug print below */
            x->env = env_smooth_at(x->fl, t);   /* follower: raw syllable-gated term flapped at 4.6 Hz (see toon_env.c) */
            if (getenv("WU_ENVDBG"))
                fprintf(stderr, "envd %d t %.2f cap '%s' alpha %.2f env %.3f\n", (int)fr.frame, (double)t,
                        cap && cap[0] ? cap : "-", (double)al, (double)x->env);
        }
        /* TIMELINE DUMP. The frame numbers in this file have been quoted in reports while the engine's own shot index and
           frame counter disagreed with a parse of toon_script.h -- "shot 8, local 3.01" where the parse said shot 1, and
           --from=200 printing frame 20. Rather than keep reasoning from a parse, this walks the real loop and prints what
           the renderer believes, one line per frame, and renders nothing. */
        if (getenv("WU_DUMP_TIMELINE")) {
            fprintf(stderr, "t %u shot %d talker %d line %d local %.3f env %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)x->env);
            return;
        }
        if (k == x->k0 && getenv("TOON_PROBE")) {
            float sx0, sy0, sz0, sx1, sy1, sz1;
            V3 v0 = cam_view(&x->c, v3(sh->ax, 0.0f, sh->az));
            V3 v1 = cam_view(&x->c, v3(sh->ax, 1.92f, sh->az));
            cam_project(&x->c, v0, &sx0, &sy0, &sz0);
            cam_project(&x->c, v1, &sx1, &sy1, &sz1);
            /* THE HORIZONTAL IS THE MISSING HALF OF THIS PROBE. feet/head say how TALL the subject is in frame, which a
               body standing at the right edge with a shoulder outside still passes -- the off-centre portrait shipped
               four times while this line read "frac 0.65". x is the subject's centre as a fraction of frame width:
               0.5 is centred, and outside 0.18-0.82 is the defect the eye keeps catching and the gate never saw. */
            printf("toon: shot %d feet y=%.1f head y=%.1f of %d (frac %.2f) x %.2f dist %.2f%s\n",
                   fr.shot, (double)sy0, (double)sy1, x->RH, (double)((sy0 - sy1) / (double)x->RH),
                   (double)(sx0 / (double)x->RW),
                   (double)vlen(vsub(v3(sh->ax, 1.0f, sh->az), x->c.eye)),
                   (sx0 / (double)x->RW < 0.18 || sx0 / (double)x->RW > 0.82) ? "  <- OFF CENTRE" : "");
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
        /* WHERE THE CAST STANDS, from the one rule the solver also measures with (toon_cast_place): A on his
           authored path, B on the shot's look point, no standing-room offset yet (the decision is made a few lines
           down), then B kept a shoulder's width from A. Moving a mark 56 m off the set is a missing value, not a
           staging choice, and the rule snaps it to the look point. */
        toon_cast_place(&x->pa, &x->pb, sh->ax, sh->az, sh->bx, sh->bz, u, sh->cx, sh->cz, stand_y, 0, 0.0f, 0.0f,
                        x->c.eye.x, x->c.eye.z, sh->bx2, sh->bz2);
        /* A HEAD CLOSE-UP IS AIMED AT THE MAN, NOT AT THE MARK. The generator solved the lens for the authored
           mark, and the mark is not where the actor is: the walk rule interpolates him between marks, the framing
           guard re-aims, and standing room shifts him. At 8 m none of that is visible; at 0.5 m it is a picture of
           empty pavement. Unreal's Look At node takes a socket on the animated mesh for exactly this reason -- the
           target is the thing, not the plan. Everything here is recomputed from pa, the position the cast rule just
           produced, and from the shot's own lens. */
        if (0 && sh->head_frame) {   /* DISABLED: THE DUPLICATE. Two head solves exist in this file -- this prologue one and
                                        the last-writer one below -- and a fill change reached one while an approach change
                                        reached neither, which is the signature of editing a path that is not live. Kept as a
                                        marker so nobody re-adds a third; delete outright once the late solve is trusted. */
            /* DEAD TWIN of the live head solve below: if this block is ever re-enabled, port the live constants
               first (skull 0.52 incl. hair block, aim at head centre offset 0.03 -- the 0.16 forward aim put the
               head half a portrait half-frame off-axis and cropped hair at any fill; 0.40 skull framed too tight). */
            const float skull = 0.40f;
            float fill = (sh->head_fill > 0.25f && sh->head_fill < 1.10f) ? sh->head_fill : 0.75f;
            float hid = sh->fov * 3.14159265f / CAM_FULL_DEG;
            float d = skull / (2.0f * tanf(hid) * fill);
            if (d < 0.42f) d = 0.42f;
            /* STAND IN FRONT OF THE FACE, NOT IN FRONT OF THE BODY. The approach vector used to be the lens's own
               side of the actor, which is where the BODY is front-lit from -- but this shot turns the man 102 degrees, so
               his face points across the street and the camera framed the back of his skull. yaw 0 faces the lens
               (filmc's own convention), so the facing direction is (sin yaw, cos yaw); the close-up stands there, swung
               20 degrees for a three-quarter rather than a passport photo. */
            const float yaw3 = sh->ayaw + 0.35f;
            float vx = sinf(yaw3), vz = cosf(yaw3);
            float vl = sqrtf(vx * vx + vz * vz);
            if (vl < 1e-4f) { vx = 0.0f; vz = 1.0f; vl = 1.0f; }
            /* AIM AT THE FACE PLANE, NOT AT THE SPINE. The head is turned, so the face sits ~0.19 m in front of the body
               axis along the actor's own forward; aiming at the axis put the eye at the edge of frame and the nose off it. */
            look[0] = x->pa.x + sinf(sh->ayaw) * 0.19f;
            look[2] = x->pa.z + cosf(sh->ayaw) * 0.19f;
            /* THE SKULL SITS AT 1.76 IN WORLD TERMS, not 1.53 above the mark: pa.y is the ground contact the cast
               rule reports (0 on the pavement), so adding 1.53 aimed the lens at the chest and filled the frame with
               shirt. Height is measured from the ground the body stands on. */
            /* THE CAST IS 2.57 m TALL ON SCREEN, NOT 1.92. dist_for_size has known this for a while (its comment
               measures hair row 288 to sole row 970 at 6.64 m), and 1.76 is the skull centre in the MESH's own units --
               the body is scaled on placement, so 1.76 put the lens at the collar and the face sat above the top edge.
               2.36 is that same skull centre after the scale. */
            look[1] = (x->pa.y > 0.05f ? x->pa.y : 0.0f) + (getenv("WU_HEAD_Y") ? (float)atof(getenv("WU_HEAD_Y")) : 1.70f);
            /* THE FACE IS ON THE OTHER SIDE OF THE SKULL. Standing 0.55 m from the head on the lens's own side framed
               a blank yellow cap: build_face draws the features on the head's -z plane, so a close-up has to stand in
               front of the face, not in front of the body. Flipping the approach vector puts the lens where the eyes
               are looking. At 8 m the difference was invisible; at half a metre it is the whole shot. */
            /* WRITE IT INTO THE SHOT'S OWN CAMERA ARRAYS. Everything downstream -- the travel, the sway, the push,
               the guard's rebuild -- reconstructs the lens from cam[] and look[], so a cam_make() here that only
               touched the local `c` was overwritten one statement later and the close-up rendered as the wide it
               replaced. The override has to land where the pipeline reads. */
            cam[0] = look[0] + vx / vl * d;
            cam[1] = look[1] + 0.02f;
            cam[2] = look[2] + vz / vl * d;
            x->c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, x->RW, x->RH);
            /* THE ARRAY IS THE REAL CAMERA. Line 668 says the pipeline reconstructs the lens from cam[] and
               look[], which is why a solve that writes only the struct gets discarded -- the same fault the
               prologue path had. Write BOTH: c is what this frame draws with, cam[] is what a later rebuild reads. */
            cam[0] = x->c.eye.x; cam[1] = x->c.eye.y; cam[2] = x->c.eye.z;
            if (getenv("WU_CAMARR")) fprintf(stderr, "camarr cam[] (%.2f,%.2f,%.2f) c.eye (%.2f,%.2f,%.2f)\n",
                (double)cam[0],(double)cam[1],(double)cam[2],(double)x->c.eye.x,(double)x->c.eye.y,(double)x->c.eye.z);
            if (getenv("WU_HEADDBG2"))
                fprintf(stderr, "headdbg pa (%.2f,%.2f,%.2f) eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f) d %.2f fov %.1f\n",
                        (double)x->pa.x, (double)x->pa.y, (double)x->pa.z, (double)x->c.eye.x, (double)x->c.eye.y, (double)x->c.eye.z,
                        (double)look[0], (double)look[1], (double)look[2], (double)d, (double)sh->fov);
        }
        if (getenv("WU_YAW_DEBUG") && k == x->k0)
            fprintf(stderr, "shot %d ayaw %.2f rad (%.0f deg) az %.2f cam z %.2f  facing %s\n", (int)fr.shot,
                    (double)sh->ayaw, (double)(sh->ayaw * 57.2958f), (double)sh->az, (double)x->c.eye.z,
                    cosf(sh->ayaw) > 0 ? "AWAY from camera" : "TOWARD camera");
        FilmShot drawn_shot = *fs;
        film_set_lamp(sh->lamp);
        /* THE LAMP IN THE WOODS. `lamp` above is the rail signal's three lenses and does nothing on this set, which is
           why THE LAMP HILL lit a lamp that was never in frame. `post` is the fixture the film is named after. */
#ifdef TOON_HAS_POST
        film_set_post(sh->post);
#endif
        film_set_train(sh->train_x10, sh->train_two);
#ifdef TOON_HAS_RAIN
        film_set_wet((fr.shot < (int)(sizeof TOON_RAIN / sizeof TOON_RAIN[0])) ? TOON_RAIN[fr.shot] : 0);
#else
        film_set_wet(0);
#endif
        /* NOT inside the rain guard. Nesting this in #ifdef TOON_HAS_RAIN meant a film without weather never set
           the flag, so the woods mark silently never drew in a dry film -- exactly the failure mode this codebase
           has hit before with #ifdef on a name that is a macro in one film and absent in another. */
#ifdef TOON_HAS_CHALK
        if (getenv("WU_MARK_DEBUG") && k == x->k0)
            fprintf(stderr, "chalk-call frame %d shot %d value %d\n", (int)k, (int)fr.shot,
                    (fr.shot < (int)(sizeof TOON_CHALK / sizeof TOON_CHALK[0])) ? TOON_CHALK[fr.shot] : -1);
        film_set_mark((fr.shot < (int)(sizeof TOON_CHALK / sizeof TOON_CHALK[0])) ? TOON_CHALK[fr.shot] : 0);
#else
        film_set_mark(0);
#endif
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
        /* NO MORE #ifdef. The guard existed because a film's generated header might not carry the field, so the bus was
           compiled out of every film whose record disagreed with the renderer -- and since the header and the shared
           struct had drifted, that was every film. bus_mode is in tools/toon_shot.h now, last in the record so no
           existing positional initialiser moved. */
        film_set_bus(sh->bus_mode);
        film_set_whiteline(sh->whiteline > 0.5f);
        {
            /* THE BUS ARRIVES. The document carries ONE bus_z per shot, so the vehicle sat parked for the whole take and
               the beat whose line is "The bus came" showed a bus that had already come and stopped. The approach is derived
               from the shot's own clock - fr.local over sh->dur, eased so it decelerates into the kerb - which needs no new
               document field and no change to the generated header. 3.2 m over the shot at 12 frames reads as a pull-up,
               not a lurch. */
            float bu = sh->dur > 0.01f ? fr.local / sh->dur : 0.0f;
            if (bu < 0.0f) bu = 0.0f;
            if (bu > 1.0f) bu = 1.0f;
            float bease = bu * bu * (3.0f - 2.0f * bu);
            float bz = sh->bus_z + (sh->bus_mode > 0 ? 3.2f * (1.0f - bease) : 0.0f);
            film_set_bus_place(sh->bus_x, bz);
        }
        if (getenv("WU_BUSDBG")) fprintf(stderr, "bus set shot %d mode %d x %.2f z %.2f\n", (int)fr.shot, sh->bus_mode, (double)sh->bus_x, (double)sh->bus_z);
        /* REFRAME A SHOT THAT HIDES ITS SUBJECT -- decided once per shot, from the SHOT. The search used to run on the
           first frame of the shot that this process happened to render, with that frame's lens and mark: `./film10
           --from=110 --to=110` chose one angle for shot 0 and a full render chose another, so the same frame was two
           different pictures depending on what was asked for first, and an angle that rescued the opening could
           abandon the ending. toon_vis.c measures the first, middle and last frame of the shot for each candidate and
           owns the reasoning; this loop only says when, and applies one answer to every frame of the shot. */
        static ToonReframe g_rf[CAM_RF_N];
        static int g_rf_done[CAM_RF_N];
        /* A CLOSE-UP IS NOT A HIDDEN SUBJECT. The reframe guard exists for a wide that put the man behind the stand or
           under a crowd body: it measures how much of the actor the frame shows and, if too little, swings the camera.
           At 0.73 m a HEAD fills the frame and the body does not, so the guard fires on every frame of a close-up and
           backs the lens out to a wide -- which is why the head shots kept rendering as full figures with a big head at
           the top. The guard has nothing to say about a shot whose framing is deliberately the head. */
        if (sh->head_frame) { g_rf_done[fr.shot & (CAM_RF_N - 1)] = 1; }
        /* TOON_HAS_CROWD was defined by no script header anywhere, so this call compiled out in every film and the
           authored crowd field was dead — only the WU_CROWD_N env override ever drew ranks (measured 2026-12-07 on the
           parody batch; same silent-ifdef class as TOON_VIS_INS). The field is in the canonical record; zero draws
           nothing (film_crowd_massing returns on count<=0), so the call is unconditional now. */
        film_set_crowd(sh->crowd);   /* ranks behind the subject, authored per shot */
        if (toon_autofix_on() && x->sets && !ins && !g_rf_done[fr.shot & (CAM_RF_N - 1)]) {   /* !ins: see toon_insert.h */
            ToonReframeReq rq;
            memset(&rq, 0, sizeof rq);
            rq.shot = fs; rq.sets = x->sets;
            /* BOTH BODIES. The solver protects the body the frame's verdict will name (toon_vis_pick), so it has to
               have both to pick between -- before item 31 it was handed A and measured A for the whole shot, and on
               ./toon shot 14 it scored a shot "0.00 visible" while every frame's verdict named B at 1.00. */
            rq.actor = x->A; rq.actor_b = x->B; rq.pose_b = sh->pose_b; rq.byaw = sh->byaw;
            rq.index = fr.shot; rq.W = x->RW; rq.H = x->RH;
            rq.placeholder = placeholder; rq.night = sh->night; rq.pose = sh->pose_a;
            rq.dur = sh->dur; rq.t0 = t - fr.local;
            rq.ax = sh->ax; rq.az = sh->az; rq.bx = sh->bx; rq.bz = sh->bz; rq.cx = sh->cx; rq.cz = sh->cz; rq.bx2 = sh->bx2; rq.bz2 = sh->bz2;
            rq.stand_y = stand_y; rq.ayaw = sh->ayaw; rq.ayaw1 = sh->ayaw1; rq.motion = motion;
            rq.fps = (float)FPS; rq.glow_gain = x->glow_gain;
            rq.hold = film_hold_of(x->fl, fr.shot); rq.fl = x->fl; rq.talker = sh->talker; rq.ins = ins;
#ifdef TOON_SHOT_WANT
            rq.want = sh->want;   /* the ladder the probe must reproduce (toon_ladder_apply) */
            rq.want_on = 1;
            rq.roll = sh->roll;
#endif
            if (getenv("WU_SHOTDBG"))
                fprintf(stderr, "shot %d marks a(%.2f,%.2f) b(%.2f,%.2f) c(%.2f,%.2f) cam(%.2f,%.2f,%.2f)\n",
                        fr.shot, (double)sh->ax, (double)sh->az, (double)sh->bx, (double)sh->bz,
                        (double)sh->cx, (double)sh->cz, (double)sh->cam[0], (double)sh->cam[1], (double)sh->cam[2]);
            /* THE SOLVER DOES NOT FRAME TWO PEOPLE. It turns the lens around whichever body it picks and refuses
               angles where one is occluded -- but a body pushed outside the frame is never rasterised, so it is never
               counted as hidden, and it scored a half-visible second person 1.00 and called the shot clear. Until the
               visibility metric knows about the crop, a shot that declares a second body keeps the framing its document
               authored: `"look"` between the pair, `size` chosen to hold both. Printed, not silent. */
            if (sh->pose_b > 0 && !getenv("WU_RF_TWOSHOT")) {
                /* Printed unconditionally: the WU_RF_DEBUG gate made the skip invisible to subject_gate. */
                fprintf(stderr, "reframe: shot %d is a two-shot (pose_b %d) -- document framing kept, solver skipped\n",
                        fr.shot, sh->pose_b);
            } else if (toon_reframe_solve(&rq, &g_rf[fr.shot & (CAM_RF_N - 1)])) {
                const ToonReframe *rf = &g_rf[fr.shot & (CAM_RF_N - 1)];
                if (rf->room)
                    fprintf(stderr, "standing room: shot %d, no angle cleared it; %c's mark moved %.1f m toward the "
                                    "lens, subject %.2f visible over %d sample(s)\n",
                            fr.shot, rf->who ? 'B' : 'A', 0.5 * (double)rf->room, (double)rf->vis, rf->samples);
                /* THE BODY AND THE SAMPLE ARE PRINTED, not just the number: the number is the worst sample's
                   visibility OF ONE BODY, and a reader (or a gate) that does not know which body cannot tell whether
                   the search and the verdict are talking about the same character. */
                fprintf(stderr, "autofix shot %d: chose %.0f deg, subject %.2f visible (actor %c at u %.2f, worst of "
                                "%d sample(s))\n",
                        fr.shot, (double)(rf->az * 57.2958f), (double)rf->vis, rf->vis_who ? 'B' : 'A',
                        (double)rf->worst_u, rf->samples);
                g_rf_done[fr.shot & (CAM_RF_N - 1)] = 1;
            }
        }
        if (toon_autofix_on() && g_rf_done[fr.shot & (CAM_RF_N - 1)]) {
            const ToonReframe *rf = &g_rf[fr.shot & (CAM_RF_N - 1)];
            /* THE MARK THAT MOVES IS THE ONE THE SOLVER PROTECTED. Standing room used to shift A unconditionally, so a
               shot whose subject was B would have walked the background actor toward the lens. The pair is re-placed
               by the rule the solver measured with, so the separation is recomputed from the moved mark rather than
               left where the other body used to be. */
            if (rf->off_x != 0.0f || rf->off_z != 0.0f)
                toon_cast_place(&x->pa, &x->pb, sh->ax, sh->az, sh->bx, sh->bz, u, sh->cx, sh->cz, stand_y,
                                rf->who, rf->off_x, rf->off_z, x->c.eye.x, x->c.eye.z, sh->bx2, sh->bz2);
            if (rf->az != 0.0f) {
                float sx = 0.5f * (sh->ax + sh->bx), sz = 0.5f * (sh->az + sh->bz);
                float rx0 = cam[0] - sx, rz0 = cam[2] - sz, a = rf->az;
                cam[0] = sx + rx0 * cosf(a) - rz0 * sinf(a);
                cam[2] = sz + rx0 * sinf(a) + rz0 * cosf(a);
                x->c = cam_make(v3(cam[0], cam[1], cam[2]), v3(look[0], look[1], look[2]), sh->fov, x->RW, x->RH);
            }
        }
        /* WHAT SIZE THE FRAME ACTUALLY GETS. The ladder lives in the generator as a camera distance, and three things
           stand between that distance and the picture: the framing guard's re-aim, backing the eye out of the
           shopfront stand, and the travel/sway in toon_lens_at. The guard decides with toon_framing_holds, so the
           landed number is measured with the same function on the final camera -- one line per shot, on its first
           frame, or 23 answers turn into 69. A film whose every line reads 0.60 is a film with one setup. */
        /* THE LADDER MUST SURVIVE THE GUARD. The generator asks for a size by placing the eye at a distance, and the
           framing guard then re-aims and backs the eye out of whatever it thinks it is standing in -- so an authored
           0.60 landed at 0.47 and a 0.42 at 0.33, and a four-class ladder arrived as one medium shot. That is why every
           frame of this film looked the same. The guard's own measure is the truth, so close the loop on it: move the eye
           along the view ray until toon_framing_holds reports the size the beat asked for. Bounded to two metres either
           side and stopped early when the guard refuses the shot outright. Shared with the solver's probe
           (toon_ladder_apply in toon_vis.c): the search must measure this camera, not the pre-ladder one -- why
           shot 12 shipped a man out of frame left while the solver read 0.78. */
#ifdef TOON_SHOT_WANT
        toon_ladder_apply(&x->c, look, sh->ax + (sh->bx - sh->ax) * u, sh->az + (sh->bz - sh->az) * u, sh->want, sh->fov, x->RW, x->RH); /* current position, as descent/aim above */
#endif
        /* THE LAST WRITER WINS, SO THE HEAD SOLVE GOES LAST. Everything above rebuilds the lens: the guard's swing, the
           stand's back-off, and finally the size ladder's re-aim at 0.30-0.65 of frame -- which, on a close-up, aims at
           the chin and hands back a body shot. This is the same solve as the one in the shot prologue, applied after the
           last cam_make in the frame's path, which is the only place an override survives. */
        if (sh->head_frame == 2) { float oeye[3], olk[3];
            toon_ots_eye(x->pa, x->pb, sh->ayaw, sh->byaw, sh->head_b, oeye, olk);
            x->c = cam_make(v3(oeye[0], oeye[1], oeye[2]), v3(olk[0], olk[1], olk[2]), sh->fov, x->RW, x->RH);
            if (getenv("WU_HEADDBG2")) fprintf(stderr, "otsdbg eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f)\n", (double)oeye[0], (double)oeye[1], (double)oeye[2], (double)olk[0], (double)olk[1], (double)olk[2]);
        } else if (sh->head_frame) {
            const float skull = 0.52f;   /* head BLOCK incl. hair ~0.52m; 0.40 cropped hair at portrait widths at any fill */
            float fill = (sh->head_fill > 0.25f && sh->head_fill < 1.10f) ? sh->head_fill : 0.55f;
            if (getenv("WU_HEAD_FILL")) fill = (float)atof(getenv("WU_HEAD_FILL"));
            float d = skull / (2.0f * tanf(sh->fov * 3.14159265f / CAM_FULL_DEG) * fill);
            if (d < 0.42f) d = 0.42f;
            /* SUBJECT KEY (GAPS E): head_b frames the OTHER man -- same solve from B's mark and yaw. */
            V3 hp = sh->head_b ? x->pb : x->pa; float hyaw = sh->head_b ? sh->byaw : sh->ayaw;
            float hy = (hp.y > 0.05f ? hp.y : 0.0f) + (getenv("WU_HEAD_Y") ? (float)atof(getenv("WU_HEAD_Y")) : 1.76f);
            float fx = sinf(hyaw), fz2 = cosf(hyaw);
            look[0] = hp.x + fx * 0.03f; look[1] = hy; look[2] = hp.z + fz2 * 0.03f;   /* aim at the head CENTRE: 0.16 put the aim point half a portrait half-frame off-axis, cropping the hair on one side at any fill */
            /* STAND IN FRONT OF HIM. yaw 0 faces the lens, so the actor's own forward is (sin, cos) AWAY from the
               camera -- placing the lens there frames the back of his head, which is exactly what frame 430 showed once
               the emit/struct bug stopped overriding this path. Negated, with the 20-degree three-quarter kept. */
            float ax = sinf(hyaw + 0.18f), az2 = cosf(hyaw + 0.18f);   /* 20 deg put the far edge of the skull
                                                     against the frame edge on the turn beat; 10 deg keeps the face centred */
            float al = sqrtf(ax * ax + az2 * az2);
            x->c = cam_make(v3(look[0] + ax / al * d, look[1] + 0.02f, look[2] + az2 / al * d),
                         v3(look[0], look[1], look[2]), sh->fov, x->RW, x->RH);
            if (getenv("WU_HEADDBG2"))
                fprintf(stderr, "headdbg-late eye (%.2f,%.2f,%.2f) look (%.2f,%.2f,%.2f) d %.2f\n",
                        (double)x->c.eye.x, (double)x->c.eye.y, (double)x->c.eye.z,
                        (double)look[0], (double)look[1], (double)look[2], (double)d);
        }
        { static int tbl; if (getenv("WU_TBL") && !tbl) { tbl = 1;
            for (int i = 0; i < TOON_SHOT_N; i++)
                fprintf(stderr, "tbl %d bus %d head %d fill %.3f bx %.2f bz %.2f\n", i,
                        TOON_SHOT[i].bus_mode, TOON_SHOT[i].head_frame, (double)TOON_SHOT[i].head_fill,
                        (double)TOON_SHOT[i].bus_x, (double)TOON_SHOT[i].bus_z); } }
        if (getenv("WU_CAM2")) fprintf(stderr, "camafter shot %d eye (%.2f,%.2f,%.2f) fov %.1f head %d\n",
                                       fr.shot, (double)x->c.eye.x,(double)x->c.eye.y,(double)x->c.eye.z,(double)sh->fov, sh->head_frame);
        cam_roll_apply(&x->c, cam_roll_degrees(sh->roll));   /* Dutch tilt last: every rebuild above wins over it otherwise */
        toon_report_size(&x->c, sh, fr.shot);
        const int profL = getenv("WU_PROF") != NULL;
        double pl0 = profL ? wu_now() : 0.0;
        frame_clear(x->f, 34, 38, 46);
        glow_clear(x->f);
        toon_sky_paint_night(x->f, t, sh->night);   /* night is a mode of the sky, not an absence of one */
        FilmLightReq lr;
        lr.set = sh->set; lr.night = sh->night;
        lr.strength = film_world_light_strength(sh->set, sh->night, sh->light_strength);
        lr.dist = film_world_light_dist(sh->set, sh->night, sh->light_dist);
        lr.key_gain = 1.0f; lr.bounce = 14.0f; lr.bounce_y = -1.0f;
        /* the key sits in front of whoever is talking, at head height and a little above: a key between two
           people at waist height lights the floor and leaves both faces in shadow, which is what the first
           pass of this film actually rendered. */
        V3 talk_at = (sh->talker == 2) ? x->pb : x->pa;
        lr.key_pos[0] = talk_at.x * 0.6f;
        lr.key_pos[1] = 2.55f;
        lr.key_pos[2] = talk_at.z + 2.1f;
        if (sh->set == WU_SET_WOODS) lr.key_pos[0] = lr.key_pos[1] = lr.key_pos[2] = 0.0f;
        /* THE KEY'S COLOUR IS THE DOCUMENT'S WHEN IT SAYS ONE. These three lines used to be unconditional, and
           FilmLight has carried key/fill/rim since it was written: the record could hold a sodium key and the renderer
           overwrote it with 1.0/0.96/0.90 for every shot of every film. Zero means "the renderer's default", so every
           document written before this changes by exactly nothing. */
#ifdef TOON_HAS_KEYCOL
        /* THE KEY'S COLOUR IS THE DOCUMENT'S WHEN IT SAYS ONE (zero = the renderer's default, so nothing changes for a
           film that never sets it). A script that predates the field expands to the defaults alone. */
        const int has_lc = (sh->key[0] || sh->key[1] || sh->key[2]);
        lr.key[0]  = has_lc ? sh->key[0]  : 1.00f; lr.key[1]  = has_lc ? sh->key[1]  : 0.96f; lr.key[2]  = has_lc ? sh->key[2]  : 0.90f;
        lr.fill[0] = has_lc ? sh->fill[0] : 0.62f; lr.fill[1] = has_lc ? sh->fill[1] : 0.68f; lr.fill[2] = has_lc ? sh->fill[2] : 0.82f;
        lr.rim[0]  = has_lc ? sh->rim[0]  : 0.78f; lr.rim[1]  = has_lc ? sh->rim[1]  : 0.80f; lr.rim[2]  = has_lc ? sh->rim[2]  : 0.92f;
#else
        lr.key[0] = 1.00f; lr.key[1] = 0.96f; lr.key[2] = 0.90f;
        lr.fill[0] = 0.62f; lr.fill[1] = 0.68f; lr.fill[2] = 0.82f;
        lr.rim[0] = 0.78f; lr.rim[1] = 0.80f; lr.rim[2] = 0.92f;
#endif
        rig_free(x->rig);
        lr.sky = &fs->sky;    /* the document may ask the set's ambient to follow its sky (FilmSky.amb_from_sky) */
        x->rig = film_light_build(x->f, &x->c, &lr);
        rig_apply(x->rig, x->f);
        film_light_after(x->f, &x->c, sh->set, sh->night);
        if (profL) fprintf(stderr, "PROF clear+sky+light %6.1f ms\n", 1000*(wu_now()-pl0));
        /* The character is NOT put in the shadow map: he is inside his own map at 512-1024 texels, and the blocky
           self-shadow crawling over his face is the "all of the shadows look weird" complaint. NULL means cast none,
           receive none; a flat-lit figure with a clean contact shadow reads better in this style. */
        x->prof = getenv("WU_PROF") != NULL;
        x->pt0 = x->prof ? wu_now() : 0.0;
        film_set_night(sh->night);
        grasp_clear();   /* the registry is per-frame: the set rebuilt below re-registers its graspables */
        film_build_set(x->f, &x->c, &drawn_shot, x->sets, fr.local, sh->dur, x->glow_gain, NULL, x->pa, sh->night);
        x->pt1 = x->prof ? wu_now() : 0.0;
        /* THE LENS CAN BE INSIDE THE SET AND NOTHING SAYS SO. themark's mark insert (look target -2.43,1.6,-2.86 at size
           0.9) put the eye inside a canopy and rendered a frame of pure neon green with a brown slab across it -- a broken
           shot that no test caught, because every gate looks at luma and geometry counts, not at where the eye ended up.
           Sample the world-position buffer: if the nearest surface is closer than a near plane, the camera is inside
           something and the shot is not the shot the document describes. */
        { static int g_cam_probe[CAM_RF_N];
          if (x->f->gwp && !g_cam_probe[fr.shot & (CAM_RF_N - 1)]) {
              g_cam_probe[fr.shot & (CAM_RF_N - 1)] = 1;
              float best = 1e9f; int bu = 0, bv = 0;
              for (int sy = 1; sy <= 3; ++sy) {
                  for (int sx = 1; sx <= 3; ++sx) {
                      const int px = x->f->w * sx / 4, py = x->f->h * sy / 4;
                      const float *w = &x->f->gwp[((size_t)py * (size_t)x->f->w + (size_t)px) * 3];
                      if (w[0] == 0.0f && w[1] == 0.0f && w[2] == 0.0f) continue;    /* sky, nothing written */
                      const float dx = w[0] - x->c.eye.x, dy = w[1] - x->c.eye.y, dz = w[2] - x->c.eye.z;
                      const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                      if (d < best) { best = d; bu = px; bv = py; }
                  }
              }
              if (getenv("WU_CAMPROBE")) {
                  float cu = 0, cv = 0, cz = 0;
                  cam_project(&x->c, cam_view(&x->c, v3(-2.43f, 1.57f, -2.844f)), &cu, &cv, &cz);
                  fprintf(stderr, "toon: campobe chalk projects u %.0f v %.0f z %.2f (frame %dx%d)\n",
                          (double)cu, (double)cv, (double)cz, x->f->w, x->f->h); }
              if (getenv("WU_CAMPROBE"))
                  fprintf(stderr, "toon: campobe shot %d gwp %d best %.3f m at (%d,%d) eye %.2f %.2f %.2f\n", fr.shot,
                          x->f->gwp != NULL, (double)best, bu, bv, (double)x->c.eye.x, (double)x->c.eye.y, (double)x->c.eye.z);
              if (best < 0.35f)
                  fprintf(stderr, "toon: shot %d LENS INSIDE GEOMETRY -- nearest surface %.3f m at (%d,%d); this frame is "
                                  "not the shot the document describes\n", fr.shot, (double)best, bu, bv);
          } }
        int talker = sh->talker; { const char *ft = getenv("WU_FORCE_TALKER"); if (ft) talker = atoi(ft); }
        x->envA = (talker == 1) ? x->env : 0.0f; x->envB = (talker == 2) ? x->env : 0.0f;
        { float el = env_smooth_at(x->fl, t + 0.133f);   /* lead envelope through the SAME follower */
          /* SAME source as x->env above, 4 frames ahead (30 fps): the pose pulls back before the hit. */
          x->envA1 = (talker == 1) ? el : 0.0f; x->envB1 = (talker == 2) ? el : 0.0f; }
}
