/* toon_stage -- one frame of the toon staging loop, moved out of toon.c main by the size gate. The body
   is verbatim except main's locals arriving through ToonStageCtx and the loop's own breaks becoming
   done-flag returns. det_gate (zero- vs pattern-initialised builds) is the guard that this changed
   nothing in the picture. */
#define _POSIX_C_SOURCE 200809L
#ifndef TOON_FPS
#define TOON_FPS 30
#endif
#define FPS TOON_FPS
/* Stage constants (values unchanged): placeholder-mark radius, rad->deg for debug
   prints, and the off-frame projection margin for contact shadows. */
#define STAGE_RAD2DEG       57.2958f
#define STAGE_CH 3
#define STAGE_PROJ_MARGIN   40.0f
#define WU_PROF_PHASE 1
#include "wu_f16.h"
#include "toon_stage.h"
#include "../src/wu_render.h"
#include "../src/wu_film.h"
#include "../src/wu_light.h"
#include "../src/wu_frame.h"
#include "toon_ink.h"
#include "film_exr.h"
#include "toon_grasp.h"     /* grasp_add: the carried dog's torso is a grasp collider */
#include "film_dog.h"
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
#include "toon_looks.h"
#include "film_gait.h"
#include "film_shadow.h"
#include "toon_dial.h"
#include "toon_lens.h"
#include "toon_sky.h"
#ifndef TOON_SCRIPT_FILE
#define TOON_SCRIPT_FILE "toon_script.h"
#endif
#include TOON_SCRIPT_FILE
#include "toon_stage_sanitize.h"  /* sanitise block split out (size gate) */
#include "toon_props.h"     /* toon_stage_props_pre/post: dog/monitor/keyboard staging (after the script header: guards make the second include a no-op) */
#include "toon_insert.h"
#include "toon_size.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "toon_env.h"
void toon_solve_camera(ToonStageCtx *x, ToonShot *shc, const FilmShot *fs, FilmFrame fr, float u, float t,
                       float cam[3], float look[3], int placeholder, float motion, int ins, int k);
