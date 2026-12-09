/* toon_props.c -- the staged props. Moved verbatim from toon_stage.c (dog + monitor blocks, same floats) when the keyboard joined them and the stage file crossed the
   size gate; the keyboard staging is new: kb_on/kb_x/kb_z/kb_yaw/kb_tilt/kb_press shot fields, or WU_KB_TEST=1 puts the board under the lead (his ground rises by
   KB_TOP_Y so he stands on the keys, and the spacebar dip beats with the clock). */
#include "toon_props.h"
#define PROPS_FAR_Z 1e29f
#include "film_gag.h"         /* scale-gag inserts: chart, pocket sign, calendar */
#include "toon_grasp.h"     /* grasp_add, GraspCollider */
#include "film_light.h"     /* film_underwater */
#include "../src/wu_mesh.h" /* mk_sphere (bubbles) */
#include "../src/wu_render.h" /* draw_mesh_deferred (bubbles) */
#include "../src/wu_cloth.h"  /* cloth banner (verlet, pinned top row) */

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Shared props constants (values unchanged): radians-to-degrees for the prop draw calls (dog/monitor/keyboard take degrees), and the held-poster staging offset+height
   used at BOTH the grasp-registration site (pre) and the draw site (post) — measured to the carrier's hands, see the poster block comments. */
