/* toon_props.c -- the staged props. Moved verbatim from toon_stage.c (dog + monitor blocks,
   same floats) when the keyboard joined them and the stage file crossed the size gate; the
   keyboard staging is new: kb_on/kb_x/kb_z/kb_yaw/kb_tilt/kb_press shot fields, or WU_KB_TEST=1
   puts the board under the lead (his ground rises by KB_TOP_Y so he stands on the keys, and the
   spacebar dip beats with the clock). */

#include "toon_props.h"
#include "toon_grasp.h"     /* grasp_add, GraspCollider */
#include "film_light.h"     /* film_underwater */
#include "../src/wu_mesh.h" /* mk_sphere (bubbles) */
#include "../src/wu_render.h" /* draw_mesh_deferred (bubbles) */

#include <math.h>
#include <stdlib.h>
#include <string.h>

void toon_stage_props_pre(ToonStageCtx *x, const ToonShot *sh, float t)
{
    (void)t;
    /* THE DOG (film_dog): staged from the shot record, or by WU_DOG_TEST=<pose> beside the lead for
       staging tests. Carry puts the dog at the lead's chest, spine level, and registers its torso as a
       grasp collider BEFORE the actors draw, so the carrier's fingers feel the dog (pose grasp intent
       or contact) instead of closing through it. */
    int dog_pose = sh->dog_pose;
    V3 dog_pos = v3(sh->dog_x, 0.0f, sh->dog_z);
    float dog_yaw = sh->dog_yaw;
    {
        const char *dt = getenv("WU_DOG_TEST");
        float fx = sinf(x->ayaw), fz = cosf(x->ayaw);
        if (dt && dog_pose == 0) {
            dog_pose = atoi(dt);
            dog_pos = dog_pose == 3 ? v3(x->pa.x + fx * 0.52f, x->pa.y + 0.62f, x->pa.z + fz * 0.52f)
                                    : v3(x->pa.x + fx * 0.55f, x->pa.y, x->pa.z + fz * 0.55f);
            dog_yaw = x->ayaw;
        } else if (dog_pose == 3) {
            dog_pos = v3(x->pa.x + fx * 0.52f, x->pa.y + 0.62f, x->pa.z + fz * 0.52f);
            dog_yaw = x->ayaw + sh->dog_yaw;
        }
    }
    if (dog_pose == 3)
        grasp_add(&(GraspCollider){ GRASP_SPHERE, v3(dog_pos.x, dog_pos.y + 0.40f, dog_pos.z),
                                   { 0, 0, 0 }, 0.17f, 0, 0 });
    if (dog_pose > 0 && !x->dog) {
        uint8_t coat[3] = { 228, 216, 190 };
        x->dog = dog_new(coat);
    }
    x->prop_dog_pose = dog_pose;
    x->prop_dog_pos = dog_pos;
    x->prop_dog_yaw = dog_yaw;
    /* THE KEYBOARD (film_keyboard): the lead's mark is ON the board, so his ground rises by the
       keycap top before he draws. WU_KB_TEST puts the board under him with a beating spacebar. */
    x->prop_kb_on = sh->kb_on;
    x->prop_kb_pos = v3(sh->kb_x, sh->kb_y, sh->kb_z);
    x->prop_kb_yaw = sh->kb_yaw;
    x->prop_kb_tilt = sh->kb_tilt;
    x->prop_kb_press = sh->kb_press;
    {
        const char *kt = getenv("WU_KB_TEST");
        if (kt && !x->prop_kb_on) {
            x->prop_kb_on = 1;
            x->prop_kb_pos = v3(x->pa.x, x->pa.y, x->pa.z);   /* on the actor's ground, whatever lane it is */
            x->prop_kb_yaw = x->ayaw;
            x->prop_kb_tilt = 0.0f;
            x->prop_kb_press = 0.5f + 0.5f * sinf(t * 3.1f);
        }
    }
    if (x->prop_kb_on) x->pa.y += KB_TOP_Y;
    /* UNDERWATER (film_underwater): the shot's uw amount, or WU_UW_TEST. Applied here, after the
       look preset set the air fog, before shade_pass reads it back. Bubbles draw in post. */
    {
        float uw = sh->uw;
        const char *ue = getenv("WU_UW_TEST");
        if (ue) uw = (float)atof(ue);
        x->prop_uw = uw;
        if (uw > 0.01f) film_underwater(x->f, uw);
    }
}

