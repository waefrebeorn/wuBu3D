/* wu_tests implementation. */
#define _POSIX_C_SOURCE 200809L
/* the harness gets its includes from the shared header, so every test unit and the harness see the same set */
#include "wu_tests.h"
#include <stdio.h>
#include <string.h>

/* g_pass/g_fail are defined in wu_check.c, next to check_report() which is the only thing that increments them */

/* ---------------------------------------------------------------- tests */

Clip make_walk(void)
{
    Clip c;
    memset(&c, 0, sizeof(c));
    c.name = "walk";
    c.length = 1.0f;
    c.loop = 1;
    c.nch = 1;
    c.ch[0].channel = "y";
    c.ch[0].nkeys = 3;
    c.ch[0].t[0] = 0.0f; c.ch[0].v[0] = 0.0f;
    c.ch[0].t[1] = 0.5f; c.ch[0].v[1] = 0.2f;
    c.ch[0].t[2] = 1.0f; c.ch[0].v[2] = 0.0f;
    c.nev = 2;
    c.ev_t[0] = 0.25f; snprintf(c.ev_name[0], sizeof c.ev_name[0], "step");
    c.ev_t[1] = 0.75f; snprintf(c.ev_name[1], sizeof c.ev_name[1], "step");
    return c;
}

int guard_slow(StateMachine *m, Engine *e) { (void)m; return e->t > 0.2f; }
int guard_later(StateMachine *m, Engine *e) { (void)m; return e->t > 0.5f; }

int g_trigger;
int cond_flag;

int cond_true(Engine *e, void *u) { (void)e; (void)u; return cond_flag; }
void act_bump(Engine *e, void *u) { (void)e; (void)u; g_trigger++; }

float run_fixed(int fps, float wall, int hitch_at, long *frames_out)
{
    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("root", v3(0, 0, 0));
    Node *p = node_new("p", v3(0, 0, 0));
    node_add(s.root, p);
    Engine e;
    eng_init(&e, &s, (float)fps);
    eng_rule(&e, "move", cond_true, act_bump, NULL, 0);
    cond_flag = 1;
    g_trigger = 0;
    long n = 0;
    float t = 0.0f;
    while (t < wall) {
        float d = (1.0f / fps) * ((hitch_at >= 0 && n == hitch_at) ? 3.0f : 1.0f);
        n += eng_advance(&e, d, 8);
        t += d;
    }
    *frames_out = (long)n;
    float sim = e.t;
    node_free(s.root);
    return sim;
}

/* declared here because the render driver lives further down the file and the tests use it */
int frame_alloc(Frame *f, int w, int h, int deferred);
void frame_release(Frame *f);
void render_scene_mt(Frame *f, Cam *cam, Scene *s, int nthreads, int shade);

/* the units, called in the order their blocks appeared in the single function they came from */
void wu_test_hierarchy_0(void);
void wu_test_pcf_1(void);
void wu_test_shadowmap_24(void);
void wu_test_sss_25(void);
void wu_test_dof_26(void);
void wu_test_caption_track_27(void);
void wu_test_cast_28(void);
void wu_test_shadowvec_29(void);
void wu_test_ao_30(void);
void wu_test_sky_31(void);
void wu_test_sky_32(void);
void wu_test_rig_33(void);
void wu_test_focus_34(void);
void wu_test_caption_2(void);
void wu_test_cloth_3(void);
void wu_test_tet(void);
void wu_test_mesh_4(void);
void wu_test_brdf_5(void);
void wu_test_text_19(void);
void wu_test_cut_20(void);
void wu_test_depth_21(void);
void wu_test_flare_22(void);
void wu_test_colour_23(void);
void wu_test_ggx_10(void);
void wu_test_curve_11(void);
void wu_test_ramp_6(void);
void wu_test_y4m_7(void);
void wu_test_ink_shadow_8(void);
void wu_test_out_9(void);
void wu_test_shade_10(void);
void wu_test_particles_12(void);
void wu_test_scatter_13(void);
void wu_test_proc_14(void);
void wu_test_nav_15(void);
void wu_test_exr_16(void);
void wu_test_denoise_17(void);
void wu_test_render_18(void);


void test_all(void)
{
    /* FIRST, before any fog is drawn: the table must come up on its own. This is the negative control for the
       defect the probe found (pre-fix it printed 0.000000). It is a bare CHECK rather than a block, which is why
       the block-splitting pass skipped it and the suite dropped from 341 to 340 — caught by diffing the output. */
    CHECK(fabsf(fast_exp_neg(1.0f) - 0.367879f) < 1e-3f,
          "fog: exp table initialises on first use -> %.6f (want 0.367879)", fast_exp_neg(1.0f));

    wu_test_hierarchy_0();
    wu_test_pcf_1();          /* shadow_at and the PCF ladder */
    wu_test_shadowmap_24();   /* shadow-map filtering variants, in the order they used to run */
    wu_test_sss_25();         /* normals, derivatives, edge cases */
    wu_test_dof_26();
    wu_test_caption_track_27();
    wu_test_cast_28();
    wu_test_shadowvec_29();   /* item 14: the 3x3 block's contiguous-load path, as an identity */
    wu_test_ao_30();          /* item 15: hemisphere AO against its closed form, and on rasterised geometry */
    wu_test_sky_31();         /* item 16: the sky gradient and the sun disc, against their closed forms */
    wu_test_sky_32();         /* item 17: the film record's backdrop, field by field against the pass's Sky */
    wu_test_rig_33();         /* item 18: the auto-rig's joints are inside the body it rigged */
    wu_test_plan_35();       /* item 30: which frames a gate may look at, from the cut */
    wu_test_mask_41();       /* item 41: two bodies in one frame -- who owns a mask pixel */
    wu_test_focus_34();       /* item 21: the shot's focus is a whole record or it is refused, and its plane is a fixed point */
    wu_test_caption_2();
    wu_test_cloth_3();
    wu_test_tet();
    /* the seven units that came out of cloth_3, in the order their blocks appeared inside it */
    wu_test_particles_12();
    wu_test_scatter_13();
    wu_test_proc_14();
    wu_test_nav_15();
    wu_test_exr_16();
    wu_test_denoise_17();
    wu_test_render_18();

    wu_test_mesh_4();
    wu_test_brdf_5();
    /* Order is load-bearing: this is the sequence the code ran in when all of it lived inside brdf_5 —
       depth, flare, colour, then text, then the shot record. Reordering it made an unrelated glow check in
       wu_tests_ramp_6 fail, because that check reads state left by the tests above it. */
    wu_test_depth_21();
    wu_test_flare_22();
    wu_test_colour_23();
    wu_test_text_19();
    wu_test_cut_20();
    wu_test_ggx_10();
    wu_test_curve_11();
    wu_test_ramp_6();
    wu_test_y4m_7();
    wu_test_ink_shadow_8();
    wu_test_out_9();
    wu_test_shade_10();
}