#define PROPS_RAD2DEG  57.29578f
#define POSTER_FD      0.09f   /* poster centre forward of the actor origin */
#define POSTER_Y       0.90f   /* poster centre height above the actor origin */
#define PROPS_DOG_FWD        0.55f /* dog standing placement ahead of the actor (both branches must agree) */
#define PROPS_DOG_CARRY_FWD  0.52f /* dog carry placement ahead of the actor */
#define RING_PERIOD 4.0f     /* scream cycle (matches toon_actor_shrink_scale) */
#define RING_SPAN 0.6f       /* ring visible seconds; R0/R1 ring radii (m x scale) */
#define RING_R0 0.10f
#define RING_R1 0.85f
#define RING_OFF 0.12f       /* ring centre ahead of the mouth */
#define RING_BALL 0.045f     /* bead radius; RING_FADE bead shrink over expansion */
#define RING_FADE 0.7f
#define RING_N 14            /* beads in the ring */
#define RING_TAU 6.28318f    /* full turn */
#define RING_MOUTH_FWD 0.24f /* mouth ahead of cast origin (x cast scale) */
#define RING_MOUTH_Y 1.40f   /* mouth height (x cast scale) */
#define RING_SEG_A 6         /* bead sphere segments */
#define RING_SEG_B 5
#define RING_COL 245         /* bead white */
#define CLOTH_COLS 10
#define CLOTH_ROWS 7
#define CLOTH_CELL 0.18f
#define CLOTH_TOP_Y 2.05f
#define CLOTH_DT (1.0f / 60.0f)
#define CLOTH_GRAV_Y -3.2f
#define CLOTH_WIND_AMP 5.0f
#define CLOTH_WIND_CD 16.0f   /* aero drag coefficient (absorbs density/point mass; harness-tuned) */
void toon_stage_props_pre(ToonStageCtx *x, const ToonShot *sh, float t)
{
    (void)t;
    /* THE DOG (film_dog): staged from the shot record, or by WU_DOG_TEST=<pose> beside the lead for staging tests. Carry puts the dog at the lead's chest, spine level,
       and registers its torso as a grasp collider BEFORE the actors draw, so the carrier's fingers feel the dog (pose grasp intent or contact) instead of closing
       through it. */
    int dog_pose = sh->dog_pose;
    V3 dog_pos = v3(sh->dog_x, 0.0f, sh->dog_z);
    float dog_yaw = sh->dog_yaw;
    {
        const char *dt = getenv("WU_DOG_TEST");
        float fx = sinf(x->ayaw), fz = cosf(x->ayaw);
        if (dt && dog_pose == 0) {
            dog_pose = atoi(dt);
            dog_pos = dog_pose == 3 ? v3(x->pa.x + fx * PROPS_DOG_CARRY_FWD, x->pa.y + 0.62f, x->pa.z + fz * PROPS_DOG_CARRY_FWD)
                                    : v3(x->pa.x + fx * PROPS_DOG_FWD, x->pa.y, x->pa.z + fz * PROPS_DOG_FWD);
            dog_yaw = x->ayaw;
        } else if (dog_pose == 3) {
            dog_pos = v3(x->pa.x + fx * PROPS_DOG_CARRY_FWD, x->pa.y + 0.62f, x->pa.z + fz * PROPS_DOG_CARRY_FWD);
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
    /* THE HELD POSTER's collider (batch 7 refinement): a thin card is held by precision pinch — thumb pad on the front face, fingers behind (lateral prehension / palmar
       pinch in the grasp taxonomy). Registering the card as a yawed box BEFORE the actors draw lets the solver curl the cradling fingers onto its faces instead of
       through the paper. Centre and extents mirror the props_post staging (0.44 x 0.58 card at pa + fd*0.34, y+1.04). */
    if (sh->poster_on > 0.5f || getenv("WU_POSTER_TEST")) {
        const float fx = sinf(x->ayaw), fz = cosf(x->ayaw);
        const float sA = x->A ? x->A->s : 1.0f;
        grasp_add(&(GraspCollider){ GRASP_BOX,
            v3(x->pa.x + fx * POSTER_FD * sA, x->pa.y + POSTER_Y * sA, x->pa.z + fz * POSTER_FD * sA),
            v3(0.22f * sA, 0.29f * sA, 0.012f * sA), 0, 0, x->ayaw });
    }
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
    /* SEAT RAISE (sit_on): the lead sits on a ledge (props_post draws it), so his root rises by the seat height and the P_SIT legs hang free below the edge. WU_SIT_TEST
       stages the pose beside the lead for staging tests. */
    {
        float sit_on = sh->sit_on;
        if (getenv("WU_SIT_TEST")) sit_on = 0.55f;
        x->prop_sit_on = sit_on;
        if (sit_on > 0.01f) x->pa.y += sit_on * (x->A ? x->A->s : 1.0f);
    }
    /* UNDERWATER (film_underwater): the shot's uw amount, or WU_UW_TEST; applied after the look preset set the air fog, before shade_pass reads it back. Bubbles draw in post. */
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
    if (sh->tet_on || getenv("WU_TET_TEST")) toon_tet_prop(x, sh, t);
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
        dog_draw(x->f, &x->c, x->dog, x->prop_dog_pos, x->prop_dog_yaw * PROPS_RAD2DEG, &dp);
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
            monitor_draw(x->f, &x->c, x->mon, mon_pos, mon_yaw * PROPS_RAD2DEG,
                         mon_tilt * PROPS_RAD2DEG, mon_state, mon_scale);
    }
    if (x->prop_kb_on) {
        if (!x->kb) x->kb = keyboard_new();
        if (x->kb)
            keyboard_draw(x->f, &x->c, x->kb, x->prop_kb_pos, x->prop_kb_yaw * PROPS_RAD2DEG,
                          x->prop_kb_tilt * PROPS_RAD2DEG, x->prop_kb_press);
    }
    /* CLOTH BANNER (wu_cloth): a pinned-top banner on two poles beside the lead, stepped on a fixed 1/60 grid by
       catch-up from absolute film time, so any rendered frame -- single-frame or in sequence -- shows the same cloth
       state (state must be a function of t, never of how many frames this process happened to render). WU_CLOTH_TEST
       stages it beside the lead; no shot field yet. */
    if ((getenv("WU_CLOTH_TEST") || sh->cloth_on)) {
        static Cloth cl; static Mesh clm; static Mesh pole; static int cl_init = 0;
        static float cl_t = 0.0f; static V3 cl_anchor; static float cl_yaw = 0.0f;
        const float fx = sinf(x->ayaw), fz = cosf(x->ayaw);
        const float rx = cosf(x->ayaw), rz = -sinf(x->ayaw);
        V3 anchor = v3(x->pa.x + rx * 1.30f, x->pa.y, x->pa.z + rz * 1.30f);
        if (!cl_init || cl_t > t || vlen(vsub(anchor, cl_anchor)) > 0.01f || fabsf(x->ayaw - cl_yaw) > 0.001f) {
            if (cl_init) cloth_free(&cl);
            cloth_init(&cl, CLOTH_COLS, CLOTH_ROWS, CLOTH_CELL);
            for (int i = 0; i < cl.n; ++i) {
                int gx = i % cl.w, gy = i / cl.w;
                float lx = ((float)gx - (CLOTH_COLS - 1) * 0.5f) * CLOTH_CELL;
                float ly = CLOTH_TOP_Y - (float)gy * CLOTH_CELL;
                cl.p[i].x = v3(anchor.x + lx * rx, anchor.y + ly, anchor.z + lx * rz);
                cl.p[i].prev = cl.p[i].x;
            }
            for (int gx = 0; gx < cl.w; ++gx) cloth_pin(&cl, gx, 1);
            if (!clm.head) mesh_init(&clm);
            if (!pole.head) { mesh_init(&pole); mk_rbox(&pole, v3(0, 0, 0), v3(0.030f, CLOTH_TOP_Y * 0.5f, 0.030f), 0.004f, 1, 122, 120, 114); }
            cl_anchor = anchor; cl_yaw = x->ayaw; cl_t = 0.0f; cl_init = 1;
        }
        while (cl_t < t - 0.0001f) {
            float amp = (0.55f + sinf(cl_t * 3.1f) * 0.5f + sinf(cl_t * 5.7f + 1.3f) * 0.4f) * CLOTH_WIND_AMP;
            cl.wind = v3(rx * amp * 0.85f + fx * amp * 0.45f, 0, rz * amp * 0.85f + fz * amp * 0.45f); cl.wind_cd = CLOTH_WIND_CD;  /* aero wind; pure gravity below */
            cloth_step(&cl, CLOTH_DT, v3(0, CLOTH_GRAV_Y, 0), 0.995f, 3);
            cl_t += CLOTH_DT;
        }
        M4 idm = m4_trs(v3(0.0f, 0.0f, 0.0f), 0.0f, 1.0f);
        draw_mesh_deferred(x->f, &x->c, &pole, m4_trs(v3(anchor.x - rx * 0.85f, anchor.y + CLOTH_TOP_Y * 0.5f, anchor.z - rz * 0.85f), x->ayaw, 1.0f), 0);
        draw_mesh_deferred(x->f, &x->c, &pole, m4_trs(v3(anchor.x + rx * 0.85f, anchor.y + CLOTH_TOP_Y * 0.5f, anchor.z + rz * 0.85f), x->ayaw, 1.0f), 0);
        clm.n = 0;
        cloth_to_mesh(&cl, &clm, 198, 64, 54);
        draw_mesh_deferred(x->f, &x->c, &clm, idm, 1);
    }
    /* HALO (angel/demon intake devices): a gold torus hovering over the lead's
       head, gentle bob. WU_HALO_TEST stages it; no shot field yet. */
    if ((getenv("WU_HALO_TEST") || sh->halo_on) && x->A) {
        static Mesh halo; static int halo_init = 0;
        const float sA = x->A->s;
        if (!halo_init) { mesh_init(&halo); mk_torus(&halo, v3(0, 0, 0), 0.21f * sA, 0.026f * sA, 20, 8, 232, 190, 74); halo_init = 1; }
        float bob = sinf(t * 2.2f) * 0.02f * sA;
        V3 hp = v3(x->pa.x, x->pa.y + (1.99f + bob) * sA, x->pa.z);
        draw_mesh_deferred(x->f, &x->c, &halo, m4_trs(hp, x->ayaw, 1.0f), 1);
    }
    /* FOOTPRINT TRAIL (justblox intake): persistent prints behind the lead, stride-spaced past positions alternating
       L/R, count growing with steps at 2/s. Pure function of t (no accumulated state -- the probe lesson).
       WU_FOOTPRINT_TEST stages it. */
    if ((getenv("WU_FOOTPRINT_TEST") || sh->footprint_on) && x->A) {
        static Mesh prn; static int prn_init = 0;
        const float sA = x->A->s;
        if (!prn_init) {
            mesh_init(&prn);
            mk_rbox(&prn, v3(0, 0, 0.03f), v3(0.105f, 0.010f, 0.24f), 0.003f, 1, 40, 36, 32);
            mk_rbox(&prn, v3(0, 0, -0.17f), v3(0.092f, 0.010f, 0.11f), 0.003f, 1, 40, 36, 32);
            prn_init = 1;
        }
        /* GLOW STATE (glowing-footprints intake): WU_FOOTPRINT_GLOW=1 cyan (at rest), =2 red (danger). */
        static Mesh prn_glow; static int prn_glow_init = 0;
        const char *gl = getenv("WU_FOOTPRINT_GLOW");
        int glow = gl ? atoi(gl) : 0;
        if (glow && !prn_glow_init) {
            uint8_t gr = (uint8_t)(glow == 2 ? 235 : 30), gg = (uint8_t)(glow == 2 ? 60 : 210), gb = (uint8_t)(glow == 2 ? 40 : 235);
            mesh_init(&prn_glow);
            mk_rbox(&prn_glow, v3(0, 0, 0.03f), v3(0.105f, 0.010f, 0.24f), 0.003f, 1, gr, gg, gb);
            mk_rbox(&prn_glow, v3(0, 0, -0.17f), v3(0.092f, 0.010f, 0.11f), 0.003f, 1, gr, gg, gb);
            prn_glow_init = 1;
        }
        const float fx = sinf(x->ayaw), fz = cosf(x->ayaw);
        const float rx = cosf(x->ayaw), rz = -sinf(x->ayaw);
        int steps = (int)(t * 2.0f);
        if (steps > 40) steps = 40;
        for (int k = 0; k < steps; ++k) {
            float back = ((float)k + 1.0f) * 0.38f * sA;
            float side = ((k & 1) ? 0.09f : -0.09f) * sA;
            V3 pp = v3(x->pa.x - fx * back + rx * side, x->pa.y + 0.006f, x->pa.z - fz * back + rz * side);
            draw_mesh_deferred(x->f, &x->c, glow ? &prn_glow : &prn, m4_trs(pp, x->ayaw, sA), 1);
        }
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
    /* WHISTLE RINGS (justblox echo intake): expanding sound rings at the mouth,
       three phase-offset torus cycles drifting forward and thinning out.
       Pure function of t. WU_WHISTLE_TEST stages it. */
    if (getenv("WU_WHISTLE_TEST") && x->A) {
        static Mesh wr; static int wr_init = 0;
        float sA = x->A->s;
        if (!wr_init) { mesh_init(&wr); mk_torus(&wr, v3(0, 0, 0), 1.0f, 0.055f, 20, 6, 240, 240, 238); wr_init = 1; }
        V3 fd = v3(sinf(x->ayaw), 0.0f, cosf(x->ayaw));
        V3 mouth = v3(x->pa.x + fd.x * 0.24f * sA, x->pa.y + 1.40f * sA, x->pa.z + fd.z * 0.24f * sA);
        for (int i = 0; i < 3; ++i) {
            float cyc = t * 0.7f + (float)i * 0.3333f;
            cyc -= floorf(cyc);
            float fade = cyc > 0.8f ? 1.0f - (cyc - 0.8f) / 0.2f : 1.0f;
            float rr = (0.05f + cyc * 0.55f) * fade * sA;
            if (rr < 0.01f) continue;
            V3 pp = v3(mouth.x + fd.x * (0.05f + cyc * 0.5f) * sA, mouth.y,
                       mouth.z + fd.z * (0.05f + cyc * 0.5f) * sA);
            M4 m = m4_mul(m4_trs(pp, x->ayaw, rr), m4_rotx(1.5708f));
            draw_mesh_deferred(x->f, &x->c, &wr, m, 1);
        }
    }
    /* FLAME AURA (justblox breakfast-powers intake): toast-fire over the crown.
       Eight spheres cycle upward (puff pattern), outer orange, inner yellow core
       counter-phase. Pure function of t. WU_FLAME_TEST stages it. */
    if (getenv("WU_FLAME_TEST") && x->A) {
        static Mesh flm; static Mesh fly; static int fl_init = 0;
        float sA = x->A->s;
        if (!fl_init) {
            mesh_init(&flm); mk_sphere(&flm, v3(0, 0, 0), 1.0f, 8, 6, 255, 104, 18);
            mesh_init(&fly); mk_sphere(&fly, v3(0, 0, 0), 1.0f, 8, 6, 255, 186, 52);
            fl_init = 1;
        }
        V3 crown = v3(x->pa.x, x->pa.y + 1.86f * sA, x->pa.z);
        for (int i = 0; i < 8; ++i) {
            float cyc = t * 1.9f + (float)i * 0.125f;
            cyc -= floorf(cyc);
            float fo = cyc < 0.7f ? 1.0f : 1.0f - (cyc - 0.7f) / 0.3f;
            fo = fo * fo * (3.0f - 2.0f * fo);
            float r = (0.04f + cyc * 0.22f) * fo * sA;
            if (r < 0.005f) continue;
            float ang = t * 3.1f + (float)i * 1.9f;
            V3 pp = v3(crown.x + sinf(ang) * 0.16f * sA * (0.4f + cyc),
                       crown.y + cyc * 0.85f * sA,
                       crown.z + cosf(ang) * 0.16f * sA * (0.4f + cyc));
            draw_mesh_deferred(x->f, &x->c, &flm, m4_trs(pp, 0.0f, r), 0);
            if (i % 2 == 0) draw_mesh_deferred(x->f, &x->c, &fly, m4_trs(pp, 0.0f, r * 0.55f), 0);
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
    /* SCREAM RING (GAPS BA): expanding white ring from A's mouth on the shrink
       cycle (toon_actor_shrink_scale shares the 4 s clock). Env WU_SHRINK_TEST. */
    if (getenv("WU_SHRINK_TEST") && x->A) {
        float rp = fmodf(t, RING_PERIOD); if (rp < 0.0f) rp += RING_PERIOD;
        if (rp < RING_SPAN) {
            static Mesh rm;
            static int rm_init = 0;
            if (!rm_init) { mesh_init(&rm); mk_sphere(&rm, v3(0, 0, 0), 1.0f, RING_SEG_A, RING_SEG_B, RING_COL, RING_COL, RING_COL); rm_init = 1; }
            const float sA = x->A->s;
            const V3 fd = v3(sinf(x->ayaw), 0.0f, cosf(x->ayaw)), sd = v3(fd.z, 0.0f, -fd.x);
            const V3 mouth = v3(x->pa.x + fd.x * RING_MOUTH_FWD * sA, x->pa.y + RING_MOUTH_Y * sA, x->pa.z + fd.z * RING_MOUTH_FWD * sA);
            const float grow = rp / RING_SPAN, rad = (RING_R0 + grow * (RING_R1 - RING_R0)) * sA;
            const float sz = RING_BALL * (1.0f - grow * RING_FADE) * sA, aa = RING_TAU / (float)RING_N;
            const V3 ctr = vadd(mouth, vmul(fd, RING_OFF * sA));
            for (int i = 0; i < RING_N; ++i) {
                const float a = (float)i * aa;
                draw_mesh_deferred(x->f, &x->c, &rm, m4_trs(vadd(ctr, vadd(vmul(sd, cosf(a) * rad), vmul(v3(0, 1, 0), sinf(a) * rad))), 0.0f, sz), 0);
            }
        }
    }
    /* FOREGROUND OCCLUDER (blocking study: the giant limb/rock/shoulder between lens and subject
       that builds the depth layer). A tall dark slab just off the lens axis at the frame edge,
       placed from the shipped camera basis so probe and frame agree. fg_on sign = side. */
    {
        float fg_on = sh->fg_on;
        if (getenv("WU_FG_TEST")) fg_on = 1.0f;
        if (fabsf(fg_on) > 0.5f) {
            static Mesh fgm;
            static int fg_init = 0;
            if (!fg_init) { mesh_init(&fgm); mk_rbox(&fgm, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0.004f, 1, 34, 37, 46); fg_init = 1; }
            float side = fg_on > 0.0f ? 1.0f : -1.0f;
            float dist = 1.15f;
            float halfW = dist * ((float)x->c.w * 0.5f) / x->c.f;
            V3 ctr = vadd(x->c.eye, vadd(vmul(x->c.fwd, dist), vmul(x->c.right, side * halfW * 0.82f)));
            float W2 = halfW * 0.55f, H2 = 2.6f;
            M4 m = m4_identity();
            m.m[0] = x->c.right.x * W2; m.m[1] = x->c.up.x * H2; m.m[2] = x->c.fwd.x * 0.25f; m.m[3] = ctr.x;
            m.m[4] = x->c.right.y * W2; m.m[5] = x->c.up.y * H2; m.m[6] = x->c.fwd.y * 0.25f; m.m[7] = ctr.y;
            m.m[8] = x->c.right.z * W2; m.m[9] = x->c.up.z * H2; m.m[10] = x->c.fwd.z * 0.25f; m.m[11] = ctr.z;
            draw_mesh_deferred(x->f, &x->c, &fgm, m, 1);   /* two-sided: the cam basis (right,up,fwd) is left-handed vs this matrix */
            if (getenv("WU_FGDBG")) {
                float sx, sy, sz;
                cam_project(&x->c, cam_view(&x->c, ctr), &sx, &sy, &sz);
                fprintf(stderr, "fgdbg ctr %.2f %.2f %.2f halfW %.3f f %.1f proj %.1f %.1f z %.2f\n",
                        ctr.x, ctr.y, ctr.z, (double)halfW, (double)x->c.f, (double)sx, (double)sy, (double)sz);
            }
        }
    }
    /* SCALE-GAG INSERTS (chart_on/gag_on/cal_on shot fields; WU_CHART_TEST / WU_GAG_TEST=n WU_CAL_TEST stage them
       beside the lead). Chart stands at his left on the ground, pocket sign floats at his chest (insert framing; not
       held), calendar easel at his right. */
    {
        float chart_on = sh->chart_on, gag_on = sh->gag_on, cal_on = sh->cal_on;
        int gag_n = sh->gag_n;
        if (getenv("WU_CHART_TEST")) chart_on = 1.0f;
        if (getenv("WU_CAL_TEST")) cal_on = 1.0f;
        const char *ge = getenv("WU_GAG_TEST");
        if (ge) { gag_on = 1.0f; gag_n = atoi(ge); }
        if (chart_on > 0.5f || gag_on > 0.5f || cal_on > 0.5f) {
            float sA = x->A ? x->A->s : 1.0f;
            V3 fd = v3(sinf(x->ayaw), 0.0f, cosf(x->ayaw));
            V3 sd = v3(fd.z, 0.0f, -fd.x);
            if (chart_on > 0.5f) {
                V3 cp = v3(x->pa.x - sd.x * 0.85f * sA, x->pa.y, x->pa.z - sd.z * 0.85f * sA);
                film_gag_chart(x->f, &x->c, cp, x->ayaw, 67.7f * sA);
            }
            if (gag_on > 0.5f) {
                V3 sp2 = v3(x->pa.x + fd.x * 0.36f * sA, x->pa.y + 1.18f * sA, x->pa.z + fd.z * 0.36f * sA);
                film_gag_sign(x->f, &x->c, sp2, x->ayaw, gag_n);
            }
            if (cal_on > 0.5f) {
                V3 ep = v3(x->pa.x + sd.x * 0.85f * sA + fd.x * 0.2f * sA, x->pa.y,
                           x->pa.z + sd.z * 0.85f * sA + fd.z * 0.2f * sA);
                film_gag_calendar(x->f, &x->c, ep, x->ayaw);
            }
        }
    }
    /* SEAT LEDGE (sit_on, drawn after the actor so the dangling shins read against it): a plain
       concrete block under the pelvis, top edge at the seat contact, extending below ground.
       Width along the actor's side axis, depth along his forward, so it reads from any angle. */
    if (x->prop_sit_on > 0.01f) {
        static Mesh ledge;
        static int ledge_init = 0;
        if (!ledge_init) { mesh_init(&ledge); mk_rbox(&ledge, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0.004f, 1, 122, 120, 114); ledge_init = 1; }
        float sA = x->A ? x->A->s : 1.0f;
        V3 fd = v3(sinf(x->ayaw), 0.0f, cosf(x->ayaw));
        V3 sd = v3(fd.z, 0.0f, -fd.x);
        const float topY = x->pa.y + 0.42f * sA;
        const float Hh = topY - 0.05f;
        V3 ctr = v3(x->pa.x + fd.x * 0.02f * sA, topY - Hh * 0.5f, x->pa.z + fd.z * 0.02f * sA);
        M4 m = m4_identity();
        m.m[0] = sd.x * 0.95f * sA; m.m[1] = 0; m.m[2] = fd.x * 0.40f * sA; m.m[3] = ctr.x;
        m.m[4] = sd.y * 0.95f * sA; m.m[5] = Hh;     m.m[6] = fd.y * 0.40f * sA; m.m[7] = ctr.y;
        m.m[8] = sd.z * 0.95f * sA; m.m[9] = 0;      m.m[10] = fd.z * 0.40f * sA; m.m[11] = ctr.z;
        draw_mesh_deferred(x->f, &x->c, &ledge, m, 0);
        /* FUR-CUFF BOOTS (batch 10): dark boot boxes over the sneakers at the sole FK points,
           cream cuff boxes at the ankles — the ref's toes-down fur boots (frame 158). Soles are
           the code-added FK bones (15/16), the one joint print that is pose-true. */
        {
            static Mesh bootm, cuffm;
            static int boot_init = 0;
            if (!boot_init) {
                mesh_init(&bootm); mk_rbox(&bootm, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0.01f, 2, 42, 40, 38);
                mesh_init(&cuffm); mk_rbox(&cuffm, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 0.02f, 2, 242, 240, 232);
                boot_init = 1;
            }
            /* Placement is by DRAWN geometry, not FK: measured (bootdbg) that the FK ankle/sole sit at ledge-top
               height (y=1.18) while the drawn shin+shoe hang ~0.45 below it — the drawn tip is at pa.y-0.06, just in
               front of the ledge face. P_SIT is a static pose, so pa-relative staging is exact (same measured-
               staging lesson as the poster). */
            for (int sd2 = 0; sd2 < 2; ++sd2) {
                const float side = sd2 ? 1.0f : -1.0f;
                V3 sw2 = v3(x->pa.x + sd.x * 0.19f * sA * side + fd.x * 0.44f * sA,
                            x->pa.y - 0.06f * sA,
                            x->pa.z + sd.z * 0.19f * sA * side + fd.z * 0.44f * sA);
                V3 aw2 = v3(sw2.x, sw2.y + 0.20f * sA, sw2.z);
                M4 mb = m4_identity();
                mb.m[0] = sd.x * 0.15f * sA; mb.m[1] = 0; mb.m[2] = fd.x * 0.26f * sA;
                mb.m[3] = sw2.x; mb.m[4] = 0; mb.m[5] = 0.17f * sA; mb.m[6] = fd.y * 0.26f * sA;
                mb.m[7] = sw2.y + 0.07f * sA;
                mb.m[8] = sd.z * 0.15f * sA; mb.m[9] = 0; mb.m[10] = fd.z * 0.26f * sA;
                mb.m[11] = sw2.z;
                draw_mesh_deferred(x->f, &x->c, &bootm, mb, 0);
                M4 mc = mb;
                mc.m[0] = sd.x * 0.19f * sA; mc.m[5] = 0.11f * sA; mc.m[8] = sd.z * 0.19f * sA;
                mc.m[3] = aw2.x; mc.m[7] = aw2.y + 0.04f * sA; mc.m[11] = aw2.z;
                draw_mesh_deferred(x->f, &x->c, &cuffm, mc, 0);
            }
        }
    }
    /* HELD POSTER (poster_on field; WU_POSTER_TEST stages it): the wanted-poster hand insert —
       card upright in the lead's cradled hands (P_CARRY), facing his forward. Frame it tight
       (poster fills ~90% of frame, cropped) and it reads as the corpus device. */
    {
        float poster_on = sh->poster_on;
        if (getenv("WU_POSTER_TEST")) poster_on = 1.0f;
        if (poster_on > 0.5f) {
            float sA = x->A ? x->A->s : 1.0f;
            V3 fd = v3(sinf(x->ayaw), 0.0f, cosf(x->ayaw));
            V3 pp2 = v3(x->pa.x + fd.x * POSTER_FD * sA, x->pa.y + POSTER_Y * sA, x->pa.z + fd.z * POSTER_FD * sA);
            if (getenv("WU_POSTERDBG")) { float sx2, sy2, sz2; cam_project(&x->c, cam_view(&x->c, pp2), &sx2, &sy2, &sz2); fprintf(stderr, "posterdbg pp2 %.2f %.2f %.2f proj %.1f %.1f z %.2f eye %.2f %.2f %.2f\n", pp2.x, pp2.y, pp2.z, sx2, sy2, sz2, x->c.eye.x, x->c.eye.y, x->c.eye.z); }
            film_gag_poster(x->f, &x->c, pp2, x->ayaw);
        }
    }
    /* RIG OVERLAY QC (WU_RIG_OVERLAY=1): joint dots + bone segments over the drawn cast, the
       Blender-viewport view the AutoPose demo leaves on. Pure debug surface: env-gated, drawn
       after the actors into the same deferred pass, never in a shipped frame. */
    if (getenv("WU_RIG_OVERLAY")) {
        static Mesh segm, dotm;
        static int ov_init = 0;
        if (!ov_init) {
            mesh_init(&segm); mk_sphere(&segm, v3(0, 0, 0), 1.0f, 6, 5, 80, 220, 255);
            mesh_init(&dotm); mk_sphere(&dotm, v3(0, 0, 0), 1.0f, 8, 6, 255, 90, 200);
            ov_init = 1;
        }
        Actor *who[2] = { x->A, x->B };
        V3 wpos[2] = { x->pa, x->pb };
        float wyaw[2] = { x->ayaw, x->byaw };
        for (int a = 0; a < 2; ++a) {
            if (!who[a] || !who[a]->c) continue;
            if (a == 1 && wpos[1].x > 30.0f && wpos[1].z > 30.0f) continue;   /* B is the (40,40) sentinel */
            M4 xf = m4_trs(wpos[a], wyaw[a], 1.0f);
            int nj = cast_joint_count(who[a]->c);
            if (nj > 24) nj = 24;
            V3 jp[24];
            for (int i = 0; i < nj; ++i) {
                V3 lp = v3(0, 0, 0);
                if (i < 15 && cast_joint_centroid(who[a]->c, i, &lp))
                    ;
                else
                    cast_joint_now(who[a]->c, i, &lp);   /* soles (15/16) are code-added bones: FK point is the shoe */
                jp[i] = m4_point(xf, lp);
                if (getenv("WU_RIGDBG") && a == 0 && (i == 8 || i == 5)) {
                    V3 fn = v3(0, 0, 0);
                    cast_joint_now(who[a]->c, i, &fn);
                    V3 fw = m4_point(xf, fn);
                    fprintf(stderr, "rigfk j%d now-world %.2f %.2f %.2f (centroid %.2f %.2f %.2f)\n", i, fw.x, fw.y, fw.z, jp[i].x, jp[i].y, jp[i].z);
                }
                if (getenv("WU_RIGDBG") && a == 0)
                    fprintf(stderr, "rigdbg j%d %s world %.2f %.2f %.2f\n", i,
                            cast_joint_name(who[a]->c, i) ? cast_joint_name(who[a]->c, i) : "?", jp[i].x, jp[i].y, jp[i].z);
                /* snap to the drawn surface along the view ray (zb, 3 cm proud): joint centres sit
                   INSIDE the mesh volume, so an unsnapped overlay is buried and invisible */
                V3 v = cam_view(&x->c, jp[i]);
                if (v.z > 0.1f && x->f->zb) {
                    float sx, sy, dd;
                    cam_project(&x->c, v, &sx, &sy, &dd);
                    int px = (int)sx, py = (int)sy;
                    if (px >= 0 && py >= 0 && px < x->f->w && py < x->f->h) {
                        float sz = x->f->zb[(size_t)py * (size_t)x->f->w + (size_t)px];
                        if (sz < PROPS_FAR_Z && sz > 0.1f) {
                            float tz = sz - 0.03f;
                            V3 nv = v3((sx - x->c.cx) * tz / x->c.f, -(sy - x->c.cy) * tz / x->c.f, tz);
                            jp[i] = vadd(x->c.eye, vadd(vadd(vmul(x->c.right, nv.x), vmul(x->c.up, nv.y)), vmul(x->c.fwd, nv.z)));
                        }
                    }
                }
            }
            /* drawn-arm pivots (the sleeves are separate meshes; their shoulder/elbow/hand points come
               from the draw transform itself, sway omitted): indices nj..nj+5, parents overridden below */
            int arm_par[6] = { 1, nj, nj + 1, 1, nj + 3, nj + 4 };
            int nall = nj;
            if (nj <= 18) {
                M4 base = m4_trs(wpos[a], wyaw[a], who[a]->s);
                float open = a ? x->envB : x->envA;
                for (int sdi = 0; sdi < 2; ++sdi) {
                    float sd = sdi ? 1.0f : -1.0f;
                    int bi = nj + sdi * 3;
                    V3 sh = m4_point(base, v3(sd * 0.25585f, 1.4196f, 0.0f));
                    float ap = sd < 0 ? who[a]->arm_pitch_l : who[a]->arm_pitch_r;
                    float ay = sd < 0 ? who[a]->arm_yaw_l : who[a]->arm_yaw_r;
                    M4 mm = m4_mul(m4_trs(sh, wyaw[a], who[a]->s),
                                   m4_mul(m4_trs(v3(0, 0, 0), ay, 1.0f), m4_rotx(0.35f * open + ap)));
                    jp[bi] = sh;
                    jp[bi + 1] = m4_point(mm, v3(0, -0.28f, 0));
                    jp[bi + 2] = m4_point(mm, v3(0, -0.52f, 0));
                }
                for (int i = nj; i < nj + 6; ++i) {
                    V3 v = cam_view(&x->c, jp[i]);
                    if (v.z > 0.1f && x->f->zb) {
                        float sx, sy, dd;
                        cam_project(&x->c, v, &sx, &sy, &dd);
                        int px = (int)sx, py = (int)sy;
                        if (px >= 0 && py >= 0 && px < x->f->w && py < x->f->h) {
                            float sz = x->f->zb[(size_t)py * (size_t)x->f->w + (size_t)px];
                            if (sz < PROPS_FAR_Z && sz > 0.1f) {
                                float tz = sz - 0.03f;
                                V3 nv = v3((sx - x->c.cx) * tz / x->c.f, -(sy - x->c.cy) * tz / x->c.f, tz);
                                jp[i] = vadd(x->c.eye, vadd(vadd(vmul(x->c.right, nv.x), vmul(x->c.up, nv.y)), vmul(x->c.fwd, nv.z)));
                            }
                        }
                    }
                }
                nall = nj + 6;
            }
            for (int i = 0; i < nall; ++i) {
                int par = -1;
                if (i < nj) cast_joint_rest(who[a]->c, i, NULL, &par);
                else par = arm_par[i - nj];
                if (par >= 0 && par < nall) {
                    V3 d = vsub(jp[i], jp[par]);
                    float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
                    if (len > 0.005f) {
                        V3 zax = vmul(d, 1.0f / len);
                        V3 ref = fabsf(zax.y) < 0.9f ? v3(0, 1, 0) : v3(1, 0, 0);
                        V3 xax = vnorm(vcross(ref, zax));
                        V3 yax = vcross(zax, xax);
                        V3 mid = vmul(vadd(jp[par], jp[i]), 0.5f);
                        M4 m = m4_identity();
                        float rr = 0.012f;
                        m.m[0] = xax.x * rr; m.m[1] = yax.x * rr; m.m[2] = zax.x * len * 0.5f; m.m[3] = mid.x;
                        m.m[4] = xax.y * rr; m.m[5] = yax.y * rr; m.m[6] = zax.y * len * 0.5f; m.m[7] = mid.y;
                        m.m[8] = xax.z * rr; m.m[9] = yax.z * rr; m.m[10] = zax.z * len * 0.5f; m.m[11] = mid.z;
                        draw_mesh_deferred(x->f, &x->c, &segm, m, 0);
                    }
                }
                draw_mesh_deferred(x->f, &x->c, &dotm, m4_trs(jp[i], 0.0f, 0.028f), 0);
            }
        }
    }
}