void toon_stage_props_post(ToonStageCtx *x, const ToonShot *sh, float t)
{
    if (x->prop_dog_pose > 0 && x->dog) {
        DogPose dp;
        memset(&dp, 0, sizeof dp);
        dp.speed = x->prop_dog_pose == 2 ? 1.0f : 0.0f;
        dp.phase = t * 3.2f + sh->dog_phase;
        dp.carry = x->prop_dog_pose == 3 ? 1.0f : 0.0f;
        dp.lying = x->prop_dog_pose == 4 ? 1.0f : 0.0f;
        dp.wag = sh->dog_wag;
        dp.head_pitch = sh->dog_pitch;
        dp.breathe = x->prop_dog_pose == 4 ? 0.5f : 1.0f;
        dog_draw(x->f, &x->c, x->dog, x->prop_dog_pos, x->prop_dog_yaw * 57.29578f, &dp);
    }
    /* THE SCREEN IN THE SET (film_monitor): from the shot record, or WU_MON_TEST=<state>. */
    {
        int mon_on = sh->mon_on, mon_state = sh->mon_state;
        V3 mon_pos = v3(sh->mon_x, 0.0f, sh->mon_z);
        float mon_yaw = sh->mon_yaw, mon_tilt = sh->mon_tilt, mon_scale = sh->mon_scale;
        const char *mt = getenv("WU_MON_TEST");
        if (mt && !mon_on) { float fx = sinf(x->ayaw), fz = cosf(x->ayaw); mon_on = 1; mon_state = atoi(mt); mon_pos = v3(x->pa.x + fx * 1.35f, 0.0f, x->pa.z + fz * 1.35f); mon_yaw = x->ayaw; mon_tilt = 0.12f; mon_scale = 1.15f; }
        if (mon_on && !x->mon) x->mon = monitor_new();
        if (mon_on && x->mon)
            monitor_draw(x->f, &x->c, x->mon, mon_pos, mon_yaw * 57.29578f,
                         mon_tilt * 57.29578f, mon_state, mon_scale);
    }
    if (x->prop_kb_on) {
        if (!x->kb) x->kb = keyboard_new();
        if (x->kb)
            keyboard_draw(x->f, &x->c, x->kb, x->prop_kb_pos, x->prop_kb_yaw * 57.29578f,
                          x->prop_kb_tilt * 57.29578f, x->prop_kb_press);
    }
    /* BUBBLES: a deterministic stream off the lead's head/mouth, rising and wobbling, growing as
       they climb (pressure). Pure function of the film clock, like everything else here. */
    if (x->prop_uw > 0.05f && x->A) {
        static Mesh bub;
        static int bub_init = 0;
        if (!bub_init) { mesh_init(&bub); mk_sphere(&bub, v3(0, 0, 0), 1.0f, 8, 6, 195, 228, 238); bub_init = 1; }
        float sA = x->A->s;
        V3 head = v3(x->pa.x + sinf(x->ayaw) * 0.20f * sA, x->pa.y + 1.52f * sA,
                     x->pa.z + cosf(x->ayaw) * 0.20f * sA);
        for (int i = 0; i < 20; ++i) {
            float cyc = t * 0.16f + (float)i * 0.0714f;
            cyc -= floorf(cyc);
            V3 bp = v3(head.x + sinf(t * 2.3f + (float)i * 1.7f) * 0.05f * (1.0f + cyc),
                       head.y + cyc * 2.0f,
                       head.z + cosf(t * 1.9f + (float)i * 2.3f) * 0.05f * (1.0f + cyc));
            float r = (0.016f + cyc * 0.055f) * (0.4f + 0.6f * x->prop_uw);
            draw_mesh_deferred(x->f, &x->c, &bub, m4_trs(bp, 0.0f, r), 0);
        }
    }
    /* PUFFS: smoke curling from the lead's mouth (the goose's mouthpiece, GAPS G). Spheres grow,
       drift forward/up and shrink out smoothstep at cycle end (the stylised fade, in mesh form);
       the stream density rides the speech envelope so puffs pulse with the line. */
    {
        float puff = sh->puff;
        const char *pe = getenv("WU_PUFF_TEST");
        if (pe) puff = (float)atof(pe);
        if (puff > 0.03f && x->A) {
            static Mesh pm;
            static int pm_init = 0;
            if (!pm_init) { mesh_init(&pm); mk_sphere(&pm, v3(0, 0, 0), 1.0f, 8, 6, 240, 238, 232); pm_init = 1; }
            float sA = x->A->s;
            V3 fd = v3(sinf(x->ayaw), 0.0f, cosf(x->ayaw));   /* cast face is local +Z: Ry(ayaw) maps it to (sin,cos) */
            V3 sd = v3(fd.z, 0.0f, -fd.x);
            V3 mouth = v3(x->pa.x + fd.x * 0.24f * sA, x->pa.y + 1.40f * sA, x->pa.z + fd.z * 0.24f * sA);
            float gate = puff * (0.35f + 0.65f * x->envA);
            if (gate < puff * 0.55f) gate = puff * 0.55f;   /* a breath stream always half-present */
            if (gate > 1.0f) gate = 1.0f;
            for (int i = 0; i < 12; ++i) {
                if ((float)(i + 0.5f) / 12.0f > gate) continue;
                float cyc = t * 0.85f + (float)i * 0.0833f;
                cyc -= floorf(cyc);
                float fo = cyc < 0.75f ? 1.0f : 1.0f - (cyc - 0.75f) / 0.25f;
                fo = fo * fo * (3.0f - 2.0f * fo);
                float r = (0.03f + cyc * 0.14f) * fo * (0.7f + 0.3f * sA);
                if (r < 0.004f) continue;
                V3 pp = v3(mouth.x + fd.x * (0.04f + cyc * 0.75f) + sd.x * sinf(t * 3.1f + (float)i * 2.1f) * 0.035f * cyc,
                           mouth.y + cyc * 0.30f + 0.05f * sinf(t * 2.0f + (float)i),
                           mouth.z + fd.z * (0.04f + cyc * 0.75f) + sd.z * sinf(t * 3.1f + (float)i * 2.1f) * 0.035f * cyc);
                draw_mesh_deferred(x->f, &x->c, &pm, m4_trs(pp, 0.0f, r), 0);
            }
        }
    }
}
