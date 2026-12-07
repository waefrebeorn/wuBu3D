/* toon_props.c -- the staged props. Moved verbatim from toon_stage.c (dog + monitor blocks,
   same floats) when the keyboard joined them and the stage file crossed the size gate; the
   keyboard staging is new: kb_on/kb_x/kb_z/kb_yaw/kb_tilt/kb_press shot fields, or WU_KB_TEST=1
   puts the board under the lead (his ground rises by KB_TOP_Y so he stands on the keys, and the
   spacebar dip beats with the clock). */

#include "toon_props.h"
#include "toon_grasp.h"     /* grasp_add, GraspCollider */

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
}