void toon_stage_frame(ToonStageCtx *x, int k) { film_sets_frame(k);
        float t = (float)k / (float)FPS;
        FilmFrame fr = film_at(x->fl, t);
        if (fr.shot < 0) { x->done = 1; return; }
        /* Bind this shot's cast before anything reads A/B: the shot record names them by tag, and
           the pool keeps every character built once. NULL tags fall back to the first two. */
        {
            const ToonShot *bs = &TOON_SHOT[fr.shot];
            toon_cast_bind(bs->tag_a, bs->tag_b, &x->A, &x->B);
        }
        /* ON TWOS (the cartoon standard: 12 drawings/s at 24 fps): a held frame is not
           rendered, it is rewritten. Two things make that sound rather than a smear:
           (1) pose time is QUANTIZED before anything reads it — fr.local is replaced by
           the shot's quantized frame time and t follows, so gait, camera sway/drift,
           titles and set dressing all see the same held drawing a re-render would
           produce (the film_cut rule); (2) reuse only when the previous frame was
           actually rendered (k == last_k+1) in the same shot and cut_changed says this
           tick is not a new drawing. WU_HOLD=1 (authored in toon.c) disables both. */
        if (film_hold_of(x->fl, fr.shot) > 1) {
            if (!x->nowrite && x->have_prev && k == x->last_k + 1 && fr.shot == x->last_shot && !fr.changed) {
                if (x->preroll) { x->last_k = k; return; }   /* held in a full run too: no pose advances, no write */
                const Frame *wfr = x->SS > 1 ? x->fo : x->f;
                if (!x->nowrite && !y4m_frame(x->yw, wfr)) { printf("toon: frame %d failed\n", k); x->done = 1; return; }
                (*x->drawn)++;
                x->held_count++; film_exr_stage_export(x->f, k, x->RW, x->RH); if (getenv("WU_VIS")) { ToonVisId vid = { (unsigned)k, fr.shot }; toon_vis_report(x->f, &x->c, x->RW, x->RH, vid, x->A, x->pa, x->ayaw, x->B, x->pb, x->byaw); }
                x->last_k = k;
                return;
            }
            float qlocal = (float)fr.frame / (float)FPS;
            t += qlocal - fr.local;
            fr.local = qlocal;
        }
        x->have_prev = 1;
        x->last_k = k;
        x->last_shot = fr.shot;
        ToonShot shc = TOON_SHOT[fr.shot];
        int placeholder = toon_stage_sanitize(&shc, fr.shot);
        const ToonShot *sh = &shc;
        FilmShot fs;
        if (!film_shot(x->fl, fr.shot, &fs)) { x->done = 1; return; }
        /* THE BACKDROP COMES FROM THE DOCUMENT. FilmSky and sky_apply both existed and no film could reach them: the shot
           record's sky was always zero, so the pass never ran. It is parsed from the film JSON, emitted beside the shot
           table, and set here for every shot of the film.
           Copied UNCONDITIONALLY, which it was not: the copy used to sit inside `#if TOON_SKY_ON`, so a document that
           asked its ambient to follow its sky (FilmSky.amb_from_sky) while leaving the backdrop off got a zeroed record
           and no tint -- the switch would have read 1 and changed nothing. Drawing the backdrop is still gated on
           `fs.sky.on`; carrying the numbers is not. */
#ifdef TOON_HAS_SKYREC
        fs.sky = TOON_SKY;
#endif
        float u = fr.local / (sh->dur > 0 ? sh->dur : 1.0f);
        /* A HEAD THAT TURNS INSTEAD OF A HEAD THAT IS TURNED. yaw was one number per shot, so a man could face the
           road or face his neighbour but never do the thing the film is about. The turn holds for the first third of
           the shot -- he is still -- then goes over 0.30 of it with a smoothstep, which is the snappy middle of the
           10-14 frame move the animation references describe for a head turn, sitting on a 3 s shot. */
        if (shc.ayaw1 != 0.0f && shc.ayaw1 != shc.ayaw) {
            float tt = u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u);
            float p = (tt - 0.34f) / 0.30f;
            p = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
            float sm = p * p * (3.0f - 2.0f * p);
            shc.ayaw = sh->ayaw + (shc.ayaw1 - sh->ayaw) * sm;
        }
        /* MEASURED: the references change 45.5 (mean abs frame difference at 180x320, 2 fps) inside a shot; our films
           measured 1.37 — thirty-three times less. A 4% push-in is not motion, it is a still with a slow zoom. Every
           shot now TRUCKS sideways by 12% of the subject distance and carries a two-frequency handheld sway, so the
           picture is always moving even when the actor is standing. */
        float cam[3] = { sh->cam[0], sh->cam[1], sh->cam[2] };
        float look[3] = { sh->look[0], sh->look[1], sh->look[2] };
        /* THE LENS AT u, guards included, in one place (toon_lens.h): derived framing, the stand clearance, the travel,
           the sway, the gentle push and the 20 m bound. The reframe solver needs the same camera at times the loop is
           not rendering, and two hand-written copies of this arithmetic is two opinions about where the camera is --
           measured: the first version of item 30's fix measured a camera 30 cm further out than the film drew, cleared
           the shot at 1.00 and shipped a frame reading SUBJECT NOT IN FRAME. */
        float motion = toon_motion_dial();
        int ins = TOON_INSERT(sh);   /* negative ask = insert */
        float bd0 = toon_shot_cam(cam, look, 0.5f * (sh->ax + sh->bx), 0.5f * (sh->az + sh->bz), sh->cx, sh->cz,
                                  sh->fov, sh->set, u, t, motion, x->RW, x->RH, ins, 1);
        if (bd0 > 20.0f && getenv("FILM_FRAMING_DEBUG"))
            fprintf(stderr, "toon: eye %.1f m from the look point, clamped to 20\n", (double)bd0);
        /* THE CAMERA TRAVELS WITH THE WALK. Locking the lens was right and it was half a fix: a figure walks 4 m
           across a nailed-down frame, so he enters and leaves it and the shot is really about empty ground. Blocking
           practice is that actor movement and camera movement are designed together (Deakins on 1917) -- so a shot
           with a path now dollies with him by the same vector, which holds the framing and lets the world slide past
           behind. A shot with no path keeps the locked lens. */
        {
            float wdx = sh->bx - sh->ax, wdz = sh->bz - sh->az;
            if (fabsf(wdx) + fabsf(wdz) > 0.15f) {
                cam[0] += wdx * u; cam[2] += wdz * u;
                look[0] += wdx * u; look[2] += wdz * u;
            }
        }
    toon_solve_camera(x, &shc, &fs, fr, u, t, cam, look, placeholder, motion, ins, k);
        /* A FIGURE THAT TRAVELS AND DOES NOT WALK IS SLIDING FURNITURE. The gait existed -- P_WALK swings the legs
           0.55 rad, counter-swings the arms and rolls the spine -- but it was reachable only by authoring pose 4 by
           hand, and no film ever did: every moving shot in every film carried a standing pose along its path, feet
           planted, which is why five films of "walking" had not one step in them. Motion now decides the pose:
           if the shot has a target, he walks. An authored talk still wins, because a line has to land. */
        int pose_a = sh->pose_a;
        if (fabsf(sh->bx - sh->ax) + fabsf(sh->bz - sh->az) > 0.15f && pose_a != P_TALK) pose_a = P_WALK;
        { const char *fp = getenv("WU_FORCE_POSE"); if (fp) pose_a = atoi(fp); }
        {   /* ground speed for the stride: the path length over the shot's duration */
            float dxs = sh->bx - sh->ax, dzs = sh->bz - sh->az;
            float sp = sqrtf(dxs * dxs + dzs * dzs) / (sh->dur > 0.01f ? sh->dur : 0.01f);
            {
                /* per-shot phase seed: consecutive cuts of a walking actor must not land on the same footfall */
                float u = 0.37f * (float)fr.shot;
                u -= (float)(int)u;
                toon_actor_gait_phase(x->A, gait_cycle() * u);
                toon_actor_gait_rate(x->A, sp);   /* clip rate follows the mark, so the planted foot stays planted on screen */
            }
            x->A->grasp = sh->grasp;
            toon_actor_pose(x->A, pose_a, t, x->envA, x->envA1, motion, sp);
            float gd = toon_actor_gait_drop(x->A);
            if (gd > 0.0005f) {
                /* the planted-foot solver lowered the body; the mark has to follow or he sinks into the ground.
                   The sine walk sets gait_drop too now (ANIMATION_OVERHAUL slice 1), so the drop applies
                   whenever a pose produced one, solver or not. */
                x->pa.y -= gd;
                if (getenv("WU_GAITDBG"))
                    fprintf(stderr, "gaitdbg shot %d local %.3f drop %.3f pose %d\n", fr.shot, (double)t,
                            (double)toon_actor_gait_drop(x->A), pose_a);
            }
        }
        x->B->grasp = sh->grasp;
        {   /* B's gait, as A (GAPS D2): seed 0.53 vs A's 0.37, rate 0 (holds his mark), drop lowers pb. Probe mirrors. */
            float ub = 0.53f * (float)fr.shot;
            ub -= (float)(int)ub;
            toon_actor_gait_phase(x->B, gait_cycle() * ub);
            toon_actor_gait_rate(x->B, (sh->bx2 != 0.0f || sh->bz2 != 0.0f) ? sqrtf((sh->bx2 - sh->cx) * (sh->bx2 - sh->cx) + (sh->bz2 - sh->cz) * (sh->bz2 - sh->cz)) / (sh->dur > 0.01f ? sh->dur : 1.0f) : 0.0f);
        }
        int pose_b = sh->pose_b; if ((sh->bx2 != 0.0f || sh->bz2 != 0.0f) && pose_b != P_TALK && pose_b > 0) pose_b = P_WALK;   /* B travels -> B walks, as A */
        { const char *fp = getenv("WU_FORCE_POSE_B"); if (fp) pose_b = atoi(fp); }
        toon_actor_pose(x->B, pose_b, t, x->envB, x->envB1, motion, 0.0f); if (x->preroll) return;
        { float gd = toon_actor_gait_drop(x->B);
          if (gd > 0.0005f) {
              x->pb.y -= gd;
              if (getenv("WU_GAITDBG"))
                  fprintf(stderr, "gaitdbg B shot %d local %.3f drop %.3f pose %d\n", fr.shot, (double)t,
                          (double)gd, pose_b);
          } }
        if (getenv("WU_ACTOR_DEBUG")) {
            const Mesh *mm = cast_mesh(x->A->c);
            float ylo = 1e9f, yhi = -1e9f, xlo = 1e9f, xhi = -1e9f;
            for (int q = 0; q < mm->n; ++q) for (int k = 0; k < 4; ++k) {
                V3 w = m4_point(m4_trs(x->pa, sh->ayaw, 1.0f), (*mesh_at(mm, q)).v[k]);
                if (w.y < ylo) ylo = w.y;
                if (w.y > yhi) yhi = w.y;
                if (w.x < xlo) xlo = w.x;
                if (w.x > xhi) xhi = w.x;
            }
            fprintf(stderr, "actor B at (%.2f,%.2f) pose %d  |  ", (double)x->pb.x, (double)x->pb.z, sh->pose_b);
            fprintf(stderr, "actor at (%.2f,%.2f) scale=%.3f  world x %.2f..%.2f y %.2f..%.2f  cam (%.2f,%.2f,%.2f) fov %.1f\n",
                    (double)x->pa.x, (double)x->pa.z, (double)cast_scale(x->A->c), (double)xlo, (double)xhi,
                    (double)ylo, (double)yhi, (double)x->c.eye.x, (double)x->c.eye.y, (double)x->c.eye.z, (double)sh->fov);
        }
        if (getenv("WU_MOUTH_DEBUG") && (fr.frame % 10) == 0)
            fprintf(stderr, "frame %u shot %d talker %d line %d local %.2f env %.3f envA %.3f\n",
                    (unsigned)fr.frame, fr.shot, sh->talker, sh->line, (double)fr.local, (double)x->env, (double)x->envA);
        /* A TALKING CHARACTER MUST NOT HAVE HIS BACK TO THE LENS -- and the MEASUREMENT must use the yaw that was
           drawn. The turn is a function of the yaw, the eye and the mark (toon_lens.h), so the solver can apply it at
           the times it measures; passing sh->ayaw to the report measured a body facing somewhere the frame does not
           contain (film2 shot 2: mask fit 0.81 for A, 0.65 for B, both discarded). */
        /* YAW IS RELATIVE TO THE LENS, NOT TO THE WORLD. The shot's yaw used to be a world azimuth, and the
           face-the-lens correction then flipped every authored profile back to frontal whenever the camera had
           orbited past it -- fourteen of fifteen shots in THE MARK rendered identical. Measured with
           WU_FORCE_YAW: 0 frontal, 90 profile, 180 the back of the head, so the x->rig turns; only the frame of
           reference was wrong. Now yaw 0 means "facing the camera" and 90 means "profile", whatever the angle. */
        /* THE BODY HAS A WORLD ORIENTATION. It used to be derived from the lens -- lens_yaw + the authored offset,
           corrected so it could never face away -- which means the actor had no orientation of his own: as the
           camera orbited, he turned with it, and the only thing that appeared to move in the frame was the set
           swinging around him. That is the wrong way round. A character stands at a place, facing a direction in
           the world; the camera goes and finds him. A shot with his back to the lens is now a shot with his back to
           the lens, because that is a blocking choice and the renderer must not overrule it.
           WU_LENS_YAW=1 restores the old relative behaviour for comparison. */
        float lens_yaw = atan2f(x->c.eye.x - x->pa.x, x->c.eye.z - x->pa.z);
        x->ayaw = sh->ayaw;
        if (getenv("WU_YAWCMP")) fprintf(stderr, "yawcmp draw %.1f deg cam-bearing %.1f deg diff %.1f\n",
            (double)(x->ayaw * STAGE_RAD2DEG),
            (double)(atan2f(x->c.eye.x - x->pa.x, x->c.eye.z - x->pa.z) * STAGE_RAD2DEG),
            (double)((atan2f(x->c.eye.x - x->pa.x, x->c.eye.z - x->pa.z) - x->ayaw) * STAGE_RAD2DEG));
        { const char *rel = getenv("WU_LENS_YAW"); if (rel && rel[0] == '1') x->ayaw = toon_yaw_to_lens(lens_yaw + sh->ayaw, x->c.eye.x, x->c.eye.z, x->pa.x, x->pa.z); }
        { const char *fy = getenv("WU_FORCE_YAW"); if (fy) x->ayaw = (float)atof(fy) * 3.14159265f / 180.0f; }
        if (getenv("WU_FACE_DEBUG") && x->ayaw != sh->ayaw)
            fprintf(stderr, "shot %d: actor turned %.0f deg to face the lens\n", (int)fr.shot,
                    (double)((x->ayaw - sh->ayaw) * STAGE_RAD2DEG));
        /* the second actor's facing: the lead's rule, applied to him too */
        float lens_yaw_b = atan2f(x->c.eye.x - x->pb.x, x->c.eye.z - x->pb.z);
        x->byaw = sh->byaw;   /* world orientation, same rule as the lead */
        {
            /* THE PARTNER MOVES IN THE SAME TAKE. Only the lead had an interpolated end orientation, so in every two-hander
               one figure turned and the other stood as a statue beside him - worst in the beat where the partner is the one
               who "watched the road and said nothing". Same clock as the bus approach: the partner eases ~7 degrees toward
               the road across the shot, so both men are alive in the same frame. */
            float pu = sh->dur > 0.01f ? fr.local / sh->dur : 0.0f;
            if (pu < 0.0f) pu = 0.0f;
            if (pu > 1.0f) pu = 1.0f;
            float pe = pu * pu * (3.0f - 2.0f * pu);
            if (sh->byaw1 != 0.0f && sh->byaw1 != sh->byaw) {
                /* B TURNS IN THE SHOT, on the lead's clock (hold a third, smoothstep over 0.30): the head
                   solve places the eye from the STATIC byaw, so the face rotates away inside a locked frame
                   instead of the camera orbiting with him and cancelling the turn. */
                float p = (pu - 0.34f) / 0.30f;
                p = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
                float sm = p * p * (3.0f - 2.0f * p);
                x->byaw = sh->byaw + (sh->byaw1 - sh->byaw) * sm;
            } else if (sh->bx2 != 0.0f || sh->bz2 != 0.0f) x->byaw = atan2f(sh->bx2 - sh->cx, sh->bz2 - sh->cz);   /* walks facing his path */
            else if (sh->bus_mode > 0) x->byaw += 0.12f * pe;
        }
        if (getenv("WU_YAWDBG2"))
            fprintf(stderr, "yawdbg2 shot %d: ayaw %.1f deg  byaw %.1f deg  B at (%.2f,%.2f) pose_b %d\n",
                    (int)fr.shot, (double)(sh->ayaw * STAGE_RAD2DEG), (double)(x->byaw * STAGE_RAD2DEG),
                    (double)x->pb.x, (double)x->pb.z, (int)sh->pose_b);
        { const char *rel = getenv("WU_LENS_YAW"); if (rel && rel[0] == '1') x->byaw = toon_yaw_to_lens(lens_yaw_b + sh->byaw, x->c.eye.x, x->c.eye.z, x->pb.x, x->pb.z); }
        toon_look_pair(x->A, x->pa, x->ayaw, x->B, x->pb, x->byaw);
        /* the ground meets the figure: pool drawn after the set, before the body, or it paints over his shoes */
        shadow_contact_at(x->f, &x->c, x->pa.x, x->pa.y + 0.02f, x->pa.z, 1.0f, 0.45f);
        /* B's pool too (GAPS D2): guarded on pose_b > 0, the two-shot test the solver uses -- in a one-shot pb is
           a placeholder mark and a blob there would paint a shadow for a body the frame does not contain. */
        if (sh->pose_b > 0) shadow_contact_at(x->f, &x->c, x->pb.x, x->pb.y + 0.02f, x->pb.z, 1.0f, 0.45f);
        /* WU_HIDE_ACTOR exists because there was no way to isolate the figure: with the set hidden a still shot
           still moved, and nothing could say whether that was the camera or the actor. A renderer without an
           isolate switch makes every motion question a guess. */
        /* IS THE JAW STARVED OR JUST QUIET? A still mouth on a spoken line is two different faults: an envelope that never
           varies, or one that varies and never reaches the draw. WU_ENV_DEBUG prints what is actually passed. */
        if (getenv("WU_ENV_DEBUG") && ((int)k % 3) == 0)
            fprintf(stderr, "env frame %d shot %d A %.3f B %.3f A1 %.3f anticA %.3f anticB %.3f\n", (int)k, fr.shot, (double)x->envA, (double)x->envB, (double)x->envA1, (double)x->A->anticip, (double)x->B->anticip);
        if (getenv("WU_CAM2")) fprintf(stderr, "camdraw eye (%.2f,%.2f,%.2f) fov %.1f pa (%.2f,%.2f)\n",
                                       (double)x->c.eye.x,(double)x->c.eye.y,(double)x->c.eye.z,(double)sh->fov,(double)x->pa.x,(double)x->pa.z);
        toon_stage_props_pre(x, sh, t);
        {   /* VISEME: talking actor's mouth shape from the word track (film_viseme_at); other neutral. */
            float vj, vr, vw;
            film_viseme_at(t, &vj, &vr, &vw); vj = jaw_smooth_at(t);   /* jaw pops at phoneme rate unfiltered */
            { const char *vf = getenv("WU_VISEME_FORCE"); if (vf) vj = (float)atof(vf); }
            Actor *talk = x->envA >= x->envB ? x->A : x->B;
            Actor *other = talk == x->A ? x->B : x->A;
            talk->mouth_jaw = vj; talk->mouth_round = vr; talk->mouth_wide = vw;
            if (getenv("WU_VISEMEDBG")) fprintf(stderr, "viseme t %.2f jaw %.2f round %.2f wide %.2f envtalk %.3f\n", (double)t, (double)vj, (double)vr, (double)vw, (double)(talk == x->A ? x->envA : x->envB));
            other->mouth_jaw = 1.0f; other->mouth_round = 0.0f; other->mouth_wide = 0.0f;
        }
        if (!getenv("WU_HIDE_ACTOR")) toon_actor_draw(x->A, x->f, &x->c, x->pa, x->ayaw, x->envA);
        toon_actor_outline(x->f, &x->c, x->A, x->pa, x->ayaw, x->INK_W);
        if (!getenv("WU_HIDE_ACTOR") && (sh->pose_b > 0 || (fabsf(sh->cx) < 30.0f && fabsf(sh->cz) < 30.0f))) toon_actor_draw_s(x->B, x->f, &x->c, x->pb, x->byaw, x->envB, toon_actor_shrink_scale(t));   /* nobody declared = no pose AND the 40,40 placeholder mark: drawing him anyway put a clamped ghost at the frame edge. An authored mark with pose 0 is a standing second person (film2's B-subject shots) and stays. */
        if (sh->pose_b > 0 || (fabsf(sh->cx) < 30.0f && fabsf(sh->cz) < 30.0f)) toon_actor_outline(x->f, &x->c, x->B, x->pb, x->byaw, x->INK_W);
        toon_stage_props_post(x, sh, t);
        /* SUBJECT VISIBILITY, FROM THE FRAME AS DRAWN. It used to run between the two draws and with the mask at
           yaw 0: B's body was not in the depth buffer when B was measured, so every B reading was 1.00 visible with
           0 hidden, and on a turned character A was measured from a pose nothing rendered (shot 14: 0.67 reported,
           1.00 for the body the lens drew). toon_vis.c owns the rule and the reasoning; this loop only says when. */
        /* THE GLOBAL FRAME, not the shot-local one. fr.frame restarts at 0 in every shot, so a report reading
           "vis frame 0 shot 2" named fifteen different frames of the film -- and a gate that samples a plan by frame
           number cannot tell a reader which frame failed. */
        ToonVisId vid = { (unsigned)k, fr.shot };
        if (getenv("WU_VIS"))
            toon_vis_report(x->f, &x->c, x->RW, x->RH, vid, x->A, x->pa, x->ayaw, x->B, x->pb, x->byaw);
        double pt2 = x->prof ? wu_now() : 0.0;
        double psh0 = x->prof ? wu_now() : 0.0; shade_pass(x->f, &x->c);
        double psh1 = x->prof ? wu_now() : 0.0; film_exr_stage_export(x->f, k, x->RW, x->RH);
        double psh2 = x->prof ? wu_now() : 0.0;
        { const char *e = getenv("WU_ALBDBG");
          if (e) { int px = 0, py = 0;
              if (sscanf(e, "%d,%d", &px, &py) == 2 && px >= 0 && py >= 0 && px < x->f->w && py < x->f->h) {
                  const size_t i = (size_t)py * (size_t)x->f->w + (size_t)px;
                  fprintf(stderr, "albdbg: (%d,%d) alb %d,%d,%d gnrm %.2f,%.2f,%.2f z %.2f rgb %d,%d,%d\n", px, py, x->f->alb[i*3], x->f->alb[i*3+1], x->f->alb[i*3+2], (double)wu_f16_decode(x->f->gnrm[i*3]), (double)wu_f16_decode(x->f->gnrm[i*3+1]), (double)wu_f16_decode(x->f->gnrm[i*3+2]), (double)x->f->zb[i],
                          x->f->rgb[i*3], x->f->rgb[i*3+1], x->f->rgb[i*3+2]);
              }
          } }
        toon_ink_interior(x->f, (unsigned)fr.frame, (unsigned)fr.shot);
        if (x->prof) fprintf(stderr, "PROF shade_pass %6.1f  exr %6.1f  ink %6.1f ms\n", 1000*(psh1-psh0), 1000*(psh2-psh1), 1000*(wu_now()-psh2));
        double pt3 = x->prof ? wu_now() : 0.0;
        /* captions are NOT drawn here: they are drawn after the tonemap, or ACES eats the white and the
           type comes out grey. Dust and AA still belong before it. */
        FilmFinishReq fq;
        memset(&fq, 0, sizeof fq);
        fq.fl = NULL; fq.t = t; fq.cam = &x->c; fq.fps = FPS;
        film_finish_frame(x->f, &fq);
        { const char *e = getenv("WU_ALBDBG");
          if (e) {
              int px = 0, py = 0;
              if (sscanf(e, "%d,%d", &px, &py) == 2 && px >= 0 && py >= 0 && px < x->f->w && py < x->f->h) {
                  const size_t i = (size_t)py * (size_t)x->f->w + (size_t)px;
                  fprintf(stderr, "albdbg: after finish (%d,%d) rgb %d,%d,%d\n", px, py,
                          x->f->rgb[i*3], x->f->rgb[i*3+1], x->f->rgb[i*3+2]);
              }
          } }
        double pt4 = x->prof ? wu_now() : 0.0;
        /* planar reflection on shaded bytes (env-gated inside; no-op when unset) */
        film_planar_cast(x->f, &x->c, x->A && x->A->c ? cast_mesh(x->A->c) : NULL, m4_trs(x->pa, sh->ayaw, 1.0f));
        if (sh->pose_b > 0) film_planar_cast(x->f, &x->c, x->B && x->B->c ? cast_mesh(x->B->c) : NULL, m4_trs(x->pb, sh->byaw, 1.0f));
        /* post last: exposure is the calibrated film value, then the fades on top of display bytes */
        /* A SHOT'S EXPOSURE COMES FROM THE DOCUMENT, VIA TOON_EXPO (the per-shot table, like rain/score/chalk). */
        float shot_expo = sh->expo;
#ifdef TOON_HAS_EXPO
        if (fr.shot >= 0 && fr.shot < TOON_SHOT_N) shot_expo = TOON_EXPO[fr.shot];
#endif
        film_post_frame(x->f, x->lin, x->RW, x->RH, sh->set, sh->night, shot_expo, (unsigned)(fr.shot * 31 + fr.frame));
        /* the accent sits AFTER the grade (so it mutes the graded colour, not the linear albedo) and BEFORE the rain
           (so the rain is never muted into the ground it is falling on) */
#ifdef TOON_ACCENT_DEG
        if (TOON_ACCENT_DEG >= 0.0f) film_post_accent(x->f, TOON_ACCENT_DEG, TOON_ACCENT_KEEP, TOON_ACCENT_WORLD);
#endif
        { const char *e = getenv("WU_ALBDBG");
          if (e) {
              int px = 0, py = 0;
              if (sscanf(e, "%d,%d", &px, &py) == 2 && px >= 0 && py >= 0 && px < x->f->w && py < x->f->h) {
                  const size_t i = (size_t)py * (size_t)x->f->w + (size_t)px;
                  fprintf(stderr, "albdbg: after post (%d,%d) rgb %d,%d,%d\n", px, py,
                          x->f->rgb[i*3], x->f->rgb[i*3+1], x->f->rgb[i*3+2]);
              }
          } }
        /* COMPOSITION, measured AFTER the frame is shaded and graded. Six earlier attempts read rgb before shade_pass
           ran, which is why the actor's mean luma came back as exactly 37.0 on every frame of every film -- a constant,
           not a scene. It reads the graded buffer here, before titles and fades, so a caption is not counted as scenery. */
        if (getenv("WU_VIS"))
            toon_clutter_report(x->f, &x->c, x->RW, x->RH, vid, x->A, x->pa, x->ayaw, x->B, x->pb, x->byaw);
        if (x->prof) {
            double pt5 = wu_now();
            fprintf(stderr, "PROF set %6.1f  actor %6.1f  shade %6.1f  finish %6.1f  post %6.1f  ms\n",
                    1000*(x->pt1-x->pt0), 1000*(pt2-x->pt1), 1000*(pt3-pt2), 1000*(pt4-pt3), 1000*(pt5-pt4));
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
#if TOON_SKY_ON
        /* THE SKY PASS HAD NO CALLER IN THIS PIPELINE. sky_apply is wired in film_draw, which the TOON films do not use, so
           every frame of every TOON film rendered against the set's flat clear colour even once the document could carry a
           backdrop. Called after the set is drawn and before the overlays: it only fills pixels the depth buffer leaves
           empty, so a building or a train still occludes it. Measured on a frame before this call: rows 5/60/140/220 all
           came back at 50.8-50.9 mean with 4.2 std -- a flat band with no gradient at all. */
        if (fs.sky.on > 0) {
            Sky sk;
            SkyStats sst;
            if (sky_from_film(&fs.sky, &sk)) sky_apply(x->f, &x->c, &sk, &sst);
        }
#endif
        /* THE LENS HAD NO APERTURE IN THIS PIPELINE. wu_dof has been in src/ the whole time and film_cut wires it, but no
           TOON film ever reached a focus record, so every frame rendered sharp from the sole to the far street -- which is
           the single biggest difference between these frames and the reference shorts, where the background is a bokeh wall
           and the figure is the only thing in focus (reference 6, 60 s, 44 cuts, every one of them a tight figure against
           a blurred street). The focal plane is the distance to the cast's mark, which is what a real focus puller would
           do on a shot like this; the band is 55% of that distance, and three levels reach a 6 px radius. */
        if (!getenv("WU_NO_DOF")) {
            float fz = cam_view(&x->c, v3(x->pa.x, 1.30f, x->pa.z)).z;
            if (fz > 0.6f) {
                DofParams dp;
                dp.focus_z = fz;
                /* THE BAND EDGE IS THE LINE ACROSS THE KERB. A band of 0.55x focus switches the blur on over a short
                   stretch of depth, so the ground goes from sharp to fully smeared between one paving slab and the next
                   and the transition reads as a line drawn on the set. A band as deep as the focus distance itself gives
                   the ramp the whole mid-ground to happen in, which is what a real lens does.
                   AND THE RADIUS IS A FRACTION OF THE FRAME, not six pixels: 6 px is a strong blur at 720 wide, a
                   suggestion at 2160, and nothing at all at 3840 - the same fault as a hardcoded caption size. It is
                   now the same ANGLE of blur at every resolution. */
                /* THE REFERENCE HAS NO BLUR AT ALL, AND THAT IS THE WHOLE TRICK. Twelve frames of the viral Roblox piece at
                   one every three seconds show sharp, dense sets two or three metres behind the character in every single
                   shot - houses, fence, shop, lamp, all legible - and not one frame with a soft background. The legibility
                   at phone size comes FROM the background being readable, and a 6 px blur destroys exactly the detail that
                   was doing the work. This band is 2.4x the focus distance now, so the whole mid-ground is in focus, and the
                   radius below is a lens softness of about a pixel and a half rather than a smear. */
                dp.band = 2.40f * fz;
                dp.max_radius = 0.0018f * (float)x->f->w;
                dp.levels = 3;
                DofStats dst; memset(&dst, 0, sizeof dst);
                dof_pass_stats(x->f, dp, &dst);
                if (x->prof) fprintf(stderr, "  dof focus %.2f band %.2f touched %ld mean_coc %.2f peak %.2f\n",
                                  dp.focus_z, dp.band, dst.px, dst.coc_mean, dst.coc_max);
            }
        }
        double ptv = x->prof ? wu_now() : 0.0;   /* overlay: planar shadows, titles, captions, fade */
        /* SHADOW LENGTH IS A LIGHT ANGLE, NOT AN ALPHA. The x->rig's sun is shallow, so a projected silhouette ran twice the
           height of the man who cast it and read as a slab lying on the pavement. Flattening the horizontal component of
           the projection direction by half shortens the throw without touching where the shadow starts, which is the
           feet. The contact pools under the shoes are unaffected: they are drawn separately. */
        V3 ld_shadow = v3(ld.x * 0.45f, ld.y, ld.z * 0.45f);
        /* The shadow plane sat 3.6 cm above the road. That lift was there to stop the projected silhouette fighting the
           pavement, but a shoe is thinner than a shoe-and-a-bit, so the figure stood on a shadow it was not touching:
           a gap you read instantly as floating even when nothing else is wrong. 4 mm is above the road, below the
           sole, and the renderer tests depth per pixel, so there is nothing to fight. */
        /* Only an actor the lens can see gets a shadow. A close-up on one of them still had the other's
           silhouette lying across the bottom of the frame, which reads as a hole in the floor. */
        {
            float sx, sy, sz;
            V3 va_ = cam_view(&x->c, v3(x->pa.x, 0.9f, x->pa.z));
            cam_project(&x->c, va_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -STAGE_PROJ_MARGIN && sx < (float)x->RW + STAGE_PROJ_MARGIN && sy > -STAGE_PROJ_MARGIN && sy < (float)x->RH + STAGE_PROJ_MARGIN)
                if ((g_planar_shadow || getenv("WU_PLANAR")) && !getenv("WU_NO_PLANAR")) shadow_planar(x->f, &x->c, cast_mesh(x->A->c), m4_trs(x->pa, sh->ayaw, 1.0f), ld_shadow, x->pa.y + 0.002f, 0.22f);
            /* ONE ACTOR, ONE SHADOW. On a single-cast shot pb sits on pa, and both planar shadows were drawn on top of
               each other -- two 38% darkenings composited to 62%, which is why the contact shadow read as a hole in the
               platform rather than a shadow on it. The second cast is skipped unless it is genuinely somewhere else. */
            V3 vb_ = cam_view(&x->c, v3(x->pb.x, 0.9f, x->pb.z));
            cam_project(&x->c, vb_, &sx, &sy, &sz);
            if (sz > 0.0f && sx > -STAGE_PROJ_MARGIN && sx < (float)x->RW + STAGE_PROJ_MARGIN && sy > -STAGE_PROJ_MARGIN && sy < (float)x->RH + STAGE_PROJ_MARGIN
                && (fabsf(x->pb.x - x->pa.x) > 0.05f || fabsf(x->pb.z - x->pa.z) > 0.05f))
                if ((g_planar_shadow || getenv("WU_PLANAR")) && !getenv("WU_NO_PLANAR")) shadow_planar(x->f, &x->c, cast_mesh(x->B->c), m4_trs(x->pb, sh->byaw, 1.0f), ld_shadow, x->pb.y + 0.002f, 0.22f);
        }
        if (sh->fx == 1 && (k % 3) == 0) toon_hud_glitch(x->f, (unsigned)(k / 3));
#ifdef TOON_HAS_SCORE
        /* THE RUNNING COUNTER. Reference 8 keeps a score badge at the top of frame for the whole clip; the number is a
           shot property, so it is a parallel table like weather rather than a column in the shot row. */
        if (fr.shot < (int)(sizeof TOON_SCORE / sizeof TOON_SCORE[0])) {
            int sc = TOON_SCORE[fr.shot];
            if (sc) toon_hud_score(x->f, "IQ", sc);
        }
#endif
        {   /* COUNTDOWN/FINISH HUD (GAPS B): shot-record driven, film-time elapsed */
            float hud_on = sh->hud_on, hud_t0 = sh->hud_t0, hud_span = sh->hud_span;
            if (getenv("WU_HUD_TEST")) { hud_on = 1.0f; hud_t0 = 0.0f; hud_span = 12.0f; }
            if (hud_on > 0.5f) toon_hud_bar(x->f, t, hud_t0, hud_span);
        }
        /* TITLES. Moved to toon_titles.c (item 25): the caption line, the nametag plates and the diagnostic
           panel. The references carry no plates and no panel, but the positioning lived in this loop; the device
           now takes the head anchors and the strings and owns the switches. */
        {
            ToonTitles tq;
            float cap_a = 0.0f;
            memset(&tq, 0, sizeof tq);
            tq.cam = &x->c; tq.a = x->pa; tq.b = x->pb;
            tq.c = v3(sh->tagc[0], sh->tagc[1], sh->tagc[2]);
            tq.tag_a = sh->tag_a; tq.tag_b = sh->tag_b; tq.tag_c = sh->tag_c;
            tq.panel = sh->panel;
            {
                /* WHEN THERE IS A WORD TRACK, NOTHING ELSE GETS TO PUT TEXT ON SCREEN. The fallback printed the whole
                   line whenever no word was current -- so the 1.8 s of silence after a line carried the entire sentence
                   as a caption while nobody was speaking. With a word track the gaps are meant to be empty. */
                /* THE CUE LIST WAS DEAD CODE IN EVERY FILM. A word track is generated for all six films, and the
                   #ifdef below set the caption from the word track ALONE -- so every film_caption() ever added, including
                   the whole-sentence track and the 0.20 s onset lag measured off reference 12, was never drawn. The word
                   track is the right caption for a film with narration, so it stays the default, but the cue list is now
                   reachable on purpose: WU_LABELS=1 prefers it, which is what the one-word-per-shot track needs. */
                const char *wnow = x->card_mode ? film_card_at(t) : film_word_at(t);
                const char *lab = g_labels ? film_caption_at(x->fl, t, &cap_a) : NULL;
                (void)lab;      /* used only in the word-track branch below; a film with no word track compiles it out */
#ifdef TOON_WORD_N
                tq.cap = lab ? lab : wnow;
#else
                tq.cap = wnow ? wnow : film_caption_at(x->fl, t, &cap_a);
#endif
                /* WU_NO_CAP=1: the caption is the only thing that changes between two renders, so its bounding box
                   can be measured instead of guessed at. Colour sampling caught the amber signal lens and his white
                   gloves and reported a 92 px "caption" that was not the caption. */
                if (getenv("WU_NO_CAP")) tq.cap = NULL;
                if (getenv("WU_CAP_DEBUG") && k == x->k0)
                    fprintf(stderr, "capdbg word_n %d t %.2f wnow '%s' cap '%s'\n",
                            (int)(0
#ifdef TOON_WORD_N
                            +1
#endif
                            ), (double)t, wnow ? wnow : "(null)", tq.cap ? tq.cap : "(null)");
            }
            tq.cap_a = cap_a;
            tq.card_mode = x->card_mode;
            tq.head_shot = sh->head_frame;
            tq.loc = sh->loc; tq.loc_t0 = sh->loc_t0; tq.loc_dur = sh->loc_dur; tq.local = fr.local;
            tq.bump = sh->bump; tq.bump_t0 = sh->bump_t0; tq.bump_dur = sh->bump_dur;
            {
                /* the figure's head and feet, in frame heights, so the caption can step out of the way */
                float sx, sy, sz;
                V3 hv = cam_view(&x->c, v3(x->pa.x, x->pa.y + 1.92f, x->pa.z));
                if (hv.z > 0.05f) {
                    cam_project(&x->c, hv, &sx, &sy, &sz);
                    tq.subj_top = sy / (float)x->f->h;
                    V3 fv = cam_view(&x->c, v3(x->pa.x, x->pa.y, x->pa.z));
                    if (fv.z > 0.05f) {
                        cam_project(&x->c, fv, &sx, &sy, &sz);
                        tq.subj_bot = sy / (float)x->f->h;
                        tq.has_subj = (tq.subj_bot > tq.subj_top);
                    }
                }
            }
            toon_titles_draw(x->f, &tq);
        }
        /* NO FADE IN: the first frame must be the picture, not black -- a muted autoplay feed shows that frame first. */
        float fade_in = 0.0f, fade_out = 0.5f, fk = 1.0f;
        {
            /* WEATHER. WU_RAIN=1 turns the screen-space rain pass on for the whole film; the plan
               field that scopes it per shot is not wired yet, and this is the switch the frames were
               checked against. */
            static int rain_env = -1;
            if (rain_env < 0) { const char *e = getenv("WU_RAIN"); rain_env = (e && e[0] == '1') ? 1 : 0; }
#ifdef TOON_HAS_RAIN
            int rain_shot = (fr.shot < (int)(sizeof TOON_RAIN / sizeof TOON_RAIN[0])) ? TOON_RAIN[fr.shot] : 0;
#else
            int rain_shot = 0;
#endif
            if (getenv("WU_WET_DEBUG") && k == x->k0) fprintf(stderr, "wet-debug shot %d rain %d env %d\n", fr.shot, rain_shot, rain_env);
            if (rain_shot > 0 || rain_env) film_post_rain(x->f, t, 0.55f);
        }
        if (fade_in > 0.0f && t < fade_in) fk = t / fade_in;
        if (x->total - t < fade_out) fk = (x->total - t) / fade_out;
        film_post_fade(x->f, fk);
        {   /* FLASH TRANSITION (blocking study): a white/black punctuation frame(s) at the shot
               head — the montage reset device. +flash = white, -flash = black, |flash| seconds. */
            float fl = sh->flash;
            if (getenv("WU_FLASH_TEST")) fl = 0.04f;
            if (fabsf(fl) > 0.001f && fr.local < fabsf(fl)) {
                uint8_t v = fl > 0.0f ? 255 : 0;
                size_t nb = (size_t)x->f->w * (size_t)x->f->h * STAGE_CH;
                for (size_t i = 0; i < nb; ++i) x->f->rgb[i] = v;
            }
        }
        if (x->prof) fprintf(stderr, "PROF overlay %6.1f ms\n", 1000*(wu_now()-ptv));
        double pts = x->prof ? wu_now() : 0.0;
        const Frame *wfr = x->f;
        if (x->SS > 1) {
            /* BOX FILTER, one pass. Four samples per output pixel at SS=2 means each output channel is the mean of a
               2x2 block in the framebuffer; there is no kernel and no ringing. */
            for (int y = 0; y < x->H; ++y)
                for (int px = 0; px < x->W; ++px) {
                    int acc[3] = { 0, 0, 0 };
                    for (int sy = 0; sy < x->SS; ++sy)
                        for (int sx2 = 0; sx2 < x->SS; ++sx2) {
                            const uint8_t *q = x->f->rgb + ((size_t)(y * x->SS + sy) * x->RW + (px * x->SS + sx2)) * STAGE_CH;
                            acc[0] += q[0]; acc[1] += q[1]; acc[2] += q[2];
                        }
                    uint8_t *o = x->fo->rgb + ((size_t)y * x->W + px) * STAGE_CH;
                    o[0] = (uint8_t)(acc[0] / (x->SS * x->SS)); o[1] = (uint8_t)(acc[1] / (x->SS * x->SS)); o[2] = (uint8_t)(acc[2] / (x->SS * x->SS));
                }
            wfr = x->fo;
        }
        if (x->prof) fprintf(stderr, "PROF ssaa %6.1f ms\n", 1000*(wu_now()-pts));
        /* THE WRITE WAS THE LARGEST PHASE AND IT WAS NOT IN THE PROFILE. set/actor/shade/finish/post summed to ~136 ms of a
           370 ms frame: the other 230 ms were the y4m encode, the audio mix and the per-frame script, none of them timed. */
        double pt5b = x->prof ? wu_now() : 0.0;
        if (!x->nowrite && !y4m_frame(x->yw, wfr)) { printf("toon: frame %d failed\n", k); x->done = 1; return; }
        if (x->prof) fprintf(stderr, "PROF write %6.1f ms\n", 1000*(wu_now()-pt5b));
        (*x->drawn)++;
        if ((k % 60) == 0) printf("toon: frame %d/%d\n", k, x->frames);
}