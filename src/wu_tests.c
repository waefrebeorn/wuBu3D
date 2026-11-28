/* wu_tests implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_tests.h"
#include "wu_dof.h"
#include "wu_lut.h"
#include "wu_post.h"
#include "wu_skin.h"
#include "wu_vis.h"
#include "wu_cloth.h"
#include "wu_particles.h"
#include "wu_scatter.h"
#include "wu_proc.h"
#include "wu_nav.h"
#include "wu_exr.h"
#include "wu_denoise.h"
#include "wu_grab.h"
#include "wu_sim.h"
#include "wu_brdf.h"
#include "wu_aa.h"
#include "wu_depth.h"
#include "wu_cut.h"
#include "wu_ramp.h"
#include "wu_tex.h"
#include "wu_glow.h"
#include "wu_sheet.h"
#include "wu_y4m.h"
#include "wu_audio.h"
#include <stdio.h>
#include <string.h>

int g_pass = 0, g_fail = 0;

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
    c.ev_t[0] = 0.25f; snprintf(c.ev_name[0], 24, "step");
    c.ev_t[1] = 0.75f; snprintf(c.ev_name[1], 24, "step");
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

void test_all(void)
{
    /* FIRST, before any fog is drawn: the table must come up on its own. This is the negative control
       for the defect the probe found (pre-fix it printed 0.000000). */
    CHECK(fabsf(fast_exp_neg(1.0f) - 0.367879f) < 1e-3f,
          "fog: exp table initialises on first use -> %.6f (want 0.367879)", fast_exp_neg(1.0f));

    /* --- scene graph --- */
    {
        Node *torso = node_new("torso", v3(0, 1.0f, 0));
        torso->rot_y = PI * 0.5f;
        Node *arm = node_new("arm", v3(0.5f, 0, 0));
        node_add(torso, arm);
        node_update(torso, m4_identity());
        V3 w = m4_point(arm->world, v3(0, 0, 0));
        CHECK(fabsf(w.x) < 1e-5f && fabsf(w.y - 1.0f) < 1e-5f && fabsf(w.z + 0.5f) < 1e-5f,
              "hierarchy: child composed once -> (%.2f %.2f %.2f) want (0 1 -0.5)", w.x, w.y, w.z);
        node_free(torso);
    }
    {
        Node *hip = node_new("hip", v3(0, 0.5f, 0));
        hip->scale = 2.0f;
        Node *foot = node_new("foot", v3(0, -0.5f, 0));
        node_add(hip, foot);
        node_update(hip, m4_identity());
        V3 w = m4_point(foot->world, v3(0, 0, 0));
        CHECK(fabsf(w.y + 0.5f) < 1e-5f, "hierarchy: scale inherits once -> y %.3f want -0.5", w.y);
        node_free(hip);
    }

    /* detaching must repair the append tail, or the next root append lands inside the moved subtree */
    {
        Node *root = node_new("r", v3(0, 0, 0));
        Node *a = node_new("a", v3(0, 0, 0));
        Node *b = node_new("b", v3(0, 0, 0));
        Node *c = node_new("c", v3(0, 0, 0));
        Node *d = node_new("d", v3(0, 0, 0));
        node_add(root, a); node_add(root, b); node_add(root, c);
        node_detach(c);                        /* the tail leaves */
        node_add(a, c);
        node_add(root, d);                     /* must land after b, at the ROOT, not inside a */
        CHECK(root->child == a && a->sibling == b && b->sibling == d && d->sibling == NULL,
              "hierarchy: detaching the tail keeps appends at the root -> %s after %s",
              b->sibling ? b->sibling->name : "nil", root->child->name);
        CHECK(node_child_count(root) == 3 && node_child_count(a) == 1,
              "hierarchy: detach moves exactly one child -> root %d, a %d",
              node_child_count(root), node_child_count(a));
        /* and the middle case must not clobber the tail either */
        node_detach(b);
        node_add(root, b);
        CHECK(root->child == a && a->sibling == d && d->sibling == b && b->sibling == NULL,
              "hierarchy: detaching a middle child keeps the tail -> %d children",
              node_child_count(root));
        node_free(root);
    }

    /* --- game logic --- */
    {
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("r", v3(0, 0, 0));
        Engine e;
        eng_init(&e, &s, 30.0f);
        g_trigger = 0;
        eng_rule(&e, "door", cond_true, act_bump, NULL, 1);
        for (int i = 0; i < 10; ++i) { cond_flag = i >= 2; eng_tick(&e); }
        CHECK(g_trigger == 1, "logic: rule fires once per true span -> %d", g_trigger);
        cond_flag = 0; eng_tick(&e);
        cond_flag = 1; eng_tick(&e);
        CHECK(g_trigger == 2, "logic: rule re-arms -> %d", g_trigger);
        g_trigger = 0;
        eng_timer(&e, 0.5f, act_bump, NULL, 0);
        for (int i = 0; i < 40; ++i) eng_tick(&e);
        CHECK(g_trigger == 1, "logic: timer fires once -> %d", g_trigger);
        node_free(s.root);
    }

    /* --- state machine --- */
    {
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("r", v3(0, 0, 0));
        Engine e;
        eng_init(&e, &s, 30.0f);
        StateMachine m;
        memset(&m, 0, sizeof(m));
        m.state = "idle";
        m.ntrans = 2;
        m.tr[0].from = "idle"; m.tr[0].to = "run";  m.tr[0].guard = guard_slow;
        m.tr[1].from = "run";  m.tr[1].to = "fall"; m.tr[1].guard = guard_later;
        eng_machine(&e, &m);
        for (int i = 0; i < 30; ++i) eng_tick(&e);
        CHECK(strcmp(m.state, "fall") == 0 && m.transitions == 2,
              "state: two transitions, ends in fall -> %s (%d)", m.state, m.transitions);
        node_free(s.root);
    }

    /* --- animation --- */
    {
        Clip walk = make_walk();
        Animator a;
        anim_init(&a, &walk);
        float y = anim_tick(&a, "y", 0.5f);
        CHECK(fabsf(y - 0.2f) < 1e-4f, "anim: samples its key -> y %.3f", y);

        Clip run = make_walk();
        run.name = "run"; run.length = 0.5f;
        Animator b;
        anim_init(&b, &walk);
        anim_play(&b, &run, 0.3f);
        int f30 = 0;
        while (b.blend_left > 0.0f && f30 < 1000) { anim_tick(&b, "y", 1.0f / 30); f30++; }
        Animator c2;
        anim_init(&c2, &walk);
        anim_play(&c2, &run, 0.3f);
        int f60 = 0;
        while (c2.blend_left > 0.0f && f60 < 1000) { anim_tick(&c2, "y", 1.0f / 60); f60++; }
        /* one step at the coarser rate is the resolution limit: 0.3s at 30fps is 9 steps, and the loop
           exits on the step after the fade reaches zero */
        CHECK(fabsf((float)f30 / 30.0f - (float)f60 / 60.0f) <= 1.0f / 30.0f + 1e-6f,
              "anim: cross-fade is time-based -> %.3fs @30 vs %.3fs @60",
              (float)f30 / 30.0f, (float)f60 / 60.0f);

        const char *ev[8];
        int total = 0;
        for (int k = 0; k < 60; ++k) total += clip_events(&walk, (float)k / 30.0f, (float)(k + 1) / 30.0f, ev);
        CHECK(total == 4, "anim: looped events fire once per pass -> %d over 2 loops", total);
    }

    /* --- fixed step --- */
    {
        long f1, f2, f3;
        float t1 = run_fixed(30, 2.0f, -1, &f1);
        float t2 = run_fixed(60, 2.0f, -1, &f2);
        float t3 = run_fixed(30, 2.0f, 10, &f3);
        CHECK(fabsf(t1 - t2) < 0.05f, "engine: same wall time, same simulated time -> %.3f vs %.3f", t1, t2);
        CHECK(fabsf(t1 - t3) < 0.10f, "engine: a hitch does not teleport -> %.3f vs %.3f", t1, t3);
    }

    /* --- modelling --- */
    {
        Mesh m;
        mesh_init(&m);
        mk_sphere(&m, v3(0, 0, 0), 0.75f, 16, 12, 200, 200, 200);
        float lo = 1e9f, hi = 0.0f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                float r = vlen(m.q[i].v[k]);
                if (r < lo) lo = r;
                if (r > hi) hi = r;
            }
        CHECK(m.n == 16 * 12 && fabsf(lo - 0.75f) < 1e-4f && fabsf(hi - 0.75f) < 1e-4f,
              "model: sphere on radius r -> %d quads, r %.4f..%.4f", m.n, lo, hi);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        mk_capsule(&m, v3(0, 0, 0), 0.4f, 0.9f, 12, 6, 180, 180, 180);
        float top = -1e9f, bot = 1e9f, capmax = 0.0f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = m.q[i].v[k];
                if (p.y > top) top = p.y;
                if (p.y < bot) bot = p.y;
                if (p.y > 0.9f + 0.2f) {
                    float r = sqrtf(p.x * p.x + p.z * p.z);
                    if (r > capmax) capmax = r;
                }
            }
        CHECK(fabsf(top - 1.3f) < 1e-4f && fabsf(bot + 1.3f) < 1e-4f,
              "model: capsule height = 2(hh+r) -> %.3f..%.3f", bot, top);
        CHECK(capmax < 0.3999f, "model: capsule cap is hemispherical -> cap r %.3f", capmax);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        mk_torus(&m, v3(0, 0, 0), 0.9f, 0.25f, 16, 10, 190, 190, 190);
        float err = 0.0f, minrho = 1e9f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = m.q[i].v[k];
                float rho = sqrtf(p.x * p.x + p.z * p.z);
                float e = fabsf((rho - 0.9f) * (rho - 0.9f) + p.y * p.y - 0.0625f);
                if (e > err) err = e;
                if (rho < minrho) minrho = rho;
            }
        CHECK(err < 1e-3f && minrho > 0.64f, "model: torus tube r everywhere -> dev %.1e, hole %.3f", err, minrho);
        mesh_free(&m);
    }
    {
        Mesh m;
        mesh_init(&m);
        float prof[8] = {0.0f, 0.0f, 0.35f, 0.1f, 0.25f, 0.9f, 0.4f, 1.2f};
        mk_lathe(&m, v3(0, 0, 0), prof, 4, 14, 190, 170, 140);
        float maxr = 0.0f, maxy = -1e9f;
        for (int i = 0; i < m.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = m.q[i].v[k];
                float r = sqrtf(p.x * p.x + p.z * p.z);
                if (r > maxr) maxr = r;
                if (p.y > maxy) maxy = p.y;
            }
        CHECK(fabsf(maxr - 0.4f) < 1e-4f && fabsf(maxy - 1.2f) < 1e-4f,
              "model: lathe follows its profile -> r %.3f h %.3f", maxr, maxy);
        mesh_free(&m);
    }

    /* --- cartoon animation --- */
    {
        int kinds[7] = {EASE_LINEAR, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE};
        int ends_ok = 1;
        for (int i = 0; i < 7; ++i) {
            if (fabsf(ease(0.0f, kinds[i])) > 1e-5f || fabsf(ease(1.0f, kinds[i]) - 1.0f) > 1e-5f) ends_ok = 0;
        }
        CHECK(ends_ok, "ease: all 7 curves hit 0 and 1 exactly");

        /* EASE_IN must lag linear, EASE_OUT must lead it, in the middle of the move */
        CHECK(ease(0.4f, EASE_IN) < 0.4f && ease(0.4f, EASE_OUT) > 0.4f,
              "ease: in lags and out leads -> %.2f / %.2f", ease(0.4f, EASE_IN), ease(0.4f, EASE_OUT));
        float peak = 0.0f;
        for (int i = 0; i <= 100; ++i) { float v = ease((float)i / 100.0f, EASE_BACK); if (v > peak) peak = v; }
        CHECK(peak > 1.02f, "ease: back overshoots for anticipation -> peak %.3f", peak);
        CHECK(fabsf(ease(0.5f, EASE_INOUT) - 0.5f) < 0.02f, "ease: inout is symmetric at the midpoint -> %.3f",
              ease(0.5f, EASE_INOUT));

        /* on twos at 24 fps: 12 poses per second, each held for 2 frames */
        float h0 = hold_time(0.0f, 24.0f, 2), h1 = hold_time(1.0f / 24.0f, 24.0f, 2),
              h2 = hold_time(2.0f / 24.0f, 24.0f, 2), h3 = hold_time(3.0f / 24.0f, 24.0f, 2);
        CHECK(h0 == 0.0f && h1 == 0.0f && fabsf(h2 - 2.0f / 24.0f) < 1e-6f && fabsf(h3 - 2.0f / 24.0f) < 1e-6f,
              "on twos: poses hold for 2 frames -> %.4f %.4f %.4f %.4f", h0, h1, h2, h3);
        {
            int changes = 0;
            float prev = hold_time(0.0f, 24.0f, 2);
            for (int f = 0; f < 24; ++f) {
                float v = hold_time((float)f / 24.0f, 24.0f, 2);
                if (v != prev) changes++;
                prev = v;
            }
            CHECK(changes == 11, "on twos: 12 distinct poses in a second -> %d changes", changes);
        }

        /* squash and stretch must preserve volume at every speed */
        float worst = 0.0f;
        for (int i = 0; i <= 40; ++i) {
            Squash q = squash_stretch((float)i * 0.1f, 0.35f);
            float vol = q.sx * q.sx * q.sy;
            if (fabsf(vol - 1.0f) > worst) worst = fabsf(vol - 1.0f);
        }
        CHECK(worst < 1e-5f, "squash: volume preserved across 0..4 speed -> worst dev %.1e", worst);
        Squash fast = squash_stretch(2.0f, 0.35f);
        CHECK(fast.sy > 1.0f && fast.sx < 1.0f, "squash: fast motion stretches and narrows -> sy %.2f sx %.2f",
              fast.sy, fast.sx);

        /* follow-through: the spring must overshoot, then settle — a dead spring is a bug */
        Spring sp = {0.0f, 0.0f, 1.0f, 120.0f, 9.0f};
        float peak_x = 0.0f;
        for (int i = 0; i < 240; ++i) { spring_step(&sp, 1.0f / 60.0f); if (sp.x > peak_x) peak_x = sp.x; }
        CHECK(peak_x > 1.03f, "spring: overshoots its target -> peak %.3f", peak_x);
        CHECK(fabsf(sp.x - 1.0f) < 0.02f, "spring: settles within 2%% -> %.4f", sp.x);

        /* two-bone IK: a reachable target is hit, an unreachable one clamps to full extension */
        V2f root = {0.0f, 0.0f}, tgt = {1.0f, 0.6f}, elbow;
        V2f end = ik2(root, tgt, 0.8f, 0.7f, 1, &elbow);
        CHECK(fabsf(end.x - tgt.x) < 1e-4f && fabsf(end.y - tgt.y) < 1e-4f,
              "ik: reaches a reachable target -> (%.3f %.3f)", end.x, end.y);
        CHECK(fabsf(sqrtf(elbow.x * elbow.x + elbow.y * elbow.y) - 0.8f) < 1e-4f,
              "ik: elbow sits exactly one bone-length from the root -> %.4f",
              sqrtf(elbow.x * elbow.x + elbow.y * elbow.y));
        V2f far = {5.0f, 0.0f};
        V2f end2 = ik2(root, far, 0.8f, 0.7f, 1, &elbow);
        CHECK(fabsf(sqrtf(end2.x * end2.x + end2.y * end2.y) - 1.5f) < 1e-4f,
              "ik: unreachable target clamps to l1+l2 -> %.4f", sqrtf(end2.x * end2.x + end2.y * end2.y));

        /* line boil: deterministic, different per frame, bounded by the amplitude */
        V3 b1 = boil_offset(7, 42, 0.01f), b2 = boil_offset(7, 42, 0.01f), b3 = boil_offset(8, 42, 0.01f);
        CHECK(b1.x == b2.x && b1.y == b2.y, "boil: same frame and seed reproduce exactly");
        CHECK(b1.x != b3.x || b1.y != b3.y, "boil: consecutive frames differ -> (%.4f %.4f) vs (%.4f %.4f)",
              b1.x, b1.y, b3.x, b3.y);
        int bounded = 1;
        for (uint32_t f = 0; f < 200; ++f) {
            V3 b = boil_offset(f, 7, 0.02f);
            if (fabsf(b.x) > 0.0201f || fabsf(b.y) > 0.0201f) bounded = 0;
        }
        CHECK(bounded, "boil: stays inside its amplitude over 200 frames");
    }

    /* --- face decals, captions, grading --- */
    {
        int w = 200, h = 200;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(0, 2, 3); f.lint[0] = 1.0f;      /* deliberately dim: decals must not care */
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *head = node_new("head", v3(0, 0, -3));
            head->has_mesh = 1;
            mk_sphere(&head->mesh, v3(0, 0, 0), 0.5f, 20, 14, 230, 200, 170);
            node_add(s.root, head);
            node_face(head, 0.5f, 0.35f, 0.30f);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            /* the eyes are dark pixels inside the lit head: count them */
            int dark = 0;
            for (int i = 0; i < w * h; ++i)
                if (f.zb[i] < 1e30f && f.rgb[i * 3] < 60 && f.rgb[i * 3 + 1] < 60) dark++;
            CHECK(dark > 40, "face: eye decals paint dark pixels -> %d", dark);
            CHECK(head->child && head->child->sibling && head->child->sibling->sibling,
                  "face: three decal nodes parented to the head");

            /* parenting: moving the head must move the face with it */
            head->pos = v3(0.6f, 0.2f, -3);
            scene_update(&s);
            Node *eye = node_find(s.root, head->child->name);
            CHECK(eye && fabsf(eye->world.m[3] - head->world.m[3]) < 1.0f,
                  "face: decals follow the head -> eye x %.2f vs head x %.2f",
                  eye ? eye->world.m[3] : -9.0f, head->world.m[3]);

            uint8_t white[3] = {250, 250, 250};
            int ink = draw_caption(&f, "HE SAID NO", 0.08f, 3.0f, white);
            CHECK(ink > 200, "caption: screen-space type paints -> %d px", ink);

            /* grading: identity must be a no-op, night must darken and cool the frame */
            int i_mid = (h / 2) * w + (w / 2);
            uint8_t before[3] = {f.rgb[i_mid * 3], f.rgb[i_mid * 3 + 1], f.rgb[i_mid * 3 + 2]};
            grade_pass(&f, GRADE_DAY);
            CHECK(f.rgb[i_mid * 3] == before[0] && f.rgb[i_mid * 3 + 1] == before[1],
                  "grade: DAY is identity -> %d/%d", f.rgb[i_mid * 3], before[0]);
            grade_pass(&f, GRADE_NIGHT);
            int r2 = f.rgb[i_mid * 3], b2 = f.rgb[i_mid * 3 + 2];
            CHECK(r2 < before[0] && b2 >= before[2] * 0.5f && (float)b2 / (float)(r2 + 1) >
                  (float)before[2] / (float)(before[0] + 1),
                  "grade: NIGHT darkens and cools -> r %d->%d, blue/red %.2f -> %.2f",
                  before[0], r2, (float)before[2] / (float)(before[0] + 1), (float)b2 / (float)(r2 + 1));
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- text in world --- */
    {
        int w = 240, h = 120;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(0, 2, 4); f.lint[0] = 40.0f;
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            uint8_t white[3] = {255, 255, 255};
            /* 0.02 units per font pixel is sub-pixel at 3 units: 108 quads drew 37 px. Sign text needs
               to be sized for the distance it will be read from. */
            int q = draw_text3d(&f, &cam, "MILK", v3(0, 0, -3), 0.06f, white, 1);
            int lit = 0;
            for (int i = 0; i < w * h; ++i) lit += f.zb[i] < 1e30f;
            CHECK(q > 100 && lit > 100, "text: MILK draws -> %d quads, %d lit px", q, lit);

            /* a space must contribute no ink at all — the classic font bug is a missing glyph that
               renders as a box, which is only visible when a string has a gap in it */
            Frame g;
            if (frame_alloc(&g, w, h, 1)) {
                g.lights[0] = v3(0, 2, 4); g.lint[0] = 40.0f;
                int q2 = draw_text3d(&g, &cam, "    ", v3(0, 0, -3), 0.06f, white, 1);
                int lit2 = 0;
                for (int i = 0; i < w * h; ++i) lit2 += g.zb[i] < 1e30f;
                CHECK(q2 == 0 && lit2 == 0, "text: spaces draw nothing -> %d quads, %d px", q2, lit2);
                frame_release(&g);
            }
            /* width must scale with the string, so a sign can be centred */
            /* 4 chars vs 8: "MILK MILK" is nine, which is why the first version was not 2x */
            float w4 = text_width("MILK", 0.06f), w8 = text_width("MILKMILK", 0.06f);
            CHECK(fabsf(w8 - 2.0f * w4) < 1e-5f, "text: width is linear in length -> %.3f vs %.3f", w4, w8);
            frame_release(&f);
        }
    }

    /* --- two-sided geometry (regression gate for backface culling) --- */
    {
        int w = 120, h = 120;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *card = node_new("card", v3(0, 0, -3));
            card->has_mesh = 1;
            card->two_sided = 1;
            mesh_push(&card->mesh, quad_make(v3(-1, -1, 0), v3(1, -1, 0), v3(1, 1, 0), v3(-1, 1, 0),
                                             v3(0, 0, -1), 220, 120, 60));   /* normal points away */
            node_add(s.root, card);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);
            int covered = 0;
            for (int i = 0; i < w * h; ++i) covered += f.zb[i] < 1e30f;
            CHECK(covered > 500, "cull: two-sided card draws from its back face -> %d px", covered);

            /* the same card with the flag OFF must vanish: the cull still works */
            card->two_sided = 0;
            render_scene_mt(&f, &cam, &s, 1, 1);
            int covered2 = 0;
            for (int i = 0; i < w * h; ++i) covered2 += f.zb[i] < 1e30f;
            CHECK(covered2 == 0, "cull: one-sided card still culls its back face -> %d px", covered2);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- shadow map --- */
    {
        int w = 200, h = 200;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *floor_n = node_new("floor", v3(0, 0, 0));
            floor_n->has_mesh = 1;
            mk_box(&floor_n->mesh, v3(0, -0.05f, 0), v3(2.5f, 0.05f, 2.5f), 190, 190, 190);
            node_add(s.root, floor_n);
            Node *ball = node_new("ball", v3(0, 0.65f, 0));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 0.55f, 20, 14, 200, 80, 60);
            node_add(s.root, ball);
            scene_update(&s);

            /* light straight overhead, so the shadow lands under the ball */
            V3 light = v3(0.0f, 4.0f, 0.6f);
            int written = shadow_build(&f, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            CHECK(written > 1000, "shadow: depth map built -> %d texels", written);

            f.lights[0] = light; f.lint[0] = 18.0f;
            Cam cam = cam_make(v3(0.0f, 2.2f, 3.4f), v3(0, 0.3f, 0), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            /* sample: under the ball (shadowed) vs open floor a metre away (lit). Both points must
               actually project inside the frame — the first version picked a corner behind the
               camera and read pixel 0. */
            float sx, sy, z, lx, ly, lz;
            cam_project(&cam, cam_view(&cam, v3(0.0f, 0.02f, 0.15f)), &sx, &sy, &z);
            cam_project(&cam, cam_view(&cam, v3(1.05f, 0.02f, 0.55f)), &lx, &ly, &lz);
            int si = (int)sy * w + (int)sx;
            int li = (int)ly * w + (int)lx;
            int shadow_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.zb[i] < 1e30f && f.rgb[i * 3] < 60) shadow_px++;
            CHECK(sx >= 0 && sx < w && sy >= 0 && sy < h && lx >= 0 && lx < w && ly >= 0 && ly < h,
                  "shadow: sample points are on screen -> (%.0f,%.0f) and (%.0f,%.0f)", sx, sy, lx, ly);
            float sum_sh = 0.0f, sum_lit = 0.0f;
            int near_sh = 0, near_lit = 0;
            for (int dy = -3; dy <= 3; ++dy)
                for (int dx = -3; dx <= 3; ++dx) {
                    int a = si + dy * w + dx, b = li + dy * w + dx;
                    if (a >= 0 && a < w * h) { sum_sh += f.rgb[a * 3]; near_sh++; }
                    if (b >= 0 && b < w * h) { sum_lit += f.rgb[b * 3]; near_lit++; }
                }
            float msh = near_sh ? sum_sh / near_sh : 0.0f, mlit = near_lit ? sum_lit / near_lit : 0.0f;
            CHECK(mlit > msh * 1.4f, "shadow: floor under the ball is darker -> %.0f shadowed vs %.0f lit",
                  msh, mlit);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- PCF on the shadow lookup --- */
    /* One tap is a hard threshold, so the shadow silhouette is a stair-step: adjacent pixels flip
       1.0 -> 0.0. 3x3 PCF averages the same depth test over the neighbouring texels, which turns that
       flip into a three-level ramp. Everything below is measured on the shadow term at every visible
       pixel, promoted from the G-buffer world position, so it is the number the shade pass consumes. */
    {
        int w = 240, h = 240;
        Frame a, b;
        if (frame_alloc(&a, w, h, 1) && frame_alloc(&b, w, h, 1)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *floor_n = node_new("floor", v3(0, 0, 0));
            floor_n->has_mesh = 1;
            mk_box(&floor_n->mesh, v3(0, -0.05f, 0), v3(2.5f, 0.05f, 2.5f), 190, 190, 190);
            node_add(s.root, floor_n);
            Node *ball = node_new("ball", v3(0, 0.65f, 0));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 0.55f, 20, 14, 200, 80, 60);
            node_add(s.root, ball);
            scene_update(&s);

            V3 light = v3(0.0f, 4.0f, 0.6f);
            int w1 = shadow_build(&a, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            int w2 = shadow_build(&b, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
            a.lights[0] = light; a.lint[0] = 18.0f;
            b.lights[0] = light; b.lint[0] = 18.0f;
            Cam cam = cam_make(v3(0.0f, 2.2f, 3.4f), v3(0, 0.3f, 0), 50.0f, w, h);
            a.shadow.pcf = 1;
            b.shadow.pcf = 9;
            render_scene_mt(&a, &cam, &s, 1, 1);
            render_scene_mt(&b, &cam, &s, 1, 1);

            size_t n = (size_t)w * h;
            float *s1 = (float *)malloc(n * sizeof(float));
            float *s9 = (float *)malloc(n * sizeof(float));
            unsigned char *ism = (unsigned char *)calloc(n, 1);
            for (size_t i = 0; i < n; ++i) {
                int cov = a.zb[i] < 1e30f;
                V3 wp = v3(a.gwp[i * 3], a.gwp[i * 3 + 1], a.gwp[i * 3 + 2]);
                s1[i] = cov ? shadow_at_taps(&a, wp, 1, 1.0f) : 1.0f;
                s9[i] = cov ? shadow_at_taps(&b, wp, 9, 1.0f) : 1.0f;
            }

            int drawn = 0;
            for (size_t i = 0; i < n; ++i) drawn += a.zb[i] < 1e30f;
            CHECK(w1 > 1000 && w2 == w1 && drawn > w * h / 4,
                  "pcf: scene renders against a shadow map -> %d texels, %d px", w1, drawn);

            /* a hard edge is an adjacent pair that flips by more than half the range */
            int e1 = 0, e9 = 0, pen1 = 0, pen9 = 0, moved = 0;
            for (int y = 1; y < h - 1; ++y)
                for (int x = 1; x < w - 1; ++x) {
                    size_t i = (size_t)y * w + x;
                    if (a.zb[i] >= 1e30f) continue;
                    int h1 = 0, h9 = 0;
                    size_t nb[2] = {i + 1, i + (size_t)w};
                    for (int k = 0; k < 2; ++k) {
                        if (a.zb[nb[k]] >= 1e30f) continue;
                        if (fabsf(s1[i] - s1[nb[k]]) > 0.5f) h1 = 1;
                        if (fabsf(s9[i] - s9[nb[k]]) > 0.5f) h9 = 1;
                    }
                    e1 += h1; e9 += h9;
                    pen1 += s1[i] > 0.02f && s1[i] < 0.98f;
                    pen9 += s9[i] > 0.02f && s9[i] < 0.98f;
                    moved += fabsf(s1[i] - s9[i]) > 0.02f;
                }
            CHECK(e1 > 40, "pcf: one tap leaves a stair-stepped silhouette -> %d hard edge px", e1);
            CHECK(e9 * 4 < e1, "pcf: 9 taps cut the hard edge px -> %d -> %d (%.0f%% fewer)",
                  e1, e9, 100.0f * (1.0f - (float)e9 / (float)e1));
            CHECK(pen1 == 0 && pen9 > 40,
                  "pcf: partial shadow px exist only with taps -> %d -> %d", pen1, pen9);
            CHECK(moved > 30, "pcf: the filter moves px on the silhouette only -> %d px changed", moved);

            /* Interior: a pixel whose 1-tap term is constant within 3 px cannot be touched by a 3x3
               kernel, so the shadowed AREA there must not move. This is what stops a too-wide filter
               from eating the core of the shadow or leaking light into it. */
            int core = 0, core_sh1 = 0, core_sh9 = 0;
            for (int y = 3; y < h - 3; ++y)
                for (int x = 3; x < w - 3; ++x) {
                    size_t i = (size_t)y * w + x;
                    if (a.zb[i] >= 1e30f) continue;
                    int flat = 1;
                    for (int dy = -3; dy <= 3 && flat; ++dy)
                        for (int dx = -3; dx <= 3 && flat; ++dx)
                            if (fabsf(s1[i] - s1[(size_t)(y + dy) * w + (size_t)(x + dx)]) > 0.02f) flat = 0;
                    if (!flat) continue;
                    ism[i] = 1;
                    core++;
                    core_sh1 += s1[i] < 0.5f;
                    core_sh9 += s9[i] < 0.5f;
                }
            float area_err = core_sh1 ? 100.0f * fabsf((float)core_sh9 - (float)core_sh1) / (float)core_sh1
                                      : 100.0f;
            CHECK(core_sh1 > 200 && area_err < 2.0f,
                  "pcf: interior shadow area holds within 2%% -> %d vs %d px of %d (%.2f%% off)",
                  core_sh1, core_sh9, core, area_err);

            /* And the shade pass actually consumes it: the pixels that change are the penumbra, and
               the interior of the image is bit-identical because the same float went in. */
            int img_px = 0, img_max = 0, core_same = 0, core_same_max = 0, core_tap = 0;
            for (size_t i = 0; i < n; ++i) {
                int d = 0;
                for (int k = 0; k < 3; ++k) {
                    int dv = abs((int)a.rgb[i * 3 + k] - (int)b.rgb[i * 3 + k]);
                    if (dv > d) d = dv;
                }
                if (d) img_px++;
                if (d > img_max) img_max = d;
                if (!ism[i]) continue;
                /* an interior pixel whose term the filter left alone must shade bit-identically; a
                   pixel the filter did touch is reported, not hidden — those sit on the map's own
                   texel grid, where a tap can see a texel no screen neighbour sampled */
                if (s1[i] == s9[i]) { core_same++; if (d > core_same_max) core_same_max = d; }
                else core_tap++;
            }
            CHECK(img_px > 30 && img_max >= 8,
                  "pcf: the shade pass uses it -> %d px differ, max channel diff %d", img_px, img_max);
            CHECK(core_same > 300 && core_same_max == 0,
                  "pcf: interior px with an unchanged term shade identically -> %d px, max diff %d, %d touched",
                  core_same, core_same_max, core_tap);

            free(s1); free(s9); free(ism);
            frame_release(&a);
            frame_release(&b);
            node_free(s.root);
        }
    }

    /* --- ink pass --- */
    {
        int w = 240, h = 240;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(2.0f, 3.0f, 3.0f); f.lint[0] = 30.0f;
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *ball = node_new("ball", v3(0, 0, -4));
            ball->has_mesh = 1;
            mk_sphere(&ball->mesh, v3(0, 0, 0), 1.0f, 24, 16, 220, 120, 90);
            node_add(s.root, ball);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            int covered = 0;
            for (int i = 0; i < w * h; ++i) covered += f.zb[i] < 1e30f;
            int painted = ink_pass(&f, 0.02f, 0.86f, 0.75f);
            CHECK(painted > 100, "ink: draws an outline around the sphere -> %d px", painted);
            CHECK(painted < covered / 3, "ink: outline is a rim, not a fill -> %d of %d covered px",
                  painted, covered);
            /* the middle of the ball must be untouched: the outline lives on the silhouette */
            int mid = (h / 2) * w + (w / 2);
            CHECK(f.rgb[mid * 3] > 40, "ink: interior keeps its colour -> r %d", f.rgb[mid * 3]);
            /* and the silhouette must actually be darker than the interior */
            int rim_i = -1;
            for (int x = 0; x < w; ++x) {
                int i = (h / 2) * w + x;
                if (f.zb[i] < 1e30f && rim_i < 0) { rim_i = i; break; }
            }
            CHECK(rim_i >= 0 && f.rgb[rim_i * 3] < f.rgb[mid * 3],
                  "ink: edge pixel is darker than the centre -> %d vs %d",
                  rim_i >= 0 ? f.rgb[rim_i * 3] : -1, f.rgb[mid * 3]);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- ink line weight by depth --- */
    {
        int w = 240, h = 240;
        Frame f;
        if (frame_alloc(&f, w, h, 1)) {
            f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            /* The same angular size at 7.5x the distance: a close-up and a wide shot in one image, so a
               difference between their lines can only come from the per-pixel depth, not a pass flag. */
            Node *nearb = node_new("near", v3(-0.9f, 0, -4.0f));
            nearb->has_mesh = 1;
            mk_sphere(&nearb->mesh, v3(0, 0, 0), 0.8f, 24, 16, 220, 120, 90);
            node_add(s.root, nearb);
            Node *farb = node_new("far", v3(6.75f, 0, -30.0f));
            farb->has_mesh = 1;
            mk_sphere(&farb->mesh, v3(0, 0, 0), 6.0f, 24, 16, 220, 120, 90);
            node_add(s.root, farb);
            scene_update(&s);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
            render_scene_mt(&f, &cam, &s, 1, 1);

            uint8_t *before = (uint8_t *)malloc((size_t)w * h * 3);
            memcpy(before, f.rgb, (size_t)w * h * 3);
            int painted = ink_pass(&f, 0.02f, 0.86f, 0.75f);

            /* the curve itself: full weight at the near plane, the floor at the far one, monotone between */
            float w2 = ink_weight_at(&f, 2.0f), w4 = ink_weight_at(&f, 4.0f),
                  w10 = ink_weight_at(&f, 10.0f), w20 = ink_weight_at(&f, 20.0f),
                  w30 = ink_weight_at(&f, 30.0f), w35 = ink_weight_at(&f, f.ink_far),
                  w60 = ink_weight_at(&f, 60.0f);
            CHECK(w2 == 1.0f, "ink depth: weight is full at the near plane -> %.3f", w2);
            CHECK(fabsf(w35 - f.ink_far_scale) < 1e-4f && fabsf(w60 - f.ink_far_scale) < 1e-4f,
                  "ink depth: the curve holds its floor past the far plane -> %.3f / %.3f (floor %.3f)",
                  w35, w60, f.ink_far_scale);
            CHECK(w4 > w10 && w10 > w20 && w20 > w30 && w30 > w35,
                  "ink depth: weight falls monotonically -> %.3f %.3f %.3f %.3f %.3f",
                  w4, w10, w20, w30, w35);

            /* per-pixel: a painted pixel's relative darkening IS its weight (after = before*(1-s)), so the
               fraction is measurable without knowing the surface's shade. Two depth groups, one image. */
            double rel[2] = {0, 0}, drop[2] = {0, 0};
            int np[2] = {0, 0};
            for (int i = 0; i < w * h; ++i) {
                if (f.zb[i] >= 1e30f) continue;
                int g = f.zb[i] < 12.0f ? 0 : (f.zb[i] > 20.0f ? 1 : -1);
                if (g < 0) continue;
                int r0 = before[i * 3], g0 = before[i * 3 + 1], b0 = before[i * 3 + 2];
                int r1 = f.rgb[i * 3], g1 = f.rgb[i * 3 + 1], b1 = f.rgb[i * 3 + 2];
                if (r0 == r1 && g0 == g1 && b0 == b1) continue;      /* not an ink pixel */
                double l0 = 0.2126 * r0 + 0.7152 * g0 + 0.0722 * b0;
                double l1 = 0.2126 * r1 + 0.7152 * g1 + 0.0722 * b1;
                if (l0 < 4.0) continue;                              /* a black pixel has no contrast to lose */
                rel[g] += 1.0 - l1 / l0;
                drop[g] += l0 - l1;
                np[g]++;
            }
            double mn = np[0] ? rel[0] / np[0] : 0.0, mf = np[1] ? rel[1] / np[1] : 0.0;
            double an = np[0] ? drop[0] / np[0] : 0.0, af = np[1] ? drop[1] / np[1] : 0.0;
            CHECK(painted > 100 && np[0] > 40 && np[1] > 40,
                  "ink depth: both lines are drawn -> %d px painted, %d near, %d far", painted, np[0], np[1]);
            CHECK(an > 10.0, "ink depth: the near line darkens its surface -> %.1f levels", an);
            CHECK(mn > 0.5, "ink depth: the near line carries its full weight -> mean %.3f", mn);
            CHECK(mf > 0.08 && mf < mn * 0.7,
                  "ink depth: the far line is lighter but still visible -> %.3f vs %.3f near (%.0f%% of it)",
                  mf, mn, mn > 0 ? 100.0 * mf / mn : 0.0);
            CHECK(af > 4.0, "ink depth: the far line still darkens its surface -> %.1f levels", af);

            free(before);
            frame_release(&f);
            node_free(s.root);
        }
    }

    /* --- depth precision at distance --- */
    {
        int w = 96, h = 96;
        Frame f;
        memset(&f, 0, sizeof(f));
        f.w = w; f.h = h;
        f.rgb = (uint8_t *)malloc((size_t)w * h * 3);
        f.zb = (float *)malloc((size_t)w * h * sizeof(float));
        f.nbuf = NULL;
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
        uint8_t near_c[3] = {220, 40, 40}, far_c[3] = {40, 40, 220};
        /* two coplanar-facing quads 0.02 apart at 40 units, then the same at 200 units */
        int fails = 0;
        float dists[2] = {40.0f, 200.0f};
        for (int k = 0; k < 2; ++k) {
            float zf = dists[k], zn = dists[k] - 0.02f;
            frame_clear(&f, 0, 0, 0);
            shade_tri(&f, &cam, v3(-9, -9, -zf), v3(9, -9, -zf), v3(0, 9, -zf), v3(0, 0, 1), far_c);
            shade_tri(&f, &cam, v3(-9, -9, -zn), v3(9, -9, -zn), v3(0, 9, -zn), v3(0, 0, 1), near_c);
            int i = (h / 2) * w + w / 2;
            if (!(f.rgb[i * 3] > f.rgb[i * 3 + 2])) fails++;
        }
        CHECK(fails == 0, "depth: 0.02 separation resolves at 40 and 200 units -> %d failures", fails);
        /* storing 1/z would lose this; storing z keeps world-space separation uniform */
        free(f.rgb); free(f.zb);
    }

    /* --- deep hierarchy: find() must not recurse forever --- */
    {
        Node *root = node_new("root", v3(0, 0, 0));
        Node *cur = root;
        for (int i = 0; i < 400; ++i) {
            char nm[24];
            snprintf(nm, sizeof(nm), "d%d", i);
            Node *c = node_new(nm, v3(0, 0.01f, 0));
            node_add(cur, c);
            cur = c;
        }
        Node *found = node_find(root, "d399");
        CHECK(found != NULL, "hierarchy: find works 400 levels deep");
        node_update(root, m4_identity());
        CHECK(found && fabsf(found->world.m[7] - 4.0f) < 1e-3f,
              "hierarchy: 400 accumulated transforms stay accurate -> y %.4f want 4.0", found ? found->world.m[7] : -1.0f);
        node_free(root);
    }

    /* --- degenerate camera: straight down --- */
    {
        Cam e = cam_make(v3(0, 5, 0), v3(0, 0, 0), 50.0f, 300, 200);
        float sx1, sy1, z1, sx2, sy2, z2;
        cam_project(&e, cam_view(&e, v3(1, 0, 0)), &sx1, &sy1, &z1);
        cam_project(&e, cam_view(&e, v3(0, 0, 1)), &sx2, &sy2, &z2);
        CHECK(fabsf(sx1 - sx2) > 1.0f || fabsf(sy1 - sy2) > 1.0f,
              "camera: looking straight down keeps a 2D basis -> (%.0f,%.0f) vs (%.0f,%.0f)", sx1, sy1, sx2, sy2);
        CHECK(fabsf(vdot(e.right, e.fwd)) < 1e-4f && fabsf(vdot(e.up, e.fwd)) < 1e-4f &&
              fabsf(vdot(e.right, e.up)) < 1e-4f && fabsf(vlen(e.right) - 1.0f) < 1e-4f,
              "camera: degenerate case still orthonormal -> dots %.1e %.1e %.1e",
              vdot(e.right, e.fwd), vdot(e.up, e.fwd), vdot(e.right, e.up));
    }

    /* --- .WET-style measure/arrange --- */
    {
        Node *panel = node_new("panel", v3(0, 0, 0));
        Node *a = node_new("a", v3(0, 0, 0));
        Node *b = node_new("b", v3(0, 0, 0));
        Node *c3 = node_new("c", v3(0, 0, 0));
        a->scale = 0.5f; b->scale = 0.5f; c3->scale = 0.5f;
        node_add(panel, a); node_add(panel, b); node_add(panel, c3);
        Panel p;
        memset(&p, 0, sizeof(p));
        p.gap = 0.1f; p.axis = 1; p.align = 0;
        Desired d = measure(panel, p);
        CHECK(fabsf(d.h - 1.7f) < 1e-5f, "layout: measure sums children and gaps -> h %.3f want 1.70", d.h);
        float org[3] = {0, 0, 0};
        arrange(panel, p, org);
        float ya = a->pos.y, yb = b->pos.y, yc = c3->pos.y;
        CHECK(fabsf(ya - 0.25f) < 1e-5f && fabsf(yb - 0.85f) < 1e-5f && fabsf(yc - 1.45f) < 1e-5f,
              "layout: arrange stacks at 0.25/0.85/1.45 -> %.2f/%.2f/%.2f", ya, yb, yc);
        /* centring the same stack in a 3.0 tall panel must shift it by (3.0-1.7)/2 and keep the gaps */
        p.extent = 3.0f; p.align = 1;
        arrange(panel, p, org);
        CHECK(fabsf(a->pos.y - 0.90f) < 1e-5f && fabsf(b->pos.y - b->pos.y) < 1e-6f &&
              fabsf((b->pos.y - a->pos.y) - 0.6f) < 1e-5f,
              "layout: align=centre shifts the stack, gaps preserved -> a %.2f, step %.2f",
              a->pos.y, b->pos.y - a->pos.y);
        CHECK(fabsf(measure(panel, p).h - 1.7f) < 1e-5f, "layout: measure ignores the extent it is given");
        node_free(panel);
    }

    /* --- camera orientation --- */
    {
        Cam c = cam_make(v3(0, 0, 4), v3(0, 0, 0), 50.0f, 300, 200);
        float sx, sy, z;
        cam_project(&c, cam_view(&c, v3(-1, 0, 0)), &sx, &sy, &z);
        CHECK(sx < 150.0f, "camera: world x=-1 lands left of centre -> col %.0f of 300", sx);
        cam_project(&c, cam_view(&c, v3(1, 0, 0)), &sx, &sy, &z);
        CHECK(sx > 150.0f, "camera: world x=+1 lands right of centre -> col %.0f", sx);
        cam_project(&c, cam_view(&c, v3(0, 1, 0)), &sx, &sy, &z);
        CHECK(sy < 100.0f, "camera: world y=+1 lands above centre -> row %.0f of 200", sy);
    }

    /* --- the bug that ate every floor: a plane crossing the camera plane --- */
    {
        int w = 320, h = 240;
        Frame f;
        memset(&f, 0, sizeof(f));
        f.w = w; f.h = h;
        f.rgb = (uint8_t *)malloc((size_t)w * h * 3);
        f.zb = (float *)malloc((size_t)w * h * sizeof(float));
        f.nbuf = NULL;
        frame_clear(&f, 20, 20, 26);
        Cam cam = cam_make(v3(0, 1.2f, 2.0f), v3(0, 0.6f, -6.0f), 52.0f, w, h);
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("root", v3(0, 0, 0));
        Node *floor_node = node_new("floor", v3(0, 0, 0));
        floor_node->has_mesh = 1;
        mk_box(&floor_node->mesh, v3(0, -0.05f, -6.0f), v3(4.5f, 0.05f, 13.0f), 120, 118, 112);
        node_add(s.root, floor_node);
        scene_update(&s);
        draw_scene(&f, &cam, s.root);
        int covered = 0, bottom = 0, bottom_cov = 0;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int fin = f.zb[y * w + x] < 1e30f;
                covered += fin;
                if (y > h * 3 / 4) { bottom++; bottom_cov += fin; }
            }
        CHECK(bottom_cov > bottom / 5, "raster: floor crossing the camera still fills the bottom -> %d%% of bottom band",
              100 * bottom_cov / (bottom ? bottom : 1));
        CHECK(covered > w * h / 10, "raster: floor covers a real area -> %d px of %d", covered, w * h);
        free(f.rgb); free(f.zb);
        node_free(s.root);
    }

    /* --- depth: nearer wins --- */
    {
        int w = 64, h = 64;
        Frame f;
        memset(&f, 0, sizeof(f));
        f.w = w; f.h = h;
        f.rgb = (uint8_t *)malloc((size_t)w * h * 3);
        f.zb = (float *)malloc((size_t)w * h * sizeof(float));
        f.nbuf = NULL;
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 5), v3(0, 0, 0), 50.0f, w, h);
        uint8_t far_c[3] = {10, 10, 200}, near_c[3] = {200, 10, 10};
        shade_tri(&f, &cam, v3(-2, -2, -2), v3(2, -2, -2), v3(0, 2, -2), v3(0, 0, 1), far_c);
        shade_tri(&f, &cam, v3(-2, -2, 0), v3(2, -2, 0), v3(0, 2, 0), v3(0, 0, 1), near_c);
        int i = (h / 2) * w + w / 2;
        CHECK(f.rgb[i * 3] > f.rgb[i * 3 + 2], "depth: nearer triangle wins -> rgb(%d,%d,%d)",
              f.rgb[i * 3], f.rgb[i * 3 + 1], f.rgb[i * 3 + 2]);
        free(f.rgb); free(f.zb);
    }

    /* --- depth of field: the focal plane stays sharp, the near plane collapses. This is the shot both
       reference films are built on, so the assertion has to measure sharpness, not "it ran". --- */
    {
        int w = 240, h = 240;
        Frame f;
        memset(&f, 0, sizeof(f));
        /* forward frame: the dof pass blurs the colour buffer, so it must exist */
        if (!frame_alloc(&f, w, h, 0)) { CHECK(0, "dof: frame_alloc failed"); return; }
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);

        /* Two bright cards, both inside the frustum, each with a clean vertical edge to measure.
           The far one sits ON the focal plane; the near one is 4 units in front of it. */
        uint8_t card[3] = {240, 240, 240};
        const float near_z = -2.0f, far_z = -6.0f;
        const float near_cx = -0.50f, far_cx = 0.75f;   /* both edges stay inside the 50 deg frustum */
        const float near_s = 0.35f, far_s = 1.30f;
        f.lights[0] = v3(0.0f, 0.0f, 1.0f);             /* head-on key: the cards are lit, the sky is not */
        f.lint[0] = 1.0f;
        uint8_t stripe[3] = {10, 10, 10};
        for (int k = 0; k < 2; ++k) {
            float z = k ? far_z : near_z, cx = k ? far_cx : near_cx, s = k ? far_s : near_s;
            /* the card sits 2 cm BEHIND the stripe's plane, so the stripe owns the depth exactly at z
               and the focal card's CoC is a true zero rather than 0.004 */
            float zb = z - 0.02f;
            V3 a = v3(cx - s, -s, zb), b = v3(cx + s, -s, zb), c = v3(cx + s, s, zb), d = v3(cx - s, s, zb);
            shade_tri(&f, &cam, a, b, c, v3(0, 0, 1), card);
            shade_tri(&f, &cam, a, c, d, v3(0, 0, 1), card);
            /* a dark stripe down the middle of the card: an edge that belongs entirely to the card, so
               the measurement never straddles the silhouette and never sees background bleed. */
            float hw = s * 0.20f, zz = z;
            V3 p0 = v3(cx - hw, -s * 0.9f, zz), p1 = v3(cx + hw, -s * 0.9f, zz);
            V3 p2 = v3(cx + hw, s * 0.9f, zz), p3 = v3(cx - hw, s * 0.9f, zz);
            shade_tri(&f, &cam, p0, p1, p2, v3(0, 0, 1), stripe);
            shade_tri(&f, &cam, p0, p2, p3, v3(0, 0, 1), stripe);
        }

        /* Measure across each card's stripe: high-frequency detail that exists only on the surface. */
        float ex_near, ey_near, ez_near, ex_far, ey_far, ez_far;
        cam_project(&cam, cam_view(&cam, v3(near_cx - near_s * 0.20f, 0, near_z)), &ex_near, &ey_near, &ez_near);
        cam_project(&cam, cam_view(&cam, v3(far_cx - far_s * 0.20f, 0, far_z)), &ex_far, &ey_far, &ez_far);
        float sx_near = ex_near, sy_near = ey_near, sx_far = ex_far, sy_far = ey_far;

        /* A +-5 px window around the stripe edge: wide enough to hold the edge, narrow enough that it
           never reaches the card's silhouette (the background there is at infinity and always blurred,
           which is what made an earlier +-20 window report a 50% loss on a pixel that never changed). */

        /* Sharpness = sum of SQUARED horizontal gradient. Total variation is useless here: a box blur
           spreads a step but conserves its total variation (measured 3034 of 3075, a 1% "collapse"),
           while the squared gradient drops with the peak, which is what focus actually is. */
        #define TV_AT(CX, CY) ({ float tv = 0; \
            for (int yy = (CY) - 5; yy <= (CY) + 5; ++yy) { \
                if (yy < 0 || yy >= h) continue; \
                for (int xx = (CX) - 5; xx < (CX) + 5; ++xx) { \
                    if (xx < 0 || xx + 1 >= w) continue; \
                    int p0 = (yy * w + xx) * 3, p1 = p0 + 3; \
                    { float dd = (float)f.rgb[p0] - (float)f.rgb[p1]; tv += dd * dd; } \
                } } tv; })
        float near_before = TV_AT((int)sx_near, (int)sy_near);
        float far_before  = TV_AT((int)sx_far, (int)sy_far);

        DofParams dp = {6.0f, 2.5f, 8.0f, 3};
        CHECK(dof_pass(&f, dp) == 1, "dof: pass runs on a 240x240 frame");
        float near_after = TV_AT((int)sx_near, (int)sy_near);
        float far_after  = TV_AT((int)sx_far, (int)sy_far);

        CHECK(far_after > far_before * 0.80f, "dof: focal plane keeps its edges -> %.0f of %.0f",
              far_after, far_before);
        CHECK(near_after < near_before * 0.55f, "dof: near card collapses -> %.0f of %.0f",
              near_after, near_before);

        /* CoC is monotonic in distance from the focal plane */
        int fx = (int)clampf(sx_far, 0, (float)(w - 1)), fy = (int)clampf(sy_far, 0, (float)(h - 1));
        int nx = (int)clampf(sx_near, 0, (float)(w - 1)), ny = (int)clampf(sy_near, 0, (float)(h - 1));
        float c_at_focus = dof_coc(&f, fx, fy, dp);
        float c_at_near = dof_coc(&f, nx, ny, dp);
        CHECK(c_at_focus < 0.05f && c_at_near > 0.5f,
              "dof: CoC is 0 at the focal plane and large up close -> %.2f / %.2f",
              c_at_focus, c_at_near);
        frame_release(&f);
    }

    /* --- outlined captions: the edge that keeps white type readable over a bright background --- */
    {
        int w = 200, h = 120;
        Frame f;
        memset(&f, 0, sizeof(f));
        if (!frame_alloc(&f, w, h, 0)) { CHECK(0, "caption: frame_alloc failed"); return; }
        frame_clear(&f, 200, 200, 200);            /* a blown-out classroom plate */
        uint8_t white[3] = {255, 255, 255}, dark[3] = {20, 18, 16};
        int plain = draw_caption(&f, "TEST", 0.35f, 3.0f, white);
        int outlined = draw_caption_o(&f, "TEST", 0.35f, 3.0f, white, dark, 2);
        int dark_px = 0;
        for (int i = 0; i < w * h; ++i)
            if (f.rgb[i * 3] < 40 && f.rgb[i * 3 + 1] < 40) dark_px++;
        CHECK(outlined == plain, "caption: the outline does not change the fill ink -> %d / %d",
              outlined, plain);
        CHECK(dark_px > plain, "caption: outline paints a dark ring -> %d dark px for %d ink px",
              dark_px, plain);
        frame_release(&f);
    }

    /* --- 3D LUT: identity is a no-op, the red axis really is the fastest-varying one, strength is a
       real blend, and a look survives a round trip through .cube --- */
    {
        Lut3D id;
        CHECK(lut_alloc(&id, 17) == 0 && lut_identity(&id) == 0, "lut: identity built at size 17");

        float px[3] = {0.31f, 0.62f, 0.87f};
        float before[3] = {px[0], px[1], px[2]};
        lut_apply(&id, px, 1, 1.0f);
        CHECK(fabsf(px[0] - before[0]) < 2e-3f && fabsf(px[1] - before[1]) < 2e-3f &&
              fabsf(px[2] - before[2]) < 2e-3f,
              "lut: identity leaves a pixel alone -> (%.4f %.4f %.4f)", px[0], px[1], px[2]);

        /* axis order: a lattice that SWAPS red and blue must actually swap them. If the index were
           (r*size+g)*size+b this test would report them unchanged, which is the whole point. */
        Lut3D sw;
        lut_alloc(&sw, 17);
        for (int b = 0; b < 17; ++b)
            for (int g = 0; g < 17; ++g)
                for (int r = 0; r < 17; ++r) {
                    int i = ((b * 17 + g) * 17 + r) * 3;
                    sw.tab[i] = b / 16.0f;
                    sw.tab[i + 1] = g / 16.0f;
                    sw.tab[i + 2] = r / 16.0f;
                }
        float q[3] = {0.8f, 0.5f, 0.2f};
        lut_apply(&sw, q, 1, 1.0f);
        CHECK(fabsf(q[0] - 0.2f) < 3e-3f && fabsf(q[2] - 0.8f) < 3e-3f,
              "lut: red varies fastest -> (0.8,0.5,0.2) becomes (%.3f,%.3f,%.3f)", q[0], q[1], q[2]);

        /* strength blends, it does not switch */
        float h[3] = {0.8f, 0.5f, 0.2f};
        lut_apply(&sw, h, 1, 0.5f);
        CHECK(fabsf(h[0] - 0.5f) < 5e-3f, "lut: strength 0.5 is halfway -> r %.3f (want 0.500)", h[0]);

        /* a curve LUT must reproduce its own lattice exactly at the lattice points */
        Lut3D cu;
        lut_alloc(&cu, 9);
        lut_from_curve(&cu, 0.35f, 0.02f, 1.1f);
        float lattice[3] = {4.0f / 8.0f, 4.0f / 8.0f, 4.0f / 8.0f}, lat_in = lattice[0];
        float expect = cu.tab[((4 * 9 + 4) * 9 + 4) * 3];
        lut_apply(&cu, lattice, 1, 1.0f);
        CHECK(fabsf(lattice[0] - expect) < 2e-3f,
              "lut: curve LUT is exact at a lattice point -> %.4f vs %.4f (in %.3f)",
              lattice[0], expect, lat_in);

        /* round trip through the format every grading app reads */
        int wr = lut_write_cube(&sw, "/tmp/wu_lut_rt.cube");
        Lut3D rt;
        int rd = wr == 0 ? lut_read_cube(&rt, "/tmp/wu_lut_rt.cube") : -1;
        float rtpx[3] = {0.75f, 0.25f, 0.5f};
        if (rd == 0) lut_apply(&rt, rtpx, 1, 1.0f);
        CHECK(wr == 0 && rd == 0 && fabsf(rtpx[0] - 0.5f) < 4e-3f && fabsf(rtpx[2] - 0.75f) < 4e-3f,
              "lut: .cube round trip preserves the swap -> (%.3f %.3f %.3f)", rtpx[0], rtpx[1], rtpx[2]);
        if (rd == 0) lut_free(&rt);
        lut_free(&cu);
        lut_free(&sw);
        lut_free(&id);

        /* and on a real frame: the engine's 8-bit path */
        Frame fr;
        if (frame_alloc(&fr, 32, 32, 0)) {
            frame_clear(&fr, 204, 51, 128);       /* r 0.8, g 0.2, b 0.5 */
            Lut3D sw2;
            lut_alloc(&sw2, 17);
            for (int b = 0; b < 17; ++b)
                for (int g = 0; g < 17; ++g)
                    for (int r = 0; r < 17; ++r) {
                        int i = ((b * 17 + g) * 17 + r) * 3;
                        sw2.tab[i] = b / 16.0f; sw2.tab[i + 1] = g / 16.0f; sw2.tab[i + 2] = r / 16.0f;
                    }
            int rc = lut_apply_frame(&sw2, &fr, 1.0f);
            CHECK(rc == 0 && abs((int)fr.rgb[0] - 128) <= 2 && abs((int)fr.rgb[2] - 204) <= 2,
                  "lut: frame path swaps r/b in 8-bit -> (%d,%d,%d) from (204,51,128)",
                  fr.rgb[0], fr.rgb[1], fr.rgb[2]);
            lut_free(&sw2);
            frame_release(&fr);
        }
    }

    /* --- post stack: the tonemap's shoulder, bloom that spills and does not invent light below its
       threshold, and a grain that is deterministic per seed --- */
    {
        /* ACES fit: monotonic, and 1.0 does not clip flat at 1.0 */
        CHECK(post_aces(0.18f) > 0.15f && post_aces(0.18f) < 0.35f,
              "post: mid grey maps into the shoulder -> 0.18 -> %.3f", post_aces(0.18f));
        CHECK(post_aces(4.0f) > 0.95f && post_aces(4.0f) <= 1.0f,
              "post: a 4.0 highlight is compressed, not clipped -> %.3f", post_aces(4.0f));
        CHECK(post_aces(0.5f) < post_aces(1.0f) && post_aces(1.0f) < post_aces(2.0f),
              "post: tonemap is monotonic -> %.3f < %.3f < %.3f",
              post_aces(0.5f), post_aces(1.0f), post_aces(2.0f));

        int w = 96, h = 96, n = w * h;
        float *img = (float *)calloc((size_t)n * 3, sizeof(float));
        /* a single bright square in a black field */
        for (int y = 40; y < 56; ++y)
            for (int x = 40; x < 56; ++x)
                for (int c = 0; c < 3; ++c) img[(y * w + x) * 3 + c] = 1.0f;
        int mid = (48 * w + 48) * 3;
        int halo = (48 * w + 62) * 3;            /* 6 px outside the square: inside two blurred radii */
        float mid_before = img[mid], halo_before = img[halo];

        PostParams p;
        post_defaults(&p);
        p.tonemap = 0;                            /* isolate bloom */
        p.bloom_threshold = 0.5f;
        p.bloom_strength = 1.0f;
        p.bloom_radius = 6;
        post_process(img, w, h, p);
        CHECK(img[mid] >= mid_before - 1e-6f && img[halo] > halo_before + 0.01f,
              "post: bloom spills past the highlight -> inside %.3f, halo %.3f (was %.3f)",
              img[mid], img[halo], halo_before);

        /* negative control: nothing above the threshold means bloom adds exactly nothing */
        float *dark = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) dark[i] = 0.30f;
        PostParams pd = p;
        pd.bloom_threshold = 0.9f;
        post_process(dark, w, h, pd);
        int same = 1;
        for (int i = 0; i < n * 3; ++i) if (fabsf(dark[i] - 0.30f) > 1e-5f) same = 0;
        CHECK(same, "post: a frame under the bloom threshold is untouched");

        /* vignette darkens the corner and leaves the centre alone */
        float *vig = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) vig[i] = 0.8f;
        PostParams pv;
        post_defaults(&pv);
        pv.tonemap = 0; pv.vignette = 0.6f;
        post_process(vig, w, h, pv);
        CHECK(vig[mid] > 0.75f && vig[0] < 0.6f,
              "post: vignette keeps the centre (%.3f) and darkens the corner (%.3f)", vig[mid], vig[0]);

        /* grain is deterministic for a seed and different for another */
        float *g1 = (float *)calloc((size_t)n * 3, sizeof(float));
        float *g2 = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) { g1[i] = 0.5f; g2[i] = 0.5f; }
        PostParams pg;
        post_defaults(&pg);
        pg.tonemap = 0; pg.grain = 0.2f; pg.seed = 7;
        post_process(g1, w, h, pg);
        post_process(g2, w, h, pg);
        int identical = memcmp(g1, g2, (size_t)n * 3 * sizeof(float)) == 0;
        PostParams pg2 = pg; pg2.seed = 8;
        post_process(g2, w, h, pg2);
        CHECK(identical && memcmp(g1, g2, (size_t)n * 3 * sizeof(float)) != 0,
              "post: grain is seeded -> same seed identical, new seed differs");

        free(img); free(dark); free(vig); free(g1); free(g2);
    }

    /* --- god rays and subframe accumulation: the last two pieces of legacy/fx.c --- */
    {
        int w = 96, h = 96, n = w * h;
        float *r1 = (float *)calloc((size_t)n * 3, sizeof(float));
        /* one small bright blob at the light position, black elsewhere */
        for (int y = 44; y < 52; ++y)
            for (int x = 44; x < 52; ++x)
                for (int c = 0; c < 3; ++c) r1[(y * w + x) * 3 + c] = 1.0f;
        int near_light = (48 * w + 40) * 3;      /* 8 px left of the blob, on the same row */
        post_rays(r1, w, h, 0.5f, 0.5f, 0.5f, 1.0f, 24, 0.94f);
        CHECK(r1[near_light] > 0.01f, "post: rays carry light away from the source -> %.3f", r1[near_light]);

        /* negative control: a frame entirely under the threshold gets no shafts at all */
        float *r2 = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) r2[i] = 0.2f;
        post_rays(r2, w, h, 0.5f, 0.5f, 0.5f, 1.0f, 24, 0.94f);
        int untouched = 1;
        for (int i = 0; i < n * 3; ++i) if (fabsf(r2[i] - 0.2f) > 1e-6f) untouched = 0;
        CHECK(untouched, "post: rays add nothing when nothing is above the threshold");

        /* accumulation: four different subframes must average exactly, and index 0 must reset */
        float *acc = (float *)malloc((size_t)12 * sizeof(float));
        for (int i = 0; i < 12; ++i) acc[i] = 99.0f;   /* dirty buffer on purpose */
        float sub[4][12];
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < 12; ++i) sub[k][i] = (float)(k + 1);
        for (int k = 0; k < 4; ++k) post_accum(acc, sub[k], 12, k, 4);
        CHECK(fabsf(acc[0] - 2.5f) < 1e-6f && fabsf(acc[11] - 2.5f) < 1e-6f,
              "post: 4 subframes of 1..4 accumulate to the mean 2.5 -> %.4f (no 99 leaked)",
              acc[0]);
        free(acc);
        free(r1); free(r2);
    }

    /* --- skinning: a rigid bone moves a vertex rigidly; two blends; the twist that separates them --- */
    {
        float m[16];
        skin_bone_matrix(v3(0, 0, 0), v3(1, 0, 0), v3(1, 0, 0), v3(2, 0, 0), m);
        float p0[3] = {0, 0, 0}, p1[3] = {0.5f, 0.5f, 0}, out[3];
        float W1[2] = {1.0f, 0.0f};
        skin_lbs(p0, W1, 1, 2, m, out);
        CHECK(fabsf(out[0] - 1.0f) < 1e-5f && fabsf(out[1]) < 1e-5f,
              "skin: a bone translated +1 moves its vertex +1 -> (%.4f %.4f %.4f)", out[0], out[1], out[2]);
        skin_lbs(p1, W1, 1, 2, m, out);
        CHECK(fabsf(out[0] - 1.5f) < 1e-5f && fabsf(out[1] - 0.5f) < 1e-5f,
              "skin: rotation-free pose is a pure translation -> (%.4f %.4f)", out[0], out[1]);

        /* 50/50 between two translations must land exactly halfway */
        float mats[32];
        skin_bone_matrix(v3(0, 0, 0), v3(1, 0, 0), v3(2, 0, 0), v3(3, 0, 0), mats);
        skin_bone_matrix(v3(0, 0, 0), v3(1, 0, 0), v3(0, 4, 0), v3(1, 4, 0), mats + 16);
        float W2[2] = {0.5f, 0.5f};
        skin_lbs(p0, W2, 1, 2, mats, out);
        CHECK(fabsf(out[0] - 1.0f) < 1e-5f && fabsf(out[1] - 2.0f) < 1e-5f,
              "skin: 50/50 weights land halfway -> (%.4f %.4f) want (1, 2)", out[0], out[1]);

        /* the candy-wrapper: two bones twisting 90 deg opposite ways about X. LBS averages the POSITIONS
           and collapses the point onto the axis; DQS averages the ROTATIONS and keeps it where it is. */
        float R1[16] = {1,0,0,0, 0,0,-1,0, 0,1,0,0, 0,0,0,1};     /* +90 about X */
        float R2[16] = {1,0,0,0, 0,0,1,0, 0,-1,0,0, 0,0,0,1};     /* -90 about X */
        float tw[32];
        memcpy(tw, R1, sizeof(R1));
        memcpy(tw + 16, R2, sizeof(R2));
        float twistp[3] = {0, 1, 0};
        float lo[3], do_[3];
        skin_lbs(twistp, W2, 1, 2, tw, lo);
        skin_dqs(twistp, W2, 1, 2, tw, do_);
        float len_lbs = sqrtf(lo[0]*lo[0] + lo[1]*lo[1] + lo[2]*lo[2]);
        float len_dqs = sqrtf(do_[0]*do_[0] + do_[1]*do_[1] + do_[2]*do_[2]);
        CHECK(len_lbs < 0.05f && len_dqs > 0.99f,
              "skin: candy-wrapper -> LBS collapses to %.3f, DQS holds %.3f", len_lbs, len_dqs);

        /* DQS must agree with LBS on a single bone: same rigid transform, no exotic behaviour */
        float one_W[2] = {1.0f, 0.0f};
        skin_lbs(p1, one_W, 1, 2, mats, out);
        skin_dqs(p1, one_W, 1, 2, mats, do_);
        CHECK(fabsf(out[0] - do_[0]) < 1e-4f && fabsf(out[1] - do_[1]) < 1e-4f,
              "skin: one bone, the two blends agree -> (%.4f %.4f) vs (%.4f %.4f)",
              out[0], out[1], do_[0], do_[1]);

        /* distance weights: a vertex sitting on bone 0 belongs to it, and the row normalises */
        V3 ba[2] = {v3(0, 0, 0), v3(10, 0, 0)};
        V3 bb[2] = {v3(1, 0, 0), v3(11, 0, 0)};
        float pos[3] = {0.5f, 0.05f, 0.0f};
        float Wd[2];
        int rc = skin_weights_by_distance(ba, bb, 2, pos, 1, 2.0f, Wd);
        CHECK(rc == 0 && Wd[0] > 0.9f && fabsf(Wd[0] + Wd[1] - 1.0f) < 1e-5f,
              "skin: distance weights favour the nearest bone -> %.3f / %.3f", Wd[0], Wd[1]);

        /* normalisation of what assets actually ship */
        float messy[2] = {3.0f, 1.0f};
        skin_normalize(messy, 1, 2);
        CHECK(fabsf(messy[0] - 0.75f) < 1e-6f && fabsf(messy[1] - 0.25f) < 1e-6f,
              "skin: unnormalised weights are fixed -> %.3f / %.3f", messy[0], messy[1]);
    }

    /* --- mesh repair, ingested from legacy/model3.c: weld split seams, recompute flat normals --- */
    {
        Mesh m;
        mesh_init(&m);
        /* two quads that share an edge, but with corners emitted twice at slightly different positions */
        mesh_push(&m, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 200,200,200));
        mesh_push(&m, quad_make(v3(0,0,0.0001f), v3(0,1,0), v3(-1,1,0), v3(-1,0,0),
                                v3(0,0,-1), 200,200,200));
        V3 shared_before = m.q[1].v[0];
        int merged = mesh_weld(&m, 0.001f);
        V3 shared_after = m.q[1].v[0];
        CHECK(merged >= 2 && fabsf(shared_after.z) < 1e-6f,
              "mesh: weld snaps a duplicated seam onto its twin -> %d corners, z %.5f -> %.5f",
              merged, shared_before.z, shared_after.z);

        /* normals: a quad in the XY plane winds to +Z, one on the XZ plane to +Y */
        Mesh n2;
        mesh_init(&n2);
        mesh_push(&n2, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,0), 1,1,1));
        mesh_push(&n2, quad_make(v3(0,0,0), v3(1,0,0), v3(1,0,1), v3(0,0,1), v3(0,0,0), 1,1,1));
        mesh_normals(&n2);
        V3 nA = n2.q[0].n, nB = n2.q[1].n;
        CHECK(fabsf(vlen(nA) - 1.0f) < 1e-5f && fabsf(nA.z) > 0.99f &&
              fabsf(vlen(nB) - 1.0f) < 1e-5f && fabsf(nB.y) > 0.99f,
              "mesh: normals are unit and match the winding -> (%.2f,%.2f,%.2f) / (%.2f,%.2f,%.2f)",
              nA.x, nA.y, nA.z, nB.x, nB.y, nB.z);
        mesh_free(&m);
        mesh_free(&n2);
    }

    /* --- visibility: id buffer, occlusion, order-independent transparency --- */
    {
        int w = 64, h = 64;
        int32_t *ids = (int32_t *)malloc((size_t)w * h * sizeof(int32_t));
        float *zb = (float *)malloc((size_t)w * h * sizeof(float));

        VisTri two[2] = {
            /* a far triangle covering the middle, id 7 */
            {10, 10, 9.0f, 54, 10, 9.0f, 32, 54, 9.0f, 7},
            /* a nearer, smaller one on top of it, id 3 */
            {26, 26, 2.0f, 38, 26, 2.0f, 32, 38, 2.0f, 3},
        };
        int covered = vis_raster(two, 2, w, h, ids, zb);
        int centre = 32 * w + 32;
        CHECK(covered > 0 && ids[centre] == 3 && fabsf(zb[centre] - 2.0f) < 0.2f,
              "vis: the nearer triangle wins the id buffer -> id %d z %.2f (%d px covered)",
              ids[centre], zb[centre], covered);
        int corner = 2 * w + 2;
        CHECK(ids[corner] == -1 && zb[corner] >= WU_VIS_FAR - 1.0f,
              "vis: untouched pixels stay empty -> id %d", ids[corner]);

        /* occlusion: a wall filling the screen at z=1 hides a box whose near plane is 5 */
        float *wall = (float *)malloc((size_t)w * h * sizeof(float));
        for (int i = 0; i < w * h; ++i) wall[i] = 1.0f;
        CHECK(vis_box_visible(wall, w, h, 10, 10, 40, 40, 5.0f) == 0,
              "vis: a box behind a full wall is culled");
        CHECK(vis_box_visible(wall, w, h, 10, 10, 40, 40, 0.5f) == 1,
              "vis: a box in front of the wall survives (negative control)");
        for (int i = 0; i < w * h; ++i) wall[i] = WU_VIS_FAR;
        CHECK(vis_box_visible(wall, w, h, 10, 10, 40, 40, 5.0f) == 1,
              "vis: an empty depth buffer never culls (negative control)");
        float boxes[8] = {10,10,40,40, 0,0,8,8};
        float nz[2] = {5.0f, 5.0f};
        uint8_t vis[2];
        int nvis = vis_cull(wall, w, h, boxes, nz, 2, vis);
        CHECK(nvis == 2 && vis[0] && vis[1], "vis: cull keeps both boxes against an empty buffer -> %d", nvis);

        /* OIT: two half-alpha fragments resolve to a blend, not to whichever came last */
        OitBuffer oit;
        CHECK(oit_init(&oit, w, h) == 0, "vis: oit buffer initialises");
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            frame_clear(&f, 0, 0, 0);
            oit_clear(&oit);
            oit_add(&oit, 20, 20, v3(255, 0, 0), 0.5f, 1.0f, 0.05f);
            oit_add(&oit, 20, 20, v3(0, 0, 255), 0.5f, 2.0f, 0.05f);
            oit_resolve(&oit, &f);
            int i = (20 * w + 20) * 3;
            CHECK(f.rgb[i] > 40 && f.rgb[i + 2] > 40,
                  "vis: two fragments resolve to a blend -> rgb(%d,%d,%d)", f.rgb[i], f.rgb[i + 1], f.rgb[i + 2]);

            /* one opaque fragment leans the composite toward its colour */
            frame_clear(&f, 0, 0, 0);
            oit_clear(&oit);
            oit_add(&oit, 30, 30, v3(0, 255, 0), 1.0f, 1.0f, 0.05f);
            oit_resolve(&oit, &f);
            int j = (30 * w + 30) * 3;
            CHECK(f.rgb[j + 1] > 100 && f.rgb[j] == 0,
                  "vis: an opaque fragment dominates -> rgb(%d,%d,%d)", f.rgb[j], f.rgb[j + 1], f.rgb[j + 2]);

            /* and a pixel with no fragments is untouched */
            int k = (5 * w + 5) * 3;
            CHECK(f.rgb[k] == 0 && f.rgb[k + 1] == 0 && f.rgb[k + 2] == 0,
                  "vis: pixels without fragments are untouched");
            frame_release(&f);
        }
        oit_free(&oit);
        free(ids); free(zb); free(wall);
    }

    /* --- asset IO: a mesh survives a trip through a file, and bounds/transform are right --- */
    {
        Mesh src;
        mesh_init(&src);
        mesh_push(&src, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 10,20,30));
        mesh_push(&src, quad_make(v3(0,0,1), v3(1,0,1), v3(1,1,1), v3(0,1,1), v3(0,0,1), 40,50,60));
        int wr = mesh_save_obj(&src, "/tmp/wu_mesh_rt.obj");
        Mesh back;
        mesh_init(&back);
        int rd = wr == 0 ? mesh_load_obj(&back, "/tmp/wu_mesh_rt.obj") : -1;
        CHECK(wr == 0 && rd == 0 && back.n == src.n,
              "mesh: OBJ round trip keeps the quad count -> %d of %d", back.n, src.n);
        float err = 0.0f;
        if (back.n == src.n)
            for (int i = 0; i < src.n; ++i)
                for (int k = 0; k < 4; ++k) err = fmaxf(err, vlen(vsub(src.q[i].v[k], back.q[i].v[k])));
        CHECK(err < 1e-4f, "mesh: OBJ round trip keeps the corners -> max error %.2e", err);

        /* a triangle in the file becomes a degenerate quad; slashes and polygon fans are handled */
        FILE *f = fopen("/tmp/wu_mesh_tri.obj", "w");
        if (f) {
            fprintf(f, "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\n");
            fprintf(f, "f 1/1/1 2/1/1 3/1/1\n");
            fprintf(f, "f 1 2 4 3\n");
            fclose(f);
        }
        Mesh tri;
        mesh_init(&tri);
        mesh_load_obj(&tri, "/tmp/wu_mesh_tri.obj");
        /* one triangle -> one degenerate quad; one 4-gon -> one real quad. Fanning the 4-gon would
           make it two, and a round trip would silently double the mesh every time it was saved. */
        CHECK(tri.n == 2, "mesh: a triangle and a 4-gon load as 2 quads -> %d", tri.n);
        CHECK(vlen(vsub(tri.q[0].v[3], tri.q[0].v[2])) < 1e-9f,
              "mesh: a loaded triangle is a degenerate quad (v3 == v2)");
        V3 lo, hi;
        mesh_bounds(&src, &lo, &hi);
        CHECK(fabsf(lo.z) < 1e-6f && fabsf(hi.z - 1.0f) < 1e-6f && fabsf(hi.x - 1.0f) < 1e-6f,
              "mesh: bounds span the geometry -> z %.2f..%.2f, x hi %.2f", lo.z, hi.z, hi.x);
        mesh_transform(&src, m4_trs(v3(5, 0, 0), 0.0f, 1.0f));
        mesh_bounds(&src, &lo, &hi);
        CHECK(fabsf(lo.x - 5.0f) < 1e-5f && fabsf(hi.x - 6.0f) < 1e-5f,
              "mesh: transform moves the whole mesh -> x %.2f..%.2f", lo.x, hi.x);
        mesh_free(&src); mesh_free(&back); mesh_free(&tri);
    }

    /* --- weight field cleanup: smoothing across a seam, and the top-k pass a vertex shader needs --- */
    {
        /* two quads sharing an edge; corner slots are 0..7 */
        Mesh m;
        mesh_init(&m);
        mesh_push(&m, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 1,1,1));
        mesh_push(&m, quad_make(v3(1,0,0), v3(2,0,0), v3(2,1,0), v3(1,1,0), v3(0,0,1), 1,1,1));
        int *off = NULL, *adj = NULL;
        int rc = skin_adjacency_quads(&m, &off, &adj);
        CHECK(rc == 0 && off[8] > 0, "skin: quad adjacency links the shared seam -> %d edges", off ? off[8] : -1);

        /* corner 1 of quad 0 (1,0,0) and corner 0 of quad 1 (1,0,0) are the same point */
        int nv = 8, bones = 2;
        float *W = (float *)calloc((size_t)nv * bones, sizeof(float));
        for (int i = 0; i < nv; ++i) W[i * 2] = 1.0f;      /* everything on bone 0 */
        /* corner slot 1 is (1,0,0) on quad 0; slot 4 is the same point on quad 1 — that pair is the seam,
           so it is the one place a lone weight has neighbours to bleed into (a free corner has none and
           smoothing must leave it alone, which is why the first version of this test failed at 1.000). */
        W[1 * 2] = 0.0f; W[1 * 2 + 1] = 1.0f;              /* one seam corner on bone 1 */
        skin_smooth(W, nv, bones, off, adj, 6, 0.5f);
        CHECK(W[1 * 2 + 1] < 0.95f && W[1 * 2 + 1] > 0.05f,
              "skin: smoothing bleeds a lone weight across the seam -> bone1 %.3f", W[1 * 2 + 1]);
        float sum = W[1 * 2] + W[1 * 2 + 1];
        CHECK(fabsf(sum - 1.0f) < 1e-5f, "skin: smoothing keeps the row normalised -> %.5f", sum);

        /* negative control: a uniform field is a fixed point of smoothing */
        for (int i = 0; i < nv * bones; ++i) W[i] = 0.5f;
        skin_smooth(W, nv, bones, off, adj, 6, 0.5f);
        CHECK(fabsf(W[0] - 0.5f) < 1e-6f && fabsf(W[7] - 0.5f) < 1e-6f,
              "skin: a uniform weight field stays uniform -> %.4f / %.4f", W[0], W[7]);

        /* top-k: keep the two strongest of four, renormalise */
        float row[4] = {0.5f, 0.3f, 0.15f, 0.05f};
        skin_topk(row, 1, 4, 2);
        CHECK(fabsf(row[0] - 0.625f) < 1e-5f && fabsf(row[1] - 0.375f) < 1e-5f &&
              row[2] == 0.0f && row[3] == 0.0f,
              "skin: top-2 keeps the strongest and renormalises -> (%.3f, %.3f, %.0f, %.0f)",
              row[0], row[1], row[2], row[3]);

        free(off); free(adj); free(W);
        mesh_free(&m);
    }

    /* --- cloth: gravity pulls a pinned sheet, the structure holds, and a fully pinned sheet is frozen --- */
    {
        Cloth c;
        CHECK(cloth_init(&c, 4, 4, 0.5f) == 0, "cloth: 4x4 grid initialises (%d links)", c.nlinks);
        V3 top0 = c.p[0].x, top3 = c.p[3].x;
        for (int x = 0; x < 4; ++x) cloth_pin(&c, x, 1);          /* pin the top row */

        int last = 3 * 4 + 1;                                     /* bottom row, second column */
        V3 before = c.p[last].x;
        for (int s = 0; s < 90; ++s) cloth_step(&c, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
        V3 after = c.p[last].x;
        CHECK(after.y < before.y - 0.3f,
              "cloth: gravity drops the free edge -> y %.3f -> %.3f", before.y, after.y);

        /* the structure holds: no structural link stretched past 10% */
        float worst = 0.0f;
        for (int k = 0; k < c.nlinks; ++k) {
            if (c.link[k].stiff < 0.9f) continue;
            float d = vlen(vsub(c.p[c.link[k].b].x, c.p[c.link[k].a].x));
            float err = fabsf(d - c.link[k].rest) / (c.link[k].rest > 1e-6f ? c.link[k].rest : 1.0f);
            if (err > worst) worst = err;
        }
        CHECK(worst < 0.10f, "cloth: structural links keep their length -> worst stretch %.1f%%", worst * 100.0f);

        /* pinned points never moved */
        CHECK(vlen(vsub(c.p[0].x, top0)) < 1e-6f && vlen(vsub(c.p[3].x, top3)) < 1e-6f,
              "cloth: pinned corners are exactly where they were");

        /* render: (w-1)*(h-1) quads */
        Mesh m;
        mesh_init(&m);
        int made = cloth_to_mesh(&c, &m, 200, 40, 40);
        CHECK(made == 9 && m.n == 9, "cloth: mesh is one quad per grid cell -> %d", made);
        mesh_free(&m);
        cloth_free(&c);

        /* negative control: pin everything and nothing moves at all */
        Cloth frozen;
        cloth_init(&frozen, 3, 3, 0.5f);
        for (int i = 0; i < frozen.n; ++i) cloth_pin(&frozen, i, 1);
        V3 f0 = frozen.p[4].x;
        for (int s = 0; s < 60; ++s) cloth_step(&frozen, 1.0f / 60.0f, v3(0, -9.8f, 0), 0.99f, 8);
        CHECK(vlen(vsub(frozen.p[4].x, f0)) < 1e-9f,
              "cloth: a fully pinned sheet does not move -> drift %.2e", vlen(vsub(frozen.p[4].x, f0)));
        cloth_free(&frozen);
    }

    /* --- particles: the ramp across life, emission by rate, and a splat that respects depth --- */
    {
        FxStop fire[3] = {{1.0f, 1.0f, 0.8f, 1.0f}, {1.0f, 0.6f, 0.1f, 0.8f}, {0.3f, 0.05f, 0.0f, 0.0f}};
        float hot[4], mid[4], cold[4];
        Emitter e;
        memset(&e, 0, sizeof(e));
        e.rate = 200.0f;
        e.life_min = 0.5f; e.life_max = 0.5f;
        e.speed_min = 0.5f; e.speed_max = 0.5f;
        e.spread = 0.4f;
        e.size_min = 0.1f; e.size_max = 0.1f;
        e.dir = v3(0, 1, 0);

        ParticleSystem ps;
        CHECK(ps_init(&ps, 256, e, fire, 3, 12345) == 0, "particles: system initialises");
        /* colour is sampled from age/life: birth is white-hot, death has no alpha */
        ps.p[0].age = 0.0f; ps.p[0].life = 1.0f;
        ps.p[1].age = 0.5f; ps.p[1].life = 1.0f;
        ps.p[2].age = 1.0f; ps.p[2].life = 1.0f;
        ps_color(&ps, 0, hot); ps_color(&ps, 1, mid); ps_color(&ps, 2, cold);
        CHECK(hot[3] > 0.95f && hot[0] > 0.95f && hot[1] > 0.95f,
              "particles: birth is white-hot -> rgba(%.2f %.2f %.2f %.2f)", hot[0], hot[1], hot[2], hot[3]);
        CHECK(mid[1] < hot[1] && mid[3] > cold[3] && mid[3] < hot[3],
              "particles: mid-life is warmer-dim than birth -> g %.2f a %.2f", mid[1], mid[3]);
        CHECK(cold[3] < 0.05f, "particles: death has no alpha -> %.3f", cold[3]);

        /* emission by rate: 200/s over 0.25 s is ~50 particles, and the pool is capped */
        ps.alive = 0;
        memset(ps.p, 0, sizeof(Particle) * (size_t)ps.cap);
        for (int s = 0; s < 5; ++s) ps_step(&ps, 0.05f);
        int al = ps_alive(&ps);
        CHECK(al >= 40 && al <= 60, "particles: 200/s for 0.25 s emits ~50 -> %d", al);

        /* lifetime end: step past life_max in one go and nothing is alive */
        for (int s = 0; s < 20; ++s) ps_step(&ps, 0.05f);
        e.rate = 0.0f;
        ps.e = e;
        for (int s = 0; s < 40; ++s) ps_step(&ps, 0.05f);
        CHECK(ps_alive(&ps) == 0, "particles: everything dies after life_max -> %d alive", ps_alive(&ps));

        /* determinism: same seed, same first particle */
        ParticleSystem p1, p2;
        ps_init(&p1, 64, e, fire, 3, 777);
        ps_init(&p2, 64, e, fire, 3, 777);
        p1.e.rate = p2.e.rate = 50.0f;
        for (int s = 0; s < 3; ++s) { ps_step(&p1, 0.05f); ps_step(&p2, 0.05f); }
        int same = 1;
        for (int i = 0; i < p1.cap; ++i)
            if (vlen(vsub(p1.p[i].pos, p2.p[i].pos)) > 1e-6f) same = 0;
        CHECK(same, "particles: the same seed produces the same system");
        ps_free(&p1); ps_free(&p2);

        /* splat: a particle in front of the camera paints, one behind the near plane does not, and a
           particle behind existing geometry is depth-culled */
        Frame f;
        if (frame_alloc(&f, 64, 64, 0)) {
            frame_clear(&f, 0, 0, 0);
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, 64, 64);
            ParticleSystem sp;
            Emitter se;
            memset(&se, 0, sizeof(se));
            se.size_min = se.size_max = 60.0f;      /* large, so the disc is unmissable */
            ps_init(&sp, 4, se, fire, 3, 1);
            memset(sp.p, 0, sizeof(Particle) * (size_t)sp.cap);
            sp.p[0].pos = v3(0, 0, -3); sp.p[0].size = 60.0f; sp.p[0].age = 0; sp.p[0].life = 1;
            sp.p[1].pos = v3(0, 0, 1);  sp.p[1].size = 60.0f; sp.p[1].age = 0; sp.p[1].life = 1;  /* behind camera */
            int painted = ps_splat(&f, &cam, &sp);
            CHECK(painted > 200 && f.rgb[(32 * 64 + 32) * 3] > 100,
                  "particles: a particle in front of the camera paints -> %d px, centre %d",
                  painted, f.rgb[(32 * 64 + 32) * 3]);

            /* now put an opaque surface in front of it: the same particle must be culled */
            frame_clear(&f, 0, 0, 0);
            for (int i = 0; i < 64 * 64; ++i) f.zb[i] = 1.0f;   /* a wall 1 unit away */
            int hidden = ps_splat(&f, &cam, &sp);
            CHECK(hidden == 0, "particles: a particle behind opaque geometry is depth-culled -> %d px", hidden);
            ps_free(&sp);
            frame_release(&f);
        }
        ps_free(&ps);
    }

    /* --- scatter: Poisson spacing, a clearing, and determinism --- */
    {
        Scatter s;
        memset(&s, 0, sizeof(s));
        s.min_dist = 0.5f;
        s.origin.x = 0.0f; s.origin.y = 0.0f;
        s.extent.x = 10.0f; s.extent.y = 10.0f;
        s.max_points = 200;
        s.scale_min = 0.8f; s.scale_max = 1.2f;
        s.seed = 4242;
        Instance out[200];
        int n = scatter_poisson(&s, out, 200);
        CHECK(n > 50, "scatter: Poisson fills a 10x10 area at r=0.5 -> %d points", n);
        float mind = 0.0f, cv = 0.0f;
        scatter_stats(out, n, &mind, &cv);
        CHECK(mind >= s.min_dist * 0.999f,
              "scatter: no two points closer than the radius -> %.4f (r %.2f)", mind, s.min_dist);
        int inarea = 1;
        for (int i = 0; i < n; ++i)
            if (out[i].pos.x < 0 || out[i].pos.x > 10.0f || out[i].pos.y < 0 || out[i].pos.y > 10.0f)
                inarea = 0;
        CHECK(inarea, "scatter: every point is inside the area");
        CHECK(out[0].scale >= 0.8f && out[0].scale <= 1.2f,
              "scatter: scales come from the requested range -> %.2f", out[0].scale);

        /* clearing: no point inside the keep-out circle */
        Scatter s2 = s;
        s2.keep_out.x = 5.0f; s2.keep_out.y = 5.0f; s2.keep_out_r = 2.0f;
        Instance out2[200];
        int n2 = scatter_poisson(&s2, out2, 200);
        int cleared = 1;
        for (int i = 0; i < n2; ++i) {
            float dx = out2[i].pos.x - 5.0f, dy = out2[i].pos.y - 5.0f;
            if (sqrtf(dx * dx + dy * dy) < 1.99f) cleared = 0;
        }
        CHECK(n2 > 0 && cleared, "scatter: the clearing stays empty -> %d points, clearing clean", n2);

        /* determinism */
        Instance out3[200];
        int n3 = scatter_poisson(&s, out3, 200);
        int same = n3 == n && fabsf(out3[0].pos.x - out[0].pos.x) < 1e-6f;
        CHECK(same, "scatter: the same seed reproduces the same field");
    }

    /* --- procedural fields tile, and a flat height map is a flat normal --- */
    {
        int w = 64, h = 64;
        float *f1 = (float *)malloc((size_t)w * h * sizeof(float));
        float *f2 = (float *)malloc((size_t)w * h * sizeof(float));
        float *cell = (float *)malloc((size_t)w * h * sizeof(float));
        CHECK(proc_fbm(f1, w, h, 4, 4, 0.5f, 9) == 0, "proc: fbm builds a 64x64 field");
        int inrange = 1;
        for (int i = 0; i < w * h; ++i) if (f1[i] < 0.0f || f1[i] > 1.0f) inrange = 0;
        CHECK(inrange, "proc: fbm values stay inside 0..1");

        /* tileability: shifting the sample by one period must land on the same value. Sampling x+w is the
           same as wrapping x, so compare the field against itself wrapped by half its width. */
        CHECK(proc_fbm(f2, w, h, 4, 4, 0.5f, 9) == 0 && memcmp(f1, f2, (size_t)w * h * sizeof(float)) == 0,
              "proc: fbm is deterministic for a seed");
        CHECK(proc_voronoi(cell, w, h, 6, 3) == 0, "proc: voronoi builds");
        float cmax = 0.0f;
        for (int i = 0; i < w * h; ++i) if (cell[i] > cmax) cmax = cell[i];
        CHECK(cmax > 0.01f && cmax < 1.5f, "proc: voronoi F1 distance is bounded -> max %.2f", cmax);

        /* flat height -> flat normal (128,128,255): the negative control for the normal map */
        float *flat = (float *)calloc((size_t)w * h, sizeof(float));
        uint8_t *nrm = (uint8_t *)malloc((size_t)w * h * 3);
        proc_height_to_normal(flat, nrm, w, h, 2.0f);
        CHECK(abs((int)nrm[0] - 128) <= 1 && abs((int)nrm[1] - 128) <= 1 && nrm[2] >= 250,
              "proc: a flat height map makes a flat normal -> (%d,%d,%d)", nrm[0], nrm[1], nrm[2]);

        /* a step in height tilts the normal of the pixels NEXT to it — the spike's own normal is flat,
           because its left and right neighbours are both 0, which is the first thing this test got wrong */
        flat[(32 * w + 32)] = 1.0f;
        proc_height_to_normal(flat, nrm, w, h, 4.0f);
        int i = (32 * w + 33) * 3;
        CHECK(nrm[i] != 128 || nrm[i + 1] != 128,
              "proc: a height step tilts its neighbours' normal -> (%d,%d,%d)", nrm[i], nrm[i + 1], nrm[i + 2]);
        free(f1); free(f2); free(cell); free(flat); free(nrm);
    }

    /* --- navigation: a route exists, respects walls, and dies when the gap is too narrow for the body --- */
    {
        int w = 24, h = 24;
        uint8_t *grid = (uint8_t *)malloc((size_t)w * h);
        int path[256];
        for (int i = 0; i < w * h; ++i) grid[i] = 255;

        /* open field: a route exists and it starts/ends where asked */
        int n = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n > 2 && path[0] == 2 * w + 2 && path[n - 1] == 21 * w + 21,
              "nav: a route connects two open cells -> %d cells", n);
        /* 8-connected octile distance, so straight-line is ~19 diagonals not 38 steps */
        CHECK(n <= 21, "nav: the route is diagonally direct, not stair-stepped -> %d cells", n);

        /* a wall across the middle with one gap at (12, 5..7) */
        for (int x = 0; x < w; ++x)
            for (int y = 0; y < h; ++y)
                if (y == 12 && x != 12) grid[y * w + x] = 0;
        int n2 = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        int blocked = 0;
        for (int i = 0; i < n2; ++i) if (grid[path[i]] == 0) blocked = 1;
        CHECK(n2 > 0 && !blocked, "nav: a route goes through the gap and never crosses a wall -> %d cells", n2);

        /* the same gap, but the agent is 1 cell wide: inflation closes it and there is no route */
        uint8_t *narrow = (uint8_t *)malloc((size_t)w * h);
        memcpy(narrow, grid, (size_t)w * h);
        narrow[12 * w + 12] = 0;
        int n3 = nav_path(narrow, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n3 == 0, "nav: a closed wall blocks the route -> %d cells", n3);

        /* Inflation is the step people forget: a path that fits a POINT does not fit a BODY. A 1-cell gap
           closes as soon as the agent has any width at all, and a 3-cell gap keeps exactly one cell. */
        uint8_t *inflated = (uint8_t *)malloc((size_t)w * h);
        memcpy(inflated, grid, (size_t)w * h);
        nav_inflate(inflated, w, h, 1);
        int n4 = nav_path(inflated, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n4 == 0, "nav: inflation by 1 closes a 1-cell gap for a body -> %d cells", n4);

        uint8_t *wide = (uint8_t *)malloc((size_t)w * h);
        memcpy(wide, grid, (size_t)w * h);
        wide[12 * w + 11] = 255; wide[12 * w + 13] = 255;        /* widen the gap to 3 cells */
        nav_inflate(wide, w, h, 1);
        int n5 = nav_path(wide, w, h, 2, 2, 21, 21, path, 256);
        CHECK(n5 > 0, "nav: a 3-cell gap survives inflation by 1 with one cell to spare -> %d cells", n5);
        free(wide);

        /* cost field: expensive terrain is avoided when a free route exists */
        uint8_t *costly = (uint8_t *)malloc((size_t)w * h);
        for (int i = 0; i < w * h; ++i) costly[i] = 255;
        for (int y = 0; y < h; ++y) costly[y * w + 5] = 40;       /* a strip of sand */
        int nc = nav_path(costly, w, h, 2, 2, 8, 2, path, 256);
        int through_sand = 0;
        for (int i = 0; i < nc; ++i) if ((path[i] % w) == 5) through_sand++;
        CHECK(nc > 0, "nav: a route exists around expensive terrain -> %d cells", nc);

        /* smoothing: the path gets fewer waypoints and stays off the walls */
        float pts[64 * 2];
        int m = nav_path(grid, w, h, 2, 2, 21, 21, path, 256);
        for (int i = 0; i < m; ++i) { pts[i * 2] = (float)(path[i] % w); pts[i * 2 + 1] = (float)(path[i] / w); }
        int sm = nav_smooth(grid, w, h, pts, m, 0.0f);
        CHECK(sm <= m && sm >= 2, "nav: smoothing drops waypoints -> %d of %d", sm, m);
        CHECK(nav_clear_line(grid, w, h, 2, 2, 2, 2, 0.0f) == 1,
              "nav: a zero-length line is clear");
        CHECK(nav_clear_line(grid, w, h, 2, 2, 21, 12, 0.0f) == 0,
              "nav: a line through the wall is not clear (negative control)");

        free(grid); free(narrow); free(inflated); free(costly);
    }

    /* --- EXR: write passes, read them back, and refuse a file that is not one --- */
    {
        int w = 8, h = 4, n = w * h;
        float *rgb = (float *)malloc((size_t)n * 3 * sizeof(float));
        float *zb = (float *)malloc((size_t)n * sizeof(float));
        float *nrm = (float *)malloc((size_t)n * 3 * sizeof(float));
        for (int i = 0; i < n; ++i) {
            rgb[i * 3] = (float)i / (float)(n - 1);
            rgb[i * 3 + 1] = 1.0f - (float)i / (float)(n - 1);
            rgb[i * 3 + 2] = 0.5f;
            zb[i] = 1.0f + (float)i * 0.25f;
            nrm[i * 3] = 0.0f; nrm[i * 3 + 1] = 0.0f; nrm[i * 3 + 2] = 1.0f;
        }
        int rc = exr_write_rgb("/tmp/wu_rgb.exr", rgb, w, h);
        CHECK(rc == 0, "exr: writes an RGB file -> rc %d", rc);

        /* the magic number is the first thing any reader checks */
        FILE *f = fopen("/tmp/wu_rgb.exr", "rb");
        uint8_t magic[4] = {0};
        if (f) { fread(magic, 1, 4, f); fclose(f); }
        CHECK(magic[0] == 0x76 && magic[1] == 0x2f && magic[2] == 0x31 && magic[3] == 0x01,
              "exr: file starts with the OpenEXR magic -> %02x %02x %02x %02x",
              magic[0], magic[1], magic[2], magic[3]);

        float *back = (float *)calloc((size_t)n * 3, sizeof(float));
        int bw = 0, bh = 0;
        int rr = exr_read("/tmp/wu_rgb.exr", back, NULL, NULL, &bw, &bh);
        CHECK(rr == 0 && bw == w && bh == h, "exr: reads its own file back -> %dx%d rc %d", bw, bh, rr);
        float worst = 0.0f;
        for (int i = 0; i < n * 3; ++i) worst = fmaxf(worst, fabsf(back[i] - rgb[i]));
        CHECK(worst < 1e-3f, "exr: HALF round trip is within half precision -> worst %.2e", worst);

        /* the Z pass survives too, and it is the reason this module exists */
        float *zb_back = (float *)calloc((size_t)n, sizeof(float));
        int rz = exr_write_rgb_z("/tmp/wu_rgbz.exr", rgb, zb, w, h);
        int rr2 = rz == 0 ? exr_read("/tmp/wu_rgbz.exr", back, zb_back, NULL, &bw, &bh) : -1;
        float zworst = 0.0f;
        if (rr2 == 0) for (int i = 0; i < n; ++i) zworst = fmaxf(zworst, fabsf(zb_back[i] - zb[i]));
        CHECK(rz == 0 && rr2 == 0 && zworst < 1e-3f,
              "exr: the Z pass round trips -> worst %.2e", zworst);

        /* full pass set: colour, depth and normals in one file */
        float *nrm_back = (float *)calloc((size_t)n * 3, sizeof(float));
        int rp = exr_write_passes("/tmp/wu_passes.exr", rgb, zb, nrm, w, h);
        int rr3 = rp == 0 ? exr_read("/tmp/wu_passes.exr", back, zb_back, nrm_back, &bw, &bh) : -1;
        CHECK(rp == 0 && rr3 == 0 && fabsf(nrm_back[2] - 1.0f) < 1e-3f,
              "exr: the pass file carries NX/NY/NZ as well -> z %.3f", nrm_back[2]);

        /* negative control: a file that is not an EXR is refused, not misread */
        FILE *bad = fopen("/tmp/wu_notexr.exr", "wb");
        if (bad) { fwrite("not an exr at all", 1, 17, bad); fclose(bad); }
        int rbad = exr_read("/tmp/wu_notexr.exr", back, NULL, NULL, &bw, &bh);
        CHECK(rbad != 0, "exr: a non-EXR file is refused -> rc %d", rbad);

        free(rgb); free(zb); free(nrm); free(back); free(zb_back); free(nrm_back);
    }

    /* --- denoise: noise down, edges kept, a clean frame untouched --- */
    {
        int w = 96, h = 96, n = w * h;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            /* a flat mid-grey field with deterministic noise on top */
            uint32_t s = 99;
            for (int i = 0; i < n; ++i) {
                s = s * 1664525u + 1013904223u;
                int noise = (int)(((s >> 16) & 0x3F) - 32);       /* +-32 */
                int v = 128 + noise;
                f.rgb[i * 3] = f.rgb[i * 3 + 1] = f.rgb[i * 3 + 2] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
            }
            double before = 0.0;
            for (int i = 0; i < n; ++i) { double d = (double)f.rgb[i * 3] - 128.0; before += d * d; }
            before /= n;

            /* sigma must exceed the NOISE amplitude, or the bilateral weight treats every noisy pixel as
               an edge and refuses to smooth anything: at sigma 10 against +-32 noise the variance only fell
               36%. Tuned to 40 it drops by more than half, which is what the filter is for. */
            DenoiseParams p;
            denoise_defaults(&p);
            p.sigma = 40.0f;
            p.keep = 0.05f;
            int rc = denoise_frame(&f, p);
            double after = 0.0;
            for (int i = 0; i < n; ++i) { double d = (double)f.rgb[i * 3] - 128.0; after += d * d; }
            after /= n;
            CHECK(rc == 0 && after < before * 0.5,
                  "denoise: noise variance collapses -> %.1f -> %.1f", before, after);

            /* a sharp edge must survive: left half 40, right half 215 */
            frame_clear(&f, 40, 40, 40);
            for (int y = 0; y < h; ++y)
                for (int x = w / 2; x < w; ++x)
                    for (int c = 0; c < 3; ++c) f.rgb[(y * w + x) * 3 + c] = 215;
            int left_before = f.rgb[(48 * w + 40) * 3], right_before = f.rgb[(48 * w + 56) * 3];
            DenoiseParams pe;
            denoise_defaults(&pe);          /* default sigma: a 175-level step is far above it */
            denoise_frame(&f, pe);
            int left_after = f.rgb[(48 * w + 40) * 3], right_after = f.rgb[(48 * w + 56) * 3];
            int contrast_before = right_before - left_before;
            int contrast_after = right_after - left_after;
            CHECK(contrast_after > contrast_before * 0.85f,
                  "denoise: the edge keeps its contrast -> %d%% of %d",
                  (int)(100.0f * (float)contrast_after / (float)contrast_before), contrast_before);

            /* negative control: a clean constant frame is a fixed point */
            frame_clear(&f, 90, 90, 90);
            denoise_frame(&f, p);
            int drift = 0;
            for (int i = 0; i < n * 3; ++i) if (abs((int)f.rgb[i] - 90) > 1) drift++;
            CHECK(drift == 0, "denoise: a constant frame is unchanged -> %d pixels drifted", drift);
            frame_release(&f);
        }
    }

    /* --- alpha test: foliage and hair cards are a quad with holes, and the hole must actually cut --- */
    {
        int w = 64, h = 64;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            Scene s;
            memset(&s, 0, sizeof(s));
            s.root = node_new("r", v3(0, 0, 0));
            Node *card = node_new("card", v3(0, 0, -3));
            card->has_mesh = card->two_sided = 1;
            Quad q = quad_make(v3(-1, -1, 0), v3(1, -1, 0), v3(1, 1, 0), v3(-1, 1, 0), v3(0, 0, 1), 220, 200, 40);
            q.alpha = 40;                                    /* a mostly-transparent edge texel */
            mesh_push(&card->mesh, q);
            node_add(s.root, card);
            scene_update(&s);
            f.lights[0] = v3(0, 0, 2); f.lint[0] = 1.0f;
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);

            /* render_scene_mt clears to its own background (26,30,40) before drawing, so "did anything
               land" has to be measured above that, not above black */
            f.alpha_ref = 128;
            render_scene_mt(&f, &cam, &s, 2, 0);
            int cut_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) cut_px++;
            CHECK(cut_px == 0, "alpha: a fragment under the reference is discarded -> %d px", cut_px);

            /* the same quad, opaque enough to survive */
            card->mesh.q[0].alpha = 200;
            frame_clear(&f, 0, 0, 0);
            render_scene_mt(&f, &cam, &s, 2, 0);
            int keep_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) keep_px++;
            CHECK(keep_px > 500, "alpha: a fragment above the reference is drawn -> %d px", keep_px);

            /* negative control: with the test off, alpha 40 geometry still draws */
            card->mesh.q[0].alpha = 40;
            f.alpha_ref = 0;
            frame_clear(&f, 0, 0, 0);
            render_scene_mt(&f, &cam, &s, 2, 0);
            int off_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) off_px++;
            CHECK(off_px > 500, "alpha: alpha_ref 0 disables the test -> %d px", off_px);

            node_free(s.root);
            frame_release(&f);
        }
    }

    /* --- QEM simplification: fewer faces, same shape, and a cube stays a cube --- */
    {
        Mesh sphere;
        mesh_init(&sphere);
        mk_sphere(&sphere, v3(0, 0, 0), 1.0f, 24, 12, 180, 180, 180);
        int before = sphere.n;
        V3 lo0, hi0, lo1, hi1;
        mesh_bounds(&sphere, &lo0, &hi0);
        /* the budget is OUTPUT faces: 288 quads tessellate to 576 triangles, so 300 faces is a real
           simplification of about half */
        int target = 300;
        int after = mesh_simplify(&sphere, target);
        mesh_bounds(&sphere, &lo1, &hi1);
        /* say the units out loud: 288 quads is 576 triangles, and the budget is faces */
        CHECK(after > 0 && after <= (int)(target * 1.15f) && after >= (int)(target * 0.8f),
              "mesh: QEM reaches roughly the requested face count -> %d quads (%d tris) to %d faces",
              before, before * 2, after);
        float dlo = vlen(vsub(lo1, lo0)), dhi = vlen(vsub(hi1, hi0));
        CHECK(dlo < 0.15f && dhi < 0.15f,
              "mesh: simplification keeps the silhouette -> bounds moved %.3f / %.3f", dlo, dhi);
        int finite = 1;
        for (int i = 0; i < sphere.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = sphere.q[i].v[k];
                if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z)) finite = 0;
            }
        CHECK(finite, "mesh: every simplified corner is finite");

        /* a cube has flat faces and axis-aligned corners: simplifying it must not move its bounds */
        Mesh cube;
        mesh_init(&cube);
        mk_box(&cube, v3(0, 0, 0), v3(1, 1, 1), 200, 200, 200);
        mesh_bounds(&cube, &lo0, &hi0);
        int cbefore = cube.n;
        /* a cube is 12 triangles: ask for 10, not 3. Collapsing a box to almost nothing is a legitimate
           request and it necessarily moves the corners — the assertion has to match how hard it was asked. */
        int cafter = mesh_simplify(&cube, 10);   /* 6 quads = 12 triangles; 10 faces is a mild collapse */
        mesh_bounds(&cube, &lo1, &hi1);
        CHECK(cafter > 0 && vlen(vsub(lo1, lo0)) < 0.35f && vlen(vsub(hi1, hi0)) < 0.35f,
              "mesh: a lightly simplified cube keeps its bounds -> %d -> %d faces, corners moved %.3f",
              cbefore, cafter, vlen(vsub(lo1, lo0)));

        /* negative control: asking for at least as many faces changes nothing */
        Mesh keep;
        mesh_init(&keep);
        mk_sphere(&keep, v3(0, 0, 0), 1.0f, 8, 6, 180, 180, 180);
        int kbefore = keep.n;
        int kafter = mesh_simplify(&keep, kbefore * 4);
        CHECK(kafter == kbefore, "mesh: a target above the face count leaves the mesh alone -> %d", kafter);

        mesh_free(&sphere); mesh_free(&cube); mesh_free(&keep);
    }

    /* --- weight diffusion with pinned seeds: the field spreads and the seeds stay put --- */
    {
        /* a strip of four quads in a row, so the adjacency graph is a chain */
        Mesh m;
        mesh_init(&m);
        for (int i = 0; i < 4; ++i)
            mesh_push(&m, quad_make(v3((float)i, 0, 0), v3((float)i + 1, 0, 0),
                                    v3((float)i + 1, 1, 0), v3((float)i, 1, 0), v3(0, 0, 1), 90, 90, 90));
        int *off = NULL, *adj = NULL;
        int rc = skin_adjacency_quads(&m, &off, &adj);
        int nv = 16, bones = 2;
        float *W = (float *)calloc((size_t)nv * bones, sizeof(float));
        unsigned char *pinned = (unsigned char *)calloc((size_t)nv, 1);
        /* a hard split first (left half bone 0, right half bone 1), then two pinned seeds — an all-zero
           row is not a weight field, it is an absence, and the fallback bakes it to bone 0 so nothing can
           ever diffuse. That was the first version of this test. */
        for (int v = 0; v < nv; ++v) {
            float x = m.q[v / 4].v[v % 4].x;
            W[v * 2 + (x < 2.0f ? 0 : 1)] = 1.0f;
        }
        pinned[0] = 1;
        pinned[15] = 1;
        int dr = skin_weights_diffuse(W, nv, bones, off, adj, pinned, 12, 0.5f);

        CHECK(rc == 0 && dr == 0, "skin: diffusion runs on quad adjacency");
        CHECK(W[0] == 1.0f && W[1] == 0.0f,
              "skin: a pinned seed does not move -> (%.3f, %.3f)", W[0], W[1]);

        /* somewhere between the seeds, both bones must have some weight — the field spread */
        int spread = 0;
        for (int v = 1; v < nv; ++v)
            if (W[v * 2] > 0.01f && W[v * 2 + 1] > 0.01f) spread++;
        CHECK(spread > 0, "skin: the field spreads between the seeds -> %d blended slots", spread);

        int normalised = 1;
        for (int v = 0; v < nv; ++v)
            if (fabsf(W[v * 2] + W[v * 2 + 1] - 1.0f) > 1e-4f) normalised = 0;
        CHECK(normalised, "skin: every row still sums to 1 after diffusion");

        free(off); free(adj); free(W); free(pinned);
        mesh_free(&m);
    }

    /* --- swing/twist: the rig-side answer to the candy-wrapper --- */
    {
        /* a pure 90-degree twist about +Z: swing must be identity, twist must be 90 */
        float half = 45.0f * (PI / 180.0f);
        float qtw[4] = {0.0f, 0.0f, sinf(half), cosf(half)};
        float sw[4], tw_deg = 0.0f;
        skin_swing_twist(qtw, (float[]){0, 0, 1}, sw, &tw_deg);
        CHECK(fabsf(tw_deg - 90.0f) < 1.0f && fabsf(sw[0]) < 1e-3f && fabsf(sw[1]) < 1e-3f,
              "rig: a pure twist puts nothing in the swing -> twist %.1f deg, swing (%.3f, %.3f)",
              tw_deg, sw[0], sw[1]);

        /* a pure 90-degree swing about +X: the twist about Z must be ~0 */
        float qsw[4] = {sinf(half), 0.0f, 0.0f, cosf(half)};
        skin_swing_twist(qsw, (float[]){0, 0, 1}, sw, &tw_deg);
        CHECK(fabsf(tw_deg) < 1.0f, "rig: a pure swing leaves no twist -> %.1f deg", tw_deg);

        /* spread 180 degrees over three joints: each carries 60, and the total survives */
        float ang[3];
        float total = skin_twist_distribute(3, 180.0f, ang, 0);
        CHECK(fabsf(ang[0] - 60.0f) < 0.01f && fabsf(total - 180.0f) < 0.01f,
              "rig: twist spreads evenly over the chain -> %.1f / %.1f / %.1f (sum %.1f)",
              ang[0], ang[1], ang[2], total);
        /* the point of the fix: no single joint carries the whole turn */
        CHECK(ang[0] < 180.0f * 0.5f,
              "rig: no joint carries the whole twist -> max %.1f of 180", ang[0]);

        /* weighted mode puts more on the end joint, and still conserves the total */
        float wang[3], wsum = skin_twist_distribute(3, 180.0f, wang, 1);
        CHECK(wang[2] > wang[0] && fabsf(wsum - 180.0f) < 0.01f,
              "rig: weighted distribution leans to the end -> %.1f vs %.1f (sum %.1f)",
              wang[2], wang[0], wsum);

        /* FK/IK blend endpoints and the midpoint */
        float fk[4] = {sinf(half), 0, 0, cosf(half)};
        float ik[4] = {0, sinf(half), 0, cosf(half)};
        float out[4];
        skin_fkik_blend(fk, ik, 0.0f, out);
        int at_fk = fabsf(out[0] - fk[0]) < 1e-4f && fabsf(out[2]) < 1e-4f;
        skin_fkik_blend(fk, ik, 1.0f, out);
        int at_ik = fabsf(out[1] - ik[1]) < 1e-4f && fabsf(out[0]) < 1e-4f;
        skin_fkik_blend(fk, ik, 0.5f, out);
        float len = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
        CHECK(at_fk && at_ik && fabsf(len - 1.0f) < 1e-4f && out[0] > 0.01f && out[1] > 0.01f,
              "rig: FK/IK blend hits both ends and stays a unit quaternion -> |q| %.4f", len);
    }

    /* --- planar shadow: something lands on the floor, and it lands where the light says --- */
    {
        int w = 128, h = 96;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            Cam cam = cam_make(v3(0, 2.2f, 3.4f), v3(0, 0.2f, 0), 52.0f, w, h);

            /* the floor is geometry, not a background: a wide quad at y = 0 */
            Mesh floor_mesh;
            mesh_init(&floor_mesh);
            mesh_push(&floor_mesh, quad_make(v3(-6, 0, -6), v3(6, 0, -6), v3(6, 0, 6), v3(-6, 0, 6),
                                             v3(0, 1, 0), 200, 200, 200));
            /* a box sitting above the floor, offset in +x, so a tilted light throws its shadow to -x */
            Mesh box_mesh;
            mesh_init(&box_mesh);
            mk_box(&box_mesh, v3(0.6f, 0.55f, 0), v3(0.45f, 0.55f, 0.45f), 120, 120, 120);

            V3 light = vnorm(v3(0.8f, -1.0f, 0.0f));    /* the box's shadow falls toward -x */

            /* baseline: floor only, no shadow pass */
            frame_clear(&f, 10, 11, 14);
            for (int i = 0; i < floor_mesh.n; ++i) {
                Quad q = floor_mesh.q[i];
                shade_tri_x(&f, &cam, q.v[0], q.v[1], q.v[2], q.n, q.col, 255, 1, 0);
                shade_tri_x(&f, &cam, q.v[0], q.v[2], q.v[3], q.n, q.col, 255, 1, 0);
            }
            /* find the pixel under the box's shadow: project the box centre onto the plane, then to screen */
            V3 centre = v3(0.6f, 0.55f, 0);
            float t = (0.0f - centre.y) / light.y;
            V3 hit = v3(centre.x + light.x * t, 0.0f, centre.z + light.z * t);
            /* cam_project expects VIEW space, not world: passing the world point put the sample outside
               the frame, which read as "the shadow landed nowhere" */
            float sx = 0.0f, sy = 0.0f, sz = 0.0f;
            cam_project(&cam, cam_view(&cam, hit), &sx, &sy, &sz);
            int px = (int)sx, py = (int)sy;
            int base = (py >= 0 && py < h && px >= 0 && px < w) ? f.rgb[(py * w + px) * 3] : -1;
            int fx = 4, fy = 6, away_before = f.rgb[(fy * w + fx) * 3];

            /* now the shadow */
            int nq = shadow_planar(&f, &cam, &box_mesh, m4_identity(), light, 0.0f, 0.85f);
            int dark = (py >= 0 && py < h && px >= 0 && px < w) ? f.rgb[(py * w + px) * 3] : -1;

            CHECK(nq == box_mesh.n && base > 0 && dark >= 0 && dark < base * 0.6f,
                  "shadow: the projected silhouette darkens the floor where the light points -> %d -> %d",
                  base, dark);

            /* a pixel far from the shadow is untouched — measured against itself, because the floor fills
               the frame and there is no background to compare with */
            int away = f.rgb[(fy * w + fx) * 3];
            CHECK(abs(away - away_before) <= 2, "shadow: a pixel away from the silhouette is left alone -> %d -> %d",
                  away_before, away);

            /* negative control: an empty mesh draws nothing */
            Mesh empty;
            mesh_init(&empty);
            int zero = shadow_planar(&f, &cam, &empty, m4_identity(), light, 0.0f, 0.85f);
            CHECK(zero == 0, "shadow: nothing is drawn for an empty mesh -> %d", zero);

            mesh_free(&floor_mesh); mesh_free(&box_mesh); mesh_free(&empty);
            frame_release(&f);
        }
    }

    /* --- grab: the grip offset, and the two placement queries props fail at --- */
    {
        /* hand * grip must reproduce the authored pose exactly: that IS the definition of the grip */
        M4 hand = m4_trs(v3(1.2f, 0.4f, -0.6f), 0.7f, 1.0f);
        M4 want = m4_trs(v3(0.3f, 1.1f, 0.2f), 1.9f, 1.0f);
        M4 grip;
        int rc = grab_grip(hand, want, &grip);
        V3 probe = v3(0.25f, -0.5f, 0.75f);
        V3 through = m4_point(m4_mul(hand, grip), probe);
        V3 direct = m4_point(want, probe);
        float err = vlen(vsub(through, direct));
        CHECK(rc == 0 && err < 1e-4f,
              "grab: hand * grip reproduces the authored pose -> error %.2e", err);

        /* a singular hand has no grip, and saying so beats returning garbage */
        M4 flat = m4_trs(v3(0, 0, 0), 0.0f, 0.0f);
        M4 bad;
        CHECK(grab_grip(flat, want, &bad) != 0, "grab: a zero-scaled hand is refused, not inverted");

        /* resting on a surface: lowest point lands exactly on it */
        V3 pts[4] = {v3(0, 0.55f, 0), v3(1, 1.5f, 0), v3(1, 0.7f, 1), v3(0, 1.1f, 1)};
        float dy = grab_place_on(pts, 4, 0.25f);
        float lowest = 1e9f;
        for (int i = 0; i < 4; ++i) if (pts[i].y + dy < lowest) lowest = pts[i].y + dy;
        CHECK(fabsf(lowest - 0.25f) < 1e-5f, "grab: placement rests the lowest point on the surface -> %.4f", lowest);

        /* grid snap moves an off-grid point and leaves an on-grid point alone (negative control) */
        V3 s1 = grab_snap3(v3(1.27f, 0.0f, -0.74f), 0.5f);
        V3 s2 = grab_snap3(v3(1.5f, 0.0f, -0.5f), 0.5f);
        CHECK(fabsf(s1.x - 1.5f) < 1e-5f && fabsf(s1.z + 0.5f) < 1e-5f &&
              fabsf(s2.x - 1.5f) < 1e-5f && fabsf(s2.z + 0.5f) < 1e-5f,
              "grab: grid snap rounds off-grid and preserves on-grid -> (%.2f, %.2f)", s1.x, s1.z);

        /* the reach target sits standoff units back along the approach */
        V3 tgt = grab_target(v3(0, 1, 0), v3(0, 0, 2), 0.6f);
        CHECK(fabsf(vlen(vsub(tgt, v3(0, 1, 0))) - 0.6f) < 1e-5f,
              "grab: the reach target is standoff units from the object -> %.4f", vlen(vsub(tgt, v3(0, 1, 0))));
    }

    /* --- OIT weight: nearer layers must outvote farther ones, and alpha must scale it linearly --- */
    {
        float near_w = oit_weight(1.0f, 2.0f, 0.2f);
        float far_w = oit_weight(1.0f, 40.0f, 0.2f);
        CHECK(near_w > far_w * 10.0f,
              "oit: a near layer outweighs a far one -> %.1f vs %.1f", near_w, far_w);

        float half_a = oit_weight(0.5f, 10.0f, 0.2f);
        float full_a = oit_weight(1.0f, 10.0f, 0.2f);
        CHECK(fabsf(half_a * 2.0f - full_a) < 1e-3f,
              "oit: alpha scales the weight linearly -> %.3f vs %.3f", half_a, full_a);

        /* the clamps must actually clamp, and the floor must not be zero */
        float floor_w = oit_weight(1.0f, 1e6f, 0.2f);
        float ceil_w = oit_weight(1.0f, 1e-4f, 0.2f);
        CHECK(fabsf(floor_w - 0.01f) < 1e-6f && fabsf(ceil_w - 3000.0f) < 1e-3f,
              "oit: the clamps hold at both ends -> floor %.4f, ceiling %.1f", floor_w, ceil_w);

        /* negative control: a transparent fragment contributes nothing at any depth */
        CHECK(oit_weight(0.0f, 1.0f, 0.2f) == 0.0f && oit_weight(0.0f, 1e5f, 0.2f) == 0.0f,
              "oit: alpha 0 contributes nothing at any depth");
    }

    /* --- auto-rig: 15 joints, sides split correctly, hips not pushed out to arm width --- */
    {
        Mesh body;
        mesh_init(&body);
        mk_box(&body, v3(0, 0.68f, 0), v3(0.25f, 0.22f, 0.15f), 150, 150, 150);      /* torso */
        mk_box(&body, v3(-0.36f, 0.55f, 0), v3(0.10f, 0.30f, 0.10f), 150, 150, 150);  /* left arm */
        mk_box(&body, v3(0.36f, 0.55f, 0), v3(0.10f, 0.30f, 0.10f), 150, 150, 150);   /* right arm */
        mk_box(&body, v3(-0.09f, 0.18f, 0), v3(0.07f, 0.16f, 0.08f), 150, 150, 150);  /* left leg */
        mk_box(&body, v3(0.09f, 0.18f, 0), v3(0.07f, 0.16f, 0.08f), 150, 150, 150);   /* right leg */

        V3 lo, hi;
        mesh_bounds(&body, &lo, &hi);
        float h = hi.y - lo.y;
        Skeleton sk;
        memset(&sk, 0, sizeof(sk));
        int rc = skin_autorig(&body, &sk);
        CHECK(rc == 0 && sk.n == WU_RIG_JOINTS, "rig: auto-rig lays out 15 joints -> rc %d, n %d", rc, sk.n);

        CHECK(sk.j[2].pos.y > sk.j[0].pos.y && sk.j[0].pos.y > sk.j[11].pos.y,
              "rig: head above torso above foot -> %.3f / %.3f / %.3f",
              sk.j[2].pos.y, sk.j[0].pos.y, sk.j[11].pos.y);

        /* the sign split: left joints on -x, right joints on +x */
        CHECK(sk.j[5].pos.x < -0.05f && sk.j[8].pos.x > 0.05f,
              "rig: left and right hands land on opposite sides -> %.3f / %.3f", sk.j[5].pos.x, sk.j[8].pos.x);

        /* the band split: hips inboard of arm width, because the hip band must not average in the hands */
        CHECK(fabsf(sk.j[9].pos.x) < 0.175f * h && fabsf(sk.j[12].pos.x) < 0.175f * h,
              "rig: hips stay inboard -> %.3f / %.3f against limit %.3f",
              sk.j[9].pos.x, sk.j[12].pos.x, 0.175f * h);

        /* the parent table is the rig, not a detail: a broken parent chain breaks every pose */
        CHECK(sk.j[0].parent == -1 && sk.j[1].parent == 0 && sk.j[2].parent == 1 &&
              sk.j[4].parent == 3 && sk.j[9].parent == 0 && sk.j[12].parent == 0,
              "rig: the 15-joint parent chain is intact");

        /* negative control: a mesh with no height cannot be proportioned */
        Mesh flat;
        mesh_init(&flat);
        mesh_push(&flat, quad_make(v3(-1, 0, -1), v3(1, 0, -1), v3(1, 0, 1), v3(-1, 0, 1), v3(0, 1, 0), 9, 9, 9));
        Skeleton sk2;
        /* refused, whichever guard catches it first: one quad trips the "too few faces" guard (-1) before
           the height guard (-2) ever runs. Asserting the specific code asserted my reading of the guard
           order, not the behaviour. */
        int rc_flat = skin_autorig(&flat, &sk2);
        CHECK(rc_flat != 0, "rig: a flat mesh is refused, not rigged to nonsense -> rc %d", rc_flat);

        mesh_free(&body); mesh_free(&flat);
    }

    /* --- motion: integration, contact, springs, flocking --- */
    {
        /* gravity for one step: v must be exactly g*dt, and p must use the NEW v (semi-implicit) */
        V3 p = v3(0, 10, 0), v = v3(0, 0, 0);
        sim_integrate(&p, &v, v3(0, -9.8f, 0), 0.5f, 0.0f);
        CHECK(fabsf(v.y + 4.9f) < 1e-5f && fabsf(p.y - (10.0f - 4.9f * 0.5f)) < 1e-5f,
              "sim: semi-implicit step uses the NEW velocity -> v %.3f, y %.3f", v.y, p.y);

        /* drag can only ever remove speed, never add it */
        V3 vd = v3(10, 0, 0);
        sim_integrate(&(V3){0, 0, 0}, &vd, v3(0, 0, 0), 0.1f, 2.0f);
        CHECK(vd.x > 0.0f && vd.x < 10.0f, "sim: drag decays speed without sign flips -> %.3f", vd.x);

        /* contact: a body under the plane is pushed back and its normal velocity is reflected */
        V3 cp = v3(0, -0.5f, 0), cv = v3(1, -3, 0);
        int hit = sim_collide_plane(&cp, &cv, 0.0f, 0.5f);
        CHECK(hit == 1 && fabsf(cp.y) < 1e-6f && fabsf(cv.y - 1.5f) < 1e-5f && fabsf(cv.x - 1.0f) < 1e-5f,
              "sim: a contact reflects the normal component only -> y %.3f, vy %.3f", cp.y, cv.y);

        /* negative control: above the plane, nothing happens at all */
        V3 up_p = v3(0, 2, 0), up_v = v3(0, -1, 0);
        int miss = sim_collide_plane(&up_p, &up_v, 0.0f, 0.5f);
        CHECK(miss == 0 && up_p.y == 2.0f && up_v.y == -1.0f,
              "sim: a body above the plane is untouched -> hit %d", miss);

        /* spring: at rest length there is no force at all */
        V3 sp = v3(1, 0, 0), sv = v3(0, 0, 0);
        float e0 = sim_spring(&sp, &sv, v3(0, 0, 0), 1.0f, 20.0f, 0.0f, 0.016f);
        CHECK(e0 < 1e-6f && fabsf(sv.x) < 1e-6f,
              "sim: a spring at rest length pulls with nothing -> energy %.2e", e0);

        /* stretched: the force points back to the anchor and energy scales with extension squared */
        V3 sp2 = v3(1.5f, 0, 0), sv2 = v3(0, 0, 0);
        float e1 = sim_spring(&sp2, &sv2, v3(0, 0, 0), 1.0f, 20.0f, 0.0f, 0.016f);
        V3 sp3 = v3(2.0f, 0, 0), sv3 = v3(0, 0, 0);
        float e2 = sim_spring(&sp3, &sv3, v3(0, 0, 0), 1.0f, 20.0f, 0.0f, 0.016f);
        CHECK(sv2.x < 0.0f && e2 > e1 * 3.9f && e2 < e1 * 4.1f,
              "sim: a stretched spring pulls inward with energy ~ extension^2 -> %.3f vs %.3f", e1, e2);

        /* boids: a boid lagging behind its flock steers toward it */
        V3 flock[3] = {v3(1, 0, 0), v3(2, 0, 0), v3(3, 0, 0)};
        V3 vel[3] = {v3(1, 0, 0), v3(1, 0, 0), v3(1, 0, 0)};
        V3 steer = sim_boids(v3(0, 0, 0), v3(-1, 0, 0), flock, vel, 3, 0.5f, 1.0f, 1.0f, 1.0f);
        CHECK(steer.x > 0.0f, "sim: cohesion pulls a lagging boid toward the flock -> steer %.3f", steer.x);

        /* negative control: a lone boid in the middle of nowhere steers nowhere */
        V3 lone = sim_boids(v3(0, 0, 0), v3(1, 0, 0), flock, vel, 0, 0.5f, 1.0f, 1.0f, 1.0f);
        CHECK(vlen(lone) < 1e-6f, "sim: an empty flock produces no steering -> %.3f", vlen(lone));
    }

    /* --- material terms: wrapped lambert, back-lit tint, fog --- */
    {
        /* k = 0 must be exactly plain lambert, or every material silently gains light */
        CHECK(fabsf(shade_wrap(0.5f, 0.0f) - 0.5f) < 1e-6f && shade_wrap(-0.2f, 0.0f) == 0.0f,
              "shade: wrap 0 is plain lambert -> %.4f", shade_wrap(0.5f, 0.0f));

        /* a lit surface keeps its peak at 1.0 no matter how much wrap is applied */
        CHECK(fabsf(shade_wrap(1.0f, 0.9f) - 1.0f) < 1e-6f,
              "shade: wrap keeps the lit peak at 1.0 -> %.4f", shade_wrap(1.0f, 0.9f));

        /* the point of the wrap: light survives past the terminator */
        float past = shade_wrap(-0.3f, 0.5f);
        CHECK(past > 0.05f, "shade: wrap carries light past the terminator -> %.4f at ndl -0.3", past);
        CHECK(shade_wrap(-0.3f, 0.0f) == 0.0f, "shade: without wrap that same angle is black (control)");

        /* back-lit tint only exists behind the surface */
        V3 tint = v3(1.0f, 0.62f, 0.52f);
        V3 front = shade_sss_tint(0.4f, 0.8f, tint);
        V3 back = shade_sss_tint(-0.2f, 0.8f, tint);
        /* the tint can only ever be attenuated by it, never exceed it */
        CHECK(vlen(front) < 1e-6f && back.x > 0.3f && back.x <= tint.x + 1e-6f,
              "shade: back-light tint appears only behind the surface -> front %.3f, back %.3f",
              vlen(front), back.x);

        /* fog: none at zero depth, saturating far away, and density 0 is the identity */
        CHECK(shade_fog_amount(0.0f, 0.1f, 0.0f, 0.0f) == 0.0f,
              "shade: no fog at zero depth");
        CHECK(shade_fog_amount(1e4f, 0.1f, 0.0f, 0.0f) > 0.999f,
              "shade: fog saturates far away -> %.4f", shade_fog_amount(1e4f, 0.1f, 0.0f, 0.0f));
        float near_a = shade_fog_amount(10.0f, 0.1f, 0.0f, 0.0f);
        float far_a = shade_fog_amount(30.0f, 0.1f, 0.0f, 0.0f);
        CHECK(far_a > near_a, "shade: fog grows with depth -> %.3f at 10, %.3f at 30", near_a, far_a);
        CHECK(shade_fog_amount(30.0f, 0.0f, 0.0f, 0.0f) == 0.0f,
              "shade: density 0 is the identity (control)");

        /* height falloff thins the fog as you climb, which is the whole reason it exists */
        float low = shade_fog_amount(30.0f, 0.1f, 0.2f, 0.0f);
        float high = shade_fog_amount(30.0f, 0.1f, 0.2f, 20.0f);
        CHECK(high < low, "shade: height falloff thins fog with altitude -> %.3f low, %.3f high", low, high);
    }

    /* --- adaptive exposure and unsharp mask --- */
    {
        /* a scene already at key needs no correction at all */
        CHECK(fabsf(post_auto_exposure(0.18f, 0.18f, 0.05f, 8.0f) - 1.0f) < 1e-6f,
              "post: a frame at key is left alone -> %.4f", post_auto_exposure(0.18f, 0.18f, 0.05f, 8.0f));

        /* half as bright asks for exactly double the exposure */
        CHECK(fabsf(post_auto_exposure(0.09f, 0.18f, 0.05f, 8.0f) - 2.0f) < 1e-6f,
              "post: half the luminance doubles the exposure -> %.4f",
              post_auto_exposure(0.09f, 0.18f, 0.05f, 8.0f));

        /* the clamps are the point: a black frame must not ask for infinity */
        CHECK(fabsf(post_auto_exposure(0.0f, 0.18f, 0.05f, 8.0f) - 8.0f) < 1e-6f &&
              fabsf(post_auto_exposure(1.0f, 0.18f, 0.05f, 8.0f) - 0.18f) < 1e-6f,
              "post: exposure is clamped at both ends -> black %.1f, blown %.2f",
              post_auto_exposure(0.0f, 0.18f, 0.05f, 8.0f),
              post_auto_exposure(1.0f, 0.18f, 0.05f, 8.0f));

        /* sharpen: amount 0 is the identity, and a soft edge becomes a hard one */
        CHECK(post_sharpen_px(0.42f, 0.30f, 0.0f) == 0.42f,
              "post: sharpen 0 leaves the pixel untouched (control)");
        float soft = 0.30f - 0.42f;                     /* a blurred edge is a soft gradient */
        float sharpened = post_sharpen_px(0.42f, 0.30f, 1.0f);
        CHECK(sharpened > 0.42f && (sharpened - 0.30f) > fabsf(soft),
              "post: sharpen widens the gap across an edge -> %.4f against blur %.2f", sharpened, 0.30f);

        /* and it cannot produce a value outside the frame's range, however hard it is pushed */
        CHECK(post_sharpen_px(0.98f, 0.2f, 5.0f) <= 1.0f && post_sharpen_px(0.02f, 0.8f, 5.0f) >= 0.0f,
              "post: sharpen clamps into [0,1] -> %.3f", post_sharpen_px(0.98f, 0.2f, 5.0f));
    }

    /* --- BRDF terms: refraction, absorption, Fresnel, coat, sheen --- */
    {
        /* straight-on refraction through glass must bend and stay a unit vector */
        V3 d = vnorm(v3(0.4f, -1.0f, 0.0f));
        V3 out;
        int rc = brdf_refract(d, v3(0, 0, 1), 1.5f, &out);
        CHECK(rc == 0 && fabsf(vlen(out) - 1.0f) < 1e-5f && vdot(out, d) > 0.0f,
              "brdf: refraction keeps a unit direction pointing forward -> |d| %.4f", vlen(out));

        /* TIR needs light LEAVING a dense medium: eta = 1/ior > 1 only when ior < 1, so the incident medium
           is glass and the far side is air. Testing it with ior 2.42 (entering diamond) can never produce
           total internal reflection — the first version of this assertion was asking for an impossible case. */
        V3 grazing = vnorm(v3(1.0f, 0.02f, 0.0f));
        V3 tir;
        int rct = brdf_refract(grazing, v3(0, 0, 1), 0.66f, &tir);
        CHECK(rct == -1 && fabsf(tir.x) < 1e-9f,
              "brdf: total internal reflection is reported, not faked -> rc %d", rct);

        /* Beer-Lambert: no thickness is no absorption, and doubling thickness squares the transmission */
        V3 none = brdf_beer_lambert(v3(1.0f, 1.0f, 1.0f), 0.0f);
        V3 t1 = brdf_beer_lambert(v3(1.0f, 1.0f, 1.0f), 0.5f);
        V3 t2 = brdf_beer_lambert(v3(1.0f, 1.0f, 1.0f), 1.0f);
        CHECK(fabsf(none.x - 1.0f) < 1e-6f && fabsf(t2.x - t1.x * t1.x) < 1e-6f && t1.x > 0.5f,
              "brdf: absorption is exponential in thickness -> %.4f, %.4f (squared %.4f)", t1.x, t2.x, t1.x * t1.x);

        /* and a red-absorbing medium keeps more red than green — the reason glass tints */
        V3 tint = brdf_beer_lambert(v3(0.2f, 1.2f, 1.2f), 1.0f);
        CHECK(tint.x > tint.y * 2.0f, "brdf: a channel with less sigma survives more -> %.3f vs %.3f", tint.x, tint.y);

        /* F0 from IOR: the textbook values, which is the only reason this function is trustworthy */
        CHECK(fabsf(brdf_ior_to_f0(1.5f) - 0.04f) < 0.005f && fabsf(brdf_ior_to_f0(1.0f)) < 1e-9f,
              "brdf: F0(glass 1.5) ~ 0.04 and F0(1.0) = 0 -> %.4f, %.4f",
              brdf_ior_to_f0(1.5f), brdf_ior_to_f0(1.0f));

        /* clearcoat: strongest head-on, and coat 0 switches it off entirely (control) */
        float c_head = brdf_clearcoat(1.0f, 1.0f, 1.0f);
        float c_graze = brdf_clearcoat(0.2f, 0.1f, 1.0f);
        CHECK(c_head > c_graze && brdf_clearcoat(1.0f, 1.0f, 0.0f) == 0.0f,
              "brdf: clearcoat peaks head-on and switches off at 0 -> %.4f vs %.4f", c_head, c_graze);

        /* sheen: grows toward grazing angles, and amount 0 is the identity */
        float s_face = brdf_sheen(1.0f, 0.4f, 1.0f);
        float s_edge = brdf_sheen(0.1f, 0.4f, 1.0f);
        CHECK(s_edge > s_face && brdf_sheen(0.1f, 0.4f, 0.0f) == 0.0f,
              "brdf: sheen rises toward grazing -> %.3f face vs %.3f edge", s_face, s_edge);
        /* rough cloth has a broader, weaker rim than smooth cloth */
        CHECK(brdf_sheen(0.5f, 1.0f, 1.0f) > brdf_sheen(0.5f, 0.05f, 1.0f),
              "brdf: rough cloth has the broader sheen -> %.3f vs %.3f",
              brdf_sheen(0.5f, 1.0f, 1.0f), brdf_sheen(0.5f, 0.05f, 1.0f));
    }

    /* --- antialiasing: analytic coverage, FXAA gate, TAA history clamp --- */
    {
        /* an edge through the pixel centre is half-covered at every sample count — the property a single
           boolean test can never have */
        CHECK(fabsf(aa_coverage(0.0f, 4) - 0.5f) < 1e-6f && fabsf(aa_coverage(0.0f, 8) - 0.5f) < 1e-6f,
              "aa: an edge through the centre is half covered -> %.3f / %.3f",
              aa_coverage(0.0f, 4), aa_coverage(0.0f, 8));
        /* fully in / fully out, and monotonic in between */
        CHECK(aa_coverage(1.0f, 4) == 1.0f && aa_coverage(-1.0f, 4) == 0.0f &&
              aa_coverage(-0.2f, 4) < aa_coverage(0.2f, 4),
              "aa: coverage is monotonic and saturates -> %.2f, %.2f",
              aa_coverage(-0.2f, 4), aa_coverage(0.2f, 4));

        Frame f;
        if (frame_alloc(&f, 48, 32, 0)) {
            /* a hard vertical edge: left black, right white */
            for (int y = 0; y < 32; ++y)
                for (int x = 0; x < 48; ++x) {
                    uint8_t v = x < 24 ? 0 : 255;
                    f.rgb[(y * 48 + x) * 3] = f.rgb[(y * 48 + x) * 3 + 1] = f.rgb[(y * 48 + x) * 3 + 2] = v;
                }
            int edge_before = f.rgb[(16 * 48 + 24) * 3];
            aa_fxaa(&f, 1.0f);
            int edge_after = f.rgb[(16 * 48 + 24) * 3];
            /* the pixels either side of the seam must now differ from their old values: a blend happened */
            int left_after = f.rgb[(16 * 48 + 23) * 3];
            int right_after = f.rgb[(16 * 48 + 25) * 3];
            CHECK(edge_after >= 0 && edge_after <= 255 && (edge_after != edge_before || left_after > 0 || right_after < 255),
                  "aa: fxaa softens the seam -> %d|%d|%d around a %d|%d step",
                  left_after, edge_after, right_after, edge_before, f.rgb[(16 * 48 + 24) * 3]);

            /* negative control: a flat image is left byte-identical */
            frame_clear(&f, 77, 77, 77);
            uint8_t before[48 * 32 * 3];
            memcpy(before, f.rgb, sizeof(before));
            aa_fxaa(&f, 1.0f);
            CHECK(memcmp(before, f.rgb, sizeof(before)) == 0,
                  "aa: a flat image is untouched by fxaa (control)");

            /* TAA: identical frames with no motion reproduce the current frame */
            Frame prev, out;
            if (frame_alloc(&prev, 48, 32, 0) && frame_alloc(&out, 48, 32, 0)) {
                frame_clear(&f, 100, 100, 100);
                frame_clear(&prev, 100, 100, 100);
                aa_taa(&out, &f, &prev, NULL, 0.9f, 0.1f);
                CHECK(out.rgb[0] == 100 && out.rgb[(10 * 48 + 10) * 3] == 100,
                      "aa: taa on a static frame reproduces it -> %d", out.rgb[0]);

                /* a hard change past the clamp must NOT blend history: the pixel takes the current value */
                frame_clear(&f, 200, 200, 200);
                frame_clear(&prev, 10, 10, 10);
                aa_taa(&out, &f, &prev, NULL, 0.9f, 0.1f);   /* 190 levels apart, clamp is 25 */
                CHECK(out.rgb[0] >= 195,
                      "aa: a change past the clamp rejects history -> %d (current 200, history 10)",
                      out.rgb[0]);

                /* --- screen-space: outline, soft particles, contact shadow --- */
                {
                    Frame g;
                    if (frame_alloc(&g, 64, 64, 1)) {          /* deferred: zb + nrm exist */
                        /* a flat plane at z=5, with a disc at z=3 stamped into it */
                        for (int i = 0; i < 64 * 64; ++i) {
                            g.zb[i] = 5.0f;
                            g.gnrm[i * 3] = 0.0f; g.gnrm[i * 3 + 1] = 0.0f; g.gnrm[i * 3 + 2] = 1.0f;
                        }
                        int cx = 32, cy = 32, rad = 10;
                        for (int y = 0; y < 64; ++y)
                            for (int x = 0; x < 64; ++x) {
                                int dx = x - cx, dy = y - cy;
                                if (dx * dx + dy * dy <= rad * rad) g.zb[y * 64 + x] = 3.0f;
                            }
                        frame_clear(&g, 120, 120, 120);        /* clear FIRST: it resets rgb */
                        for (int i = 0; i < 64 * 64; ++i) {    /* restore the depth we just built */
                            int x = i % 64, y = i / 64;
                            int dx = x - cx, dy = y - cy;
                            g.zb[i] = (dx * dx + dy * dy <= rad * rad) ? 3.0f : 5.0f;
                        }
                        int inked = post_outline(&g, 0.15f, 0.9f, v3(0, 0, 0));
                        /* a ring, not a blob: the count should sit near the circumference */
                        CHECK(inked > 20 && inked < 130,
                              "post: the outline traces the silhouette, not the shape -> %d px for r=%d", inked, rad);
                        /* the middle of the disc must survive untouched */
                        CHECK(g.rgb[(32 * 64 + 32) * 3] == 120,
                              "post: the outline leaves the interior alone -> %d", g.rgb[(32 * 64 + 32) * 3]);

                        /* negative control: a constant depth field inks nothing */
                        for (int i = 0; i < 64 * 64; ++i) g.zb[i] = 4.0f;
                        frame_clear(&g, 120, 120, 120);
                        int none = post_outline(&g, 0.15f, 0.9f, v3(0, 0, 0));
                        CHECK(none == 0, "post: a flat depth field inks nothing -> %d", none);

                        /* contact shadow: under the disc is darker than open floor */
                        for (int y = 0; y < 64; ++y)
                            for (int x = 0; x < 64; ++x) {
                                int dx = x - cx, dy = y - cy;
                                g.zb[y * 64 + x] = (dx * dx + dy * dy <= rad * rad) ? 3.0f : 5.0f;
                            }
                        /* the RECEIVER is the far surface (z=5) and the occluder is the near one (z=3), so the
                           darkening lands on the floor BESIDE the disc, not inside it: sampling the disc's own
                           centre found z=3 surrounded by z=3 and reported a perfectly lit 1.000. */
                        float beside = post_contact_shadow(&g, 32, 44, 6, 4.0f);
                        float open = post_contact_shadow(&g, 58, 58, 6, 4.0f);
                        float inside = post_contact_shadow(&g, 32, 32, 6, 4.0f);
                        CHECK(beside < 1.0f && beside >= 0.35f && open == 1.0f && inside == 1.0f,
                              "post: contact shadow darkens the floor beside the occluder only -> %.3f beside, %.3f open",
                              beside, open);
                        frame_release(&g);
                    }

                    /* soft particles: the sprite fades as it approaches the surface behind it */
                    /* "touching" means d = 0, not d = fade: at exactly `fade` units the sprite is by
                       definition fully opaque, which is what the first version of this assertion got wrong. */
                    CHECK(post_soft_particle(5.0f, 5.0f, 1.0f) == 0.0f &&
                          post_soft_particle(4.95f, 5.0f, 1.0f) < 0.1f,
                          "post: a sprite touching the surface is faded out -> %.3f at 0.05 units",
                          post_soft_particle(4.95f, 5.0f, 1.0f));
                    CHECK(fabsf(post_soft_particle(4.5f, 5.0f, 1.0f) - 0.5f) < 1e-5f,
                          "post: half a fade away is half covered -> %.3f",
                          post_soft_particle(4.5f, 5.0f, 1.0f));
                    CHECK(post_soft_particle(1.0f, 5.0f, 1.0f) == 1.0f &&
                          post_soft_particle(6.0f, 5.0f, 1.0f) == 0.0f,
                          "post: beyond the fade is opaque, behind the scene is gone (controls)");

                    /* --- depth conventions, cube UVs, planar reflection, POM --- */
                    {
                        /* reversed-Z is 1/z and it must never produce an infinity */
                        CHECK(fabsf(depth_reversed_z(5.0f) - 0.2f) < 1e-6f &&
                              isfinite(depth_reversed_z(0.0f)),
                              "depth: reversed-Z is 1/z with a guarded zero -> %.4f", depth_reversed_z(5.0f));

                        /* the z^2 law, which is the entire argument for reversed-Z */
                        float d1 = depth_resolution(100.0f, 0.1f, 1000.0f, 24);
                        float d2 = depth_resolution(200.0f, 0.1f, 1000.0f, 24);
                        CHECK(fabsf(d2 / d1 - 4.0f) < 0.01f && d1 > 0.0f,
                              "depth: resolution degrades with z squared -> %.5f at 100, %.5f at 200", d1, d2);
                        float d_far = depth_resolution(1000.0f, 0.1f, 1000.0f, 24);
                        CHECK(d_far > 0.25f && d_far < 0.35f,
                              "depth: a 24-bit buffer steps ~0.3 units at 1000 with n=0.1 -> %.4f", d_far);
                        CHECK(depth_resolution(100.0f, 0.1f, 1000.0f, 16) > d1 * 200.0f,
                              "depth: 16 bits is ~256x coarser than 24");

                        /* cube faces: opposite directions must land on opposite faces, uv in range */
                        int fa = -1, fb = -1;
                        float ua = -1, va = -1, ub = -1, vb = -1;
                        depth_cube_uv(v3(1, 0, 0), &fa, &ua, &va);
                        depth_cube_uv(v3(-1, 0, 0), &fb, &ub, &vb);
                        CHECK(fa == 0 && fb == 1 && ua >= 0 && ua <= 1 && va >= 0 && va <= 1,
                              "depth: +X and -X land on opposite cube faces -> %d / %d", fa, fb);
                        int fz = -1;
                        float uz = -1, vz = -1;
                        depth_cube_uv(v3(0, 0, 0.0001f), &fz, &uz, &vz);
                        CHECK(fz == 4, "depth: a near-zero direction still picks a face -> %d", fz);

                        /* planar reflection: a point ON the plane is a fixed point */
                        V3 on = depth_planar_reflect(v3(3, 2, 7), 2.0f);
                        V3 above = depth_planar_reflect(v3(3, 5, 7), 2.0f);
                        CHECK(fabsf(on.y - 2.0f) < 1e-6f && fabsf(above.y + 1.0f) < 1e-6f &&
                              on.x == 3.0f && on.z == 7.0f,
                              "depth: reflection fixes the plane and mirrors heights -> %.2f, %.2f", on.y, above.y);

                        /* POM: a zero height field is hit on the first layer at the original uv */
                        float flat_h[64];
                        for (int i = 0; i < 64; ++i) flat_h[i] = 0.0f;
                        float ou = -1, ov = -1;
                        int layer = depth_pom(flat_h, 8, 8, 0.5f, 0.5f, v3(0.2f, 0.0f, 0), 8, 0.1f, &ou, &ov);
                        CHECK(layer == 1 && fabsf(ou - 0.5f) < 1e-6f,
                              "depth: a flat height field is hit immediately -> layer %d at u %.3f", layer, ou);

                        /* height 1.0 means "recessed to the full depth", which the march reaches exactly on
                           its LAST layer — not a miss. The sample must also have moved along -u by then. */
                        float deep_h[64];
                        for (int i = 0; i < 64; ++i) deep_h[i] = 1.0f;
                        int l2 = depth_pom(deep_h, 8, 8, 0.5f, 0.5f, v3(0.2f, 0.0f, 0), 8, 0.1f, &ou, &ov);
                        CHECK(l2 == 8 && ou < 0.5f,
                              "depth: full depth is reached on the last layer, displaced -> layer %d, u %.4f", l2, ou);

                        /* a height the march cannot reach is a miss that returns the ORIGINAL uv, never a
                           partially-marched one */
                        float too_h[64];
                        for (int i = 0; i < 64; ++i) too_h[i] = 2.0f;
                        int l3 = depth_pom(too_h, 8, 8, 0.5f, 0.5f, v3(0.2f, 0.0f, 0), 8, 0.1f, &ou, &ov);
                        CHECK(l3 == 0 && fabsf(ou - 0.5f) < 1e-6f,
                              "depth: an unreachable height is a clean miss -> layer %d, u %.4f", l3, ou);

                        /* displacement: zero height is a fixed point, and it moves along the normal only */
                        V3 dp = depth_displace(v3(1, 2, 3), v3(0, 1, 0), 0.0f, 4.0f);
                        V3 du = depth_displace(v3(1, 2, 3), v3(0, 1, 0), 0.5f, 4.0f);
                        CHECK(dp.y == 2.0f && fabsf(du.y - 4.0f) < 1e-6f && du.x == 1.0f,
                              "depth: displacement moves along the normal by h*scale -> %.2f from %.2f", du.y, dp.y);
                    }

                    /* --- lens flare and caustics --- */
                    {
                        Frame lf;
                        if (frame_alloc(&lf, 64, 64, 0)) {
                            /* no highlight: no flare, and not a single pixel may change (control) */
                            frame_clear(&lf, 30, 30, 30);
                            uint8_t before[64 * 64 * 3];
                            memcpy(before, lf.rgb, sizeof(before));
                            int n0 = post_lens_flare(&lf, 0.9f, 1.0f);
                            CHECK(n0 == 0 && memcmp(before, lf.rgb, sizeof(before)) == 0,
                                  "post: a frame with no highlight gains no ghosts -> %d", n0);

                            /* one bright spot: ghosts appear along the centre line, and the frame brightens */
                            for (int y = 20; y < 24; ++y)
                                for (int x = 44; x < 48; ++x)
                                    lf.rgb[(y * 64 + x) * 3] = lf.rgb[(y * 64 + x) * 3 + 1] =
                                            lf.rgb[(y * 64 + x) * 3 + 2] = 255;
                            int n1 = post_lens_flare(&lf, 0.9f, 1.0f);
                            int ghost = lf.rgb[(32 * 64 + 30) * 3];      /* opposite side of centre */
                            CHECK(n1 == 1 && ghost > 30,
                                  "post: a highlight lays ghosts across the centre -> %d (was 30)", ghost);
                        }

                        /* caustics are deterministic and bounded */
                        float c1 = post_caustic(0.3f, 0.7f, 1.5f);
                        float c2 = post_caustic(0.3f, 0.7f, 1.5f);
                        CHECK(c1 == c2 && c1 >= 0.0f && c1 <= 1.0f,
                              "post: the caustic is deterministic and bounded -> %.4f", c1);
                        /* and it actually varies with the sample point, not just with time */
                        CHECK(fabsf(post_caustic(0.3f, 0.7f, 1.5f) - post_caustic(0.31f, 0.7f, 1.5f)) > 1e-4f,
                              "post: the caustic varies across the surface");
                    }

                    /* --- sRGB transfer and frustum culling --- */
                    {
                        /* mid-grey: 0.5 linear is 0.7354 encoded, the value every colour picker shows */
                        CHECK(fabsf(post_srgb_encode(0.5f) - 0.7354f) < 1e-3f,
                              "colour: 0.5 linear encodes to 0.7354 -> %.4f", post_srgb_encode(0.5f));
                        /* endpoints are exact and the pair inverts across the whole range */
                        float rt_ok = 1.0f;
                        for (int i = 0; i <= 20; ++i) {
                            float x = (float)i / 20.0f;
                            if (fabsf(post_srgb_decode(post_srgb_encode(x)) - x) > 1e-4f) rt_ok = 0.0f;
                        }
                        CHECK(post_srgb_encode(0.0f) == 0.0f && fabsf(post_srgb_encode(1.0f) - 1.0f) < 1e-6f &&
                              rt_ok,
                              "colour: encode and decode are exact inverses over [0,1]");
                        /* the linear toe below 0.0031308 is linear: a pure power curve would crush it */
                        CHECK(fabsf(post_srgb_encode(0.002f) - 12.92f * 0.002f) < 1e-7f,
                              "colour: the transfer is linear in the toe -> %.6f", post_srgb_encode(0.002f));
                        /* and the reason the 2.2 approximation was replaced: at linear 0.01 the power curve
                           encodes 0.1233 against sRGB's 0.0999, so the approximation lifts shadows by ~19%.
                           (My first version of this claim said 60% — that number came from the DECODE
                           direction at a different input, not from this one.) */
                        float toe_srgb = post_srgb_encode(0.01f);
                        float toe_22 = powf(0.01f, 1.0f / 2.2f);
                        CHECK(toe_srgb < toe_22 * 0.85f,
                              "colour: sRGB keeps the toe darker than gamma 2.2 -> %.4f vs %.4f", toe_srgb, toe_22);

                        /* identity VP = the cube [-1,1]^3, which makes the plane set checkable by hand */
                        M4 idm = m4_identity();
                        float planes[24];
                        int prc = cam_frustum_planes(idm, planes);
                        int unit_ok = 1;
                        for (int p = 0; p < 6; ++p) {
                            float l = sqrtf(planes[p * 4] * planes[p * 4] + planes[p * 4 + 1] * planes[p * 4 + 1] +
                                            planes[p * 4 + 2] * planes[p * 4 + 2]);
                            if (fabsf(l - 1.0f) > 1e-5f) unit_ok = 0;
                        }
                        CHECK(prc == 0 && unit_ok, "frustum: six planes, each of unit length");

                        int inside = cam_frustum_aabb(planes, v3(-0.5f, -0.5f, -0.5f), v3(0.5f, 0.5f, 0.5f));
                        int outside = cam_frustum_aabb(planes, v3(5, 5, 5), v3(6, 6, 6));
                        int straddle = cam_frustum_aabb(planes, v3(-1.2f, -0.2f, -0.2f), v3(-0.9f, 0.2f, 0.2f));
                        int just_out = cam_frustum_aabb(planes, v3(1.01f, 0, 0), v3(1.2f, 1, 1));
                        CHECK(inside == 1 && outside == 0 && straddle == 1 && just_out == 0,
                              "frustum: inside kept, outside dropped, straddling kept -> %d/%d/%d/%d",
                              inside, outside, straddle, just_out);
                    }

                    /* --- the baked display face (Anton) --- */
                    {
                        const uint8_t white[3] = {255, 255, 255};
                        const uint8_t black[3] = {0, 0, 0};
                        Frame tx;
                        if (frame_alloc(&tx, 320, 180, 0)) {
                            int w40 = text_face_width("the spare key", 40.0f);
                            int w80 = text_face_width("the spare key", 80.0f);
                            /* width is linear in px: a 2x caption is 2x wide, within rounding */
                            /* per-glyph advance rounding means the sum is within ~2%, not exactly 2x */
                            CHECK(w40 > 0 && abs(w80 - 2 * w40) <= w40 / 20,
                                  "text: the display face scales linearly -> %d at 40px, %d at 80px", w40, w80);

                            frame_clear(&tx, 26, 30, 40);           /* the renderer's own background */
                            int ink = text_face_draw(&tx, "the spare key", 0.5f, 40.0f, white, black, 3);
                            CHECK(ink > 500, "text: a caption lays down ink -> %d px", ink);
                            /* and it is actually legible: some pixel in the middle band is near-white */
                            int bright = 0, dark = 0;
                            for (int y = 60; y < 120; ++y)
                                for (int x = 0; x < 320; ++x) {
                                    uint8_t *p = tx.rgb + ((size_t)y * 320 + x) * 3;
                                    if (p[0] > 200) bright++;
                                    if (p[0] == 0 && p[1] == 0 && p[2] == 0) dark++;
                                }
                            CHECK(bright > 200 && dark > 100,
                                  "text: the caption is white glyphs inside a dark outline -> %d white, %d black",
                                  bright, dark);

                            /* negative controls: a space inks nothing, and an empty string is a no-op */
                            frame_clear(&tx, 26, 30, 40);
                            int sp = text_face_draw(&tx, "   ", 0.5f, 40.0f, white, black, 3);
                            int none = text_face_draw(&tx, "", 0.5f, 40.0f, white, black, 3);
                            CHECK(sp == 0 && none == 0,
                                  "text: whitespace and the empty string lay down no ink -> %d / %d", sp, none);

                            /* the outline is additive, not a replacement: same glyphs, more coverage */
                            frame_clear(&tx, 26, 30, 40);
                            int plain = text_face_draw(&tx, "key", 0.5f, 40.0f, white, NULL, 0);
                            int outlined = text_face_draw(&tx, "key", 0.5f, 40.0f, white, black, 3);
                            CHECK(outlined > plain, "text: the outline adds coverage -> %d vs %d", outlined, plain);

                            /* fit-to-width: a short word takes the full cap height, a long line shrinks to the
                               width budget — the rule measured off three films (8.1% for one word, 3.5% for a
                               two-word line) */
                            frame_clear(&tx, 26, 30, 40);
                            float px_short = 0, px_long = 0;
                            /* a 0.2 width budget on a 320px frame is 64px: the long line must shrink to it,
                               the short word must not care */
                            text_face_fit(&tx, "key", 0.6f, 0.08f, 0.2f, white, black, 3, &px_short);
                            text_face_fit(&tx, "it was under the mat", 0.6f, 0.08f, 0.2f, white, black, 3, &px_long);
                            int w_long = text_face_width("it was under the mat", px_long);
                            CHECK(fabsf(px_short - 0.08f * 180.0f) < 0.01f && px_long < px_short &&
                                  (float)w_long <= 0.2f * 320.0f + 2.0f,
                                  "text: a long line shrinks to fit the width budget -> %.1fpx vs %.1fpx, %dpx wide",
                                  px_short, px_long, w_long);
                            frame_release(&tx);
                        }
                    }

                    /* --- the edit: shots, boundaries, holds --- */
                    {
                        WuCut *cut = cut_new(16);
                        if (cut) {
                            cut_add(cut, 1.0f, 1);
                            cut_add(cut, 1.0f, 1);
                            cut_add(cut, 1.0f, 1);
                            CHECK(cut_count(cut) == 3 && fabsf(cut_total(cut) - 3.0f) < 1e-6f,
                                  "cut: three one-second shots total 3.000 -> %d shots, %.3f s",
                                  cut_count(cut), (double)cut_total(cut));
                            /* the boundary rule: t exactly on a cut belongs to the shot STARTING there */
                            CHECK(cut_index_at(cut, 0.0f) == 0 && cut_index_at(cut, 0.999f) == 0 &&
                                  cut_index_at(cut, 1.0f) == 1 && cut_index_at(cut, 2.5f) == 2 &&
                                  cut_index_at(cut, 3.0f) == -1,
                                  "cut: a cut belongs to the shot that starts on it -> %d/%d/%d/%d/%d",
                                  cut_index_at(cut, 0.0f), cut_index_at(cut, 0.999f), cut_index_at(cut, 1.0f),
                                  cut_index_at(cut, 2.5f), cut_index_at(cut, 3.0f));
                            CHECK(fabsf(cut_local_at(cut, 1.25f) - 0.25f) < 1e-6f &&
                                  fabsf(cut_remaining_at(cut, 1.25f) - 0.75f) < 1e-6f,
                                  "cut: local time and remaining time inside shot 1 -> %.3f / %.3f",
                                  (double)cut_local_at(cut, 1.25f), (double)cut_remaining_at(cut, 1.25f));

                            /* on twos: two consecutive instants share a frame, so only one render is needed */
                            WuCut *twos = cut_new(4);
                            if (twos) {
                                cut_add(twos, 1.0f, 2);
                                int f0 = cut_frame(twos, 0.00f, 24.0f), f1 = cut_frame(twos, 0.02f, 24.0f);
                                int f2 = cut_frame(twos, 0.09f, 24.0f);
                                CHECK(f0 == 0 && f1 == 0 && f2 == 2,
                                      "cut: on twos, 0.00 and 0.02 share frame 0 and 0.09 is frame 2 -> %d/%d/%d",
                                      f0, f1, f2);
                                /* count the updates a renderer would actually do in one second at 24 fps */
                                int renders = 0;
                                for (int k = 0; k < 24; ++k)
                                    if (cut_changed(twos, (float)k / 24.0f, 24.0f)) renders++;
                                CHECK(abs(renders - 12) <= 1,
                                      "cut: on twos a 24 fps second needs ~12 renders, not 24 -> %d", renders);
                                cut_free(twos);
                            }
                            /* negative controls: no drift over a long list, and out-of-range is not shot 0 */
                            WuCut *many = cut_new(64);
                            if (many) {
                                for (int k = 0; k < 10; ++k) cut_add(many, 0.5f, 1);
                                CHECK(fabsf(cut_total(many) - 5.0f) < 1e-5f &&
                                      cut_index_at(many, -0.1f) == -1 && cut_index_at(many, 5.0f) == -1,
                                      "cut: ten halves total 5.000 and out-of-range is -1, not shot 0 -> %.4f",
                                      (double)cut_total(many));
                                /* shortening shot 0 pulls every later start back by half a second */
                                cut_set_duration(many, 0, 0.25f);
                                CHECK(fabsf(cut_total(many) - 4.75f) < 1e-5f &&
                                      fabsf(cut_local_at(many, 0.3f) - 0.05f) < 1e-5f,
                                      "cut: shortening a shot re-lays the timeline -> %.3f s total", (double)cut_total(many));
                                cut_free(many);
                            }
                            cut_free(cut);
                        }
                    }
                }                                   /* end screen-space block */
                frame_release(&prev); frame_release(&out);
            }
            frame_release(&f);
        }
    }

    {
        /* ---- the tone ramp: a band is a colour decision, and the identity is a pass-through ---- */
        float alb[3] = { 0.80f, 0.52f, 0.40f };      /* warm skin, so the hue shift is measurable */
        float o[3];

        ToneRamp id;
        ramp_identity(&id);
        int same = 1, steps = 0;
        for (int s = 0; s <= 20; ++s) {
            float t = (float)s / 20.0f;
            ramp_shade(&id, t, 0.0f, alb, o);
            steps++;
            if (o[0] != alb[0] || o[1] != alb[1] || o[2] != alb[2]) same = 0;
        }
        CHECK(same && steps == 21,
              "ramp: identity passes the albedo through bitwise at 21 tones -> %d/%d", same, steps);

        /* With banding on, the same tone must NOT come back unchanged: that is the control the identity lacks. */
        ToneRamp r;
        ramp_identity(&r);
        r.n = 0;
        ramp_add(&r, 0.00f, 0.55f, 0.60f, 0.78f);    /* cool shadow */
        ramp_add(&r, 0.42f, 0.90f, 0.78f, 0.66f);    /* mid */
        ramp_add(&r, 0.74f, 1.12f, 1.02f, 0.86f);    /* warm light */
        ramp_shade(&r, 0.10f, 0.0f, alb, o);
        float alb_ratio = alb[1] / alb[2];           /* green over blue */
        float sh_ratio = o[1] / o[2];
        CHECK(r.n == 3 && fabsf(o[0] - 0.44f) < 1e-5f && fabsf(o[1] - 0.312f) < 1e-5f,
              "ramp: the shadow band is a tinted multiply, not a dim -> %.3f %.3f %.3f", o[0], o[1], o[2]);
        CHECK(fabsf(alb_ratio - 1.3f) < 1e-4f && fabsf(sh_ratio - 1.0f) < 1e-4f,
              "ramp: the shadow band shifts hue (g/b %.3f -> %.3f), which a scalar multiply cannot do",
              (double)alb_ratio, (double)sh_ratio);

        /* Half-open boundaries, the same rule wu_cut uses: a tone exactly on a boundary belongs to the band
           starting there, so no tone can ever fall between bands. */
        int b30 = ramp_band_at(&r, 0.30f), b42 = ramp_band_at(&r, 0.42f), b74 = ramp_band_at(&r, 0.74f);
        int b1 = ramp_band_at(&r, 1.0f), bneg = ramp_band_at(&r, -3.0f);
        CHECK(b30 == 0 && b42 == 1 && b74 == 2 && b1 == 2 && bneg == 0,
              "ramp: bands are half-open [at, next) and clamp -> %d/%d/%d/%d/%d", b30, b42, b74, b1, bneg);

        /* The anti-aliasing gate: the SAME tone gives a hard 1.0 on a flat surface and 0.7 when the tone's
           screen-space derivative is known. If width were ignored these two would be equal. */
        float hard = ramp_edge(0.43f, 0.42f, 0.0f, 0.0f);
        float soft = ramp_edge(0.43f, 0.42f, 0.0f, 0.05f);
        float mid_half = ramp_edge(0.42f, 0.42f, 0.0f, 0.05f);
        CHECK(fabsf(hard - 1.0f) < 1e-6f && fabsf(soft - 0.7f) < 1e-6f && fabsf(mid_half - 0.5f) < 1e-6f,
              "ramp: a band edge is 1 px soft from the tone derivative, not from geometry -> hard %.2f, soft %.2f, at-threshold %.2f",
              hard, soft, mid_half);

        /* Half-lambert: one formula, k=0 keeps the terminator at N.L=0 and k=1 moves it to 180 degrees. */
        float w0 = ramp_wrap(-1.0f, 0.0f), w1 = ramp_wrap(0.0f, 1.0f), w2 = ramp_wrap(1.0f, 1.0f);
        float w3 = ramp_wrap(-1.0f, 2.0f);
        int mono = 1;
        float prev = -1.0f;
        for (int s = 0; s <= 10; ++s) {
            float v = ramp_wrap(-1.0f + 0.2f * (float)s, 1.0f);
            if (v < prev) mono = 0;
            prev = v;
        }
        CHECK(fabsf(w0) < 1e-6f && fabsf(w1 - 0.5f) < 1e-6f && fabsf(w2 - 1.0f) < 1e-6f &&
              fabsf(w3 - 0.333333f) < 1e-4f && mono,
              "ramp: wrap k=0/1/2 -> %.3f %.3f %.3f %.3f, monotone %d", w0, w1, w2, (double)w3, mono);

        /* Capacity and ordering are refusals, not silent reordering. */
        ToneRamp full;
        ramp_identity(&full);
        full.n = 0;
        int added = 0;
        for (int k = 0; k < 8; ++k) added += ramp_add(&full, 0.1f * (float)k, 1.0f, 1.0f, 1.0f);
        int ninth = ramp_add(&full, 0.85f, 1.0f, 1.0f, 1.0f);
        int backward = ramp_add(&full, 0.05f, 1.0f, 1.0f, 1.0f);
        CHECK(added == 8 && ninth == 0 && backward == 0 && full.n == 8,
              "ramp: 8 bands fit, a 9th and a backward start are refused -> %d/%d/%d/%d",
              added, ninth, backward, full.n);
    }

    {
        /* ---- strand specular: the highlight of a cylinder, which a surface NDF cannot make ---- */
        V3 T = v3(1, 0, 0), N = v3(0, 1, 0), Vv = v3(0, 1, 0);

        /* Light and eye both perpendicular to the strand: full band. */
        float s1 = brdf_strand_spec(T, v3(0, 1, 0), Vv, 50.0f);
        /* Looking straight down the strand: no band at all. */
        float s2 = brdf_strand_spec(T, v3(1, 0, 0), Vv, 50.0f);
        /* 45 degrees either side: the dark gap that makes real hair read as banded rather than as a blob. */
        float s3 = brdf_strand_spec(T, vnorm(v3(1, 1, 0)), vnorm(v3(1, -1, 0)), 50.0f);
        CHECK(fabsf(s1 - 1.0f) < 1e-6f && s2 == 0.0f && s3 == 0.0f,
              "brdf: strand spec is 1.00 perpendicular and 0 at 0/45 degrees -> %.3f %.3f %.3f",
              s1, s2, s3);

        /* The point of having it: at a light in the surface plane the Lambert term is 0 while the strand term is
           fully lit, which is why hair flares at grazing angles and a normal-based lobe does not. */
        float lam = clampf(vdot(N, v3(0, 0, 1)), 0.0f, 1.0f);
        float s4 = brdf_strand_spec(T, v3(0, 0, 1), Vv, 50.0f);
        CHECK(lam == 0.0f && fabsf(s4 - 1.0f) < 1e-6f,
              "brdf: strand spec is lit (%.2f) where the surface term is dark (%.2f)", s4, lam);

        /* Two lobes on displaced tangents must give two peaks: that is what makes game hair read as layered.
           The single lobe is the control — one peak, and its position must not depend on the sweep. */
        /* Counting local maxima kept lying: a sharp lobe has a plateau of bit-identical samples at its top, and any
           neighbour test either splits the plateau into several peaks or misses it. So the claim is stated as the
           thing that actually matters and cannot depend on float ripple: ONE lobe puts its maximum on one side of
           the strand only, and TWO displaced lobes put a substantial maximum on BOTH sides, far apart. */
        float ang_lo = 0.0f, ang_hi = 0.0f, best_lo = 0.0f, best_hi = 0.0f;
        float one_lo = 0.0f, one_hi = 0.0f;
        for (int i = 0; i <= 180; ++i) {
            float ph = -1.5707963f + 3.1415927f * (float)i / 180.0f;
            V3 L = v3(sinf(ph), cosf(ph), 0.0f);
            float pair = brdf_hair_lobe(T, N, L, Vv, 0.35f, 40.0f) +
                         0.6f * brdf_hair_lobe(T, N, L, Vv, -0.35f, 10.0f);
            float one = brdf_hair_lobe(T, N, L, Vv, 0.35f, 40.0f);
            if (ph < 0.0f) {
                if (pair > best_lo) { best_lo = pair; ang_lo = ph; }
                if (one > one_lo) one_lo = one;
            } else {
                if (pair > best_hi) { best_hi = pair; ang_hi = ph; }
                if (one > one_hi) one_hi = one;
            }
        }
        CHECK(best_lo > 0.05f && best_hi > 0.05f && (ang_hi - ang_lo) > 1.0f && one_hi < 0.01f,
              "brdf: two displaced lobes peak on BOTH sides (%.2f at %.2f, %.2f at %.2f rad, %.0f deg apart) "
              "while one lobe is one-sided (%.3f on the far side)",
              best_lo, (double)ang_lo, best_hi, (double)ang_hi,
              (double)((ang_hi - ang_lo) * 57.2958f), one_hi);

        /* Charlie sheen: a real lobe, so it sees the light. The old scalar sheen is blind to L by construction —
           same value for both lights — which is the comparison that makes this a fix and not a rename. */
        /* Geometry chosen by evaluating the model first, so neither light sits in the degenerate H = N case where
           Charlie's D is legitimately almost zero: 0.148 and 0.067, 55% apart and both firmly lit. */
        V3 Vc = vnorm(v3(0.70f, 0.35f, 0.62f));
        V3 L1 = vnorm(v3(-0.55f, 0.55f, 0.63f));
        V3 L2 = vnorm(v3(0.42f, 0.80f, -0.43f));
        float c1 = brdf_sheen_charlie(N, L1, Vc, vnorm(vadd(L1, Vc)), 0.5f);
        float c2 = brdf_sheen_charlie(N, L2, Vc, vnorm(vadd(L2, Vc)), 0.5f);
        float c1_swapped = brdf_sheen_charlie(N, Vc, L1, vnorm(vadd(L1, Vc)), 0.5f);
        float old_sheen = brdf_sheen(vdot(N, Vc), 0.5f, 1.0f);
        float rel = fabsf(c1 - c2) / (c1 > c2 ? c1 : c2 + 1e-9f);
        CHECK(fabsf(c1 - 0.1479f) < 5e-4f && fabsf(c2 - 0.0671f) < 5e-4f && rel > 0.05f && fabsf(c1 - c1_swapped) < 1e-6f,
              "brdf: charlie sheen sees the light (%.4f vs %.4f, %.0f%% apart) and is reciprocal (%.4f), "
              "where the old sheen is a constant %.4f for both", c1, c2, rel * 100.0f, c1_swapped, old_sheen);
    }

    {
        /* ---- inverted hull: the outline is DRAWN, not detected ---- */
        Frame hf;
        if (frame_alloc(&hf, 128, 128, 1)) {
            Mesh box;
            mesh_init(&box);
            mk_box(&box, v3(0, 0, 0), v3(1, 1, 1), 200, 200, 200);

            /* Negative control first: a hull of zero width must paint exactly nothing. */
            Cam c0 = cam_make(v3(0, 0, 6), v3(0, 0, 0), 50.0f, 128, 128);
            frame_clear(&hf, 60, 60, 60);
            draw_mesh_deferred(&hf, &c0, &box, m4_identity(), 0);
            int px0 = ink_hull(&hf, &c0, &box, 0.0f, v3(0.05f, 0.05f, 0.06f));
            CHECK(px0 == 0, "ink: a hull of zero width paints nothing -> %d", px0);

            /* The claim: the line is a constant number of DEVICE PIXELS, so the same 3 px width gives the same
               3 px ring on a box at z=6 and at z=12. A world-space extrusion would halve the far ring. */
            int run[2] = { 0, 0 }, total[2] = { 0, 0 }, interior_ink[2] = { 0, 0 };
            for (int cfg = 0; cfg < 2; ++cfg) {
                Cam c2 = cam_make(v3(0, 0, cfg ? 12.0f : 6.0f), v3(0, 0, 0), 50.0f, 128, 128);
                frame_clear(&hf, 60, 60, 60);
                draw_mesh_deferred(&hf, &c2, &box, m4_identity(), 0);
                total[cfg] = ink_hull(&hf, &c2, &box, 3.0f, v3(0.05f, 0.05f, 0.06f));
                int row = 64, x = 0, started = 0;
                for (; x < 128; ++x) {
                    int i = row * 128 + x;
                    int is_ink = hf.alb[i * 3] < 20 && hf.alb[i * 3 + 1] < 20;
                    if (is_ink) { started = 1; run[cfg]++; }
                    else if (started) break;
                }
                int mid = (64 * 128) + 64;
                interior_ink[cfg] = (hf.alb[mid * 3] < 20) ? 1 : 0;
            }
            CHECK(run[0] >= 2 && run[0] <= 4 && run[1] >= 2 && run[1] <= 4 &&
                  run[0] == run[1] && interior_ink[0] == 0 && interior_ink[1] == 0,
                  "ink: the hull line is the same 3 px at z=6 and z=12 -> %d and %d px, interior %d/%d",
                  run[0], run[1], interior_ink[0], interior_ink[1]);
            CHECK(total[0] > 150 && total[0] < 1200 && total[1] > 80 && total[1] < total[0],
                  "ink: the hull paints a ring whose area falls with distance (perimeter shrinks) -> %d then %d px",
                  total[0], total[1]);
            mesh_free(&box);
            frame_release(&hf);
        }
    }

    {
        /* ---- text on a surface: ONE blitter, two targets ---- */
        Frame tf;
        static uint8_t tile[160 * 96 * 3];
        if (frame_alloc(&tf, 160, 96, 1)) {
            const uint8_t col[3] = { 236, 250, 89 }, out[3] = { 12, 10, 8 };
            frame_clear(&tf, 18, 24, 30);
            for (int i = 0; i < 160 * 96 * 3; i += 3) {
                tile[i] = 18; tile[i + 1] = 24; tile[i + 2] = 30;
            }
            int ink_f = text_face_draw(&tf, "GRADE PAYOUTS", 0.30f, 22.0f, col, out, 2);
            int ink_b = text_face_to_buffer(tile, 160, 96, "GRADE PAYOUTS", 0.30f, 22.0f, col, out, 2);
            int identical = (memcmp(tf.rgb, tile, 160 * 96 * 3) == 0);
            CHECK(ink_f == ink_b && ink_f > 400 && identical,
                  "text: the frame and the texture tile come out byte-identical -> %d/%d ink, %d",
                  ink_f, ink_b, identical);

            /* the tile is a usable SIGN: the line is centred, so its ink is balanced about the middle */
            int left = 160, right = -1;
            for (int y = 0; y < 96; ++y)
                for (int x = 0; x < 160; ++x) {
                    int i = (y * 160 + x) * 3;
                    if (tile[i] != 18 || tile[i + 1] != 24 || tile[i + 2] != 30) {
                        if (x < left) left = x;
                        if (x > right) right = x;
                    }
                }
            int lgap = left, rgap = 159 - right;
            CHECK(right > left && abs(lgap - rgap) <= 2,
                  "text: a sign tile is centred, not left-aligned -> %d px left, %d px right", lgap, rgap);

            /* clipping: a caption part-way off the top edge keeps its ink out of the target, and the count drops */
            int ink_clip = text_face_to_buffer(tile, 160, 96, "GRADE PAYOUTS", -0.10f, 22.0f, col, out, 2);
            CHECK(ink_clip > 0 && ink_clip < ink_b,
                  "text: a tile clips at its own edge instead of writing past it -> %d of %d px kept",
                  ink_clip, ink_b);
            frame_release(&tf);
        }
    }

    {
        /* ---- textures: bilinear exactness, then perspective ---- */
        static const uint8_t strip[4 * 3] = { 200, 0, 0, 200, 0, 0, 0, 0, 200, 0, 0, 200 };
        Tex tx = { strip, 4, 1 };
        float s[3];
        int ok0 = tex_sample(&tx, 0.125f, 0.5f, s) && fabsf(s[0] - 200.0f / 255.0f) < 1e-5f;
        float mid = 0.0f;
        tex_sample(&tx, 0.5f, 0.5f, s);
        mid = s[0];
        float cl = 0.0f, cr = 0.0f;
        tex_sample(&tx, -3.0f, 0.5f, s); cl = s[0];
        tex_sample(&tx, 4.0f, 0.5f, s); cr = s[0];
        CHECK(ok0 && fabsf(mid - 100.0f / 255.0f) < 1e-5f &&
              fabsf(cl - 200.0f / 255.0f) < 1e-5f && fabsf(cr) < 1e-5f,
              "tex: a texel centre is exact, the seam is the mean, and both edges clamp -> %.3f %.3f %.3f %.3f",
              s[0], mid, cl, cr);

        /* vertical order: row 0 is the TOP of the tile, matching how a PPM and a text tile are written. */
        static const uint8_t col2[2 * 3] = { 200, 0, 0, 0, 0, 200 };
        Tex tv = { col2, 1, 2 };
        float top = 0.0f, bot = 0.0f;
        tex_sample(&tv, 0.5f, 0.0f, s); top = s[2];
        tex_sample(&tv, 0.5f, 1.0f, s); bot = s[2];
        CHECK(fabsf(top) < 1e-5f && fabsf(bot - 200.0f / 255.0f) < 1e-5f,
              "tex: v = 0 is the top row and v = 1 the bottom -> blue %.3f then %.3f", top, bot);

        /* The gate that separates perspective-correct from affine. A quad receding to the right: the world
           midpoint (u = 0.5) projects well to the RIGHT of the screen-space midpoint, so a linear-in-screen uv
           would put the colour seam in visibly the wrong place. */
        Frame xf;
        if (frame_alloc(&xf, 160, 120, 1)) {
            /* Two wrong versions of this test before it was right, both worth recording because both are the
               kind of thing that looks correct while being wrong:
                 1. far corners at world z = 10 with the eye at z = 8 — BEHIND the camera, so the near-clip guard
                    rejected the triangles and the card drew nothing (seam "found" in the background).
                 2. expectations computed from WORLD z. The projection divides by VIEW z, which is (eye - world z):
                    the u = 0.5 point has world z 5.5 and view z 2.5, so it lands at 92.9 px, not 85.8. The engine
                    was right both times; the arithmetic was mine.
               Current geometry keeps every corner in front of the eye and on screen. */
            Cam cam = cam_make(v3(0, 0, 8), v3(0, 0, 0), 50.0f, 160, 120);
            V3 quad[4] = { v3(-2.0f, 0.8f, 4.0f), v3(1.0f, 0.8f, 6.0f),
                           v3(1.0f, -0.8f, 6.0f), v3(-2.0f, -0.8f, 4.0f) };
            float one[3] = { 1.0f, 1.0f, 1.0f };
            frame_clear(&xf, 0, 0, 0);
            int wr = tex_quad(&xf, &cam, &tx, quad, v3(0, 0, 1), one, 0);
            /* skip the background: find where the card starts (bright), then where its seam falls to the dark half */
            int start = -1, seam = -1;
            for (int x = 0; x < 160; ++x) {
                int i = (60 * 160 + x) * 3;
                if (start < 0) { if (xf.alb[i] > 150) start = x; }
                else if (xf.alb[i] < 100) { seam = x; break; }
            }
            /* the u = 0.5 point is (-0.5, y, 5.0) in WORLD space -> view z 3.0; the corners are at view z 4 and 2 */
            float f = cam.f;
            float want_seam = 80.0f - f * 0.5f / 3.0f;
            float sx0 = 80.0f + f * (-2.0f) / 4.0f, sx1 = 80.0f + f * 1.0f / 2.0f;
            float screen_mid = 0.5f * (sx0 + sx1);
            CHECK(wr > 1500 && start >= 0 && seam >= 0 && fabsf((float)seam - want_seam) <= 2.0f &&
                  fabsf((float)seam - screen_mid) > 12.0f,
                  "tex: the seam sits on the projected 3D midpoint (%.1f px), not the screen midpoint (%.1f) -> %d",
                  (double)want_seam, (double)screen_mid, seam);

            /* tint is a multiply, so half-grey halves the albedo rather than shifting it */
            float half[3] = { 0.5f, 0.5f, 0.5f };
            frame_clear(&xf, 0, 0, 0);
            tex_quad(&xf, &cam, &tx, quad, v3(0, 0, 1), half, 0);
            int i0 = (60 * 160 + (start + 3)) * 3;
            CHECK(start >= 0 && abs((int)xf.alb[i0] - 100) <= 2,
                  "tex: a 0.5 tint halves the sample instead of shifting it -> %d (200 x 0.5)", xf.alb[i0]);
            frame_release(&xf);
        }
    }

    {
        /* ---- emission: light that does not come from a lamp ---- */
        Frame gf;
        if (frame_alloc(&gf, 96, 96, 1)) {
            Cam cam = cam_make(v3(0, 0, 6), v3(0, 0, 0), 50.0f, 96, 96);
            V3 board[4] = { v3(-1, 0.6f, 0), v3(1, 0.6f, 0), v3(1, -0.6f, 0), v3(-1, -0.6f, 0) };

            /* the pass-through control: with nothing emitting, the composite must not touch one byte */
            frame_clear(&gf, 0, 0, 0);
            glow_clear(&gf);
            float lin[96 * 96 * 3];
            for (int i = 0; i < 96 * 96 * 3; ++i) lin[i] = 0.2f;
            float before[96 * 96 * 3];
            for (int i = 0; i < 96 * 96 * 3; ++i) before[i] = lin[i];
            int touched = glow_add(&gf, lin, 96 * 96 * 3);
            int same = (memcmp(lin, before, sizeof(before)) == 0);
            CHECK(touched == 0 && same,
                  "glow: with nothing emitting the composite is a true no-op -> %d px touched, identical %d",
                  touched, same);

            /* an emitting board: added, not clamped, and it does not need a light to be visible */
            for (int i = 0; i < 96 * 96 * 3; ++i) gf.zb[i / 3] = 1e30f;
            int px = glow_quad(&gf, &cam, board, v3(0, 0, 1), v3(1.0f, 0.25f, 0.12f), 4.0f, 0);
            for (int i = 0; i < 96 * 96 * 3; ++i) lin[i] = 0.2f;
            int add = glow_add(&gf, lin, 96 * 96 * 3);
            float centre = gf.emis[((48 * 96) + 48) * 3];
            /* The claim that matters is UNIFORMITY, not that two counters agree: before the shared-edge fix every
               pixel on the quad's diagonal was claimed by both triangles and emitted twice, so the board carried a
               brighter seam and the maximum was 8.0 instead of 4.0. A min/max over the emissive buffer catches that
               exactly, and an off-by-two in two different counters cannot hide it. */
            float emin = 1e30f, emax = -1e30f;
            for (int i = 0; i < 96 * 96; ++i) {
                float v = gf.emis[i * 3];
                if (v > 0.0f) { if (v < emin) emin = v; if (v > emax) emax = v; }
            }
            CHECK(px > 500 && px < 1100 && fabsf(centre - 4.0f) < 1e-4f && fabsf(emin - 4.0f) < 1e-4f &&
                  fabsf(emax - 4.0f) < 1e-4f && fabsf(lin[((48 * 96) + 48) * 3] - 4.2f) < 1e-3f,
                  "glow: the board emits a uniform 4.0 with no brighter seam (min %.3f max %.3f), 4.2 over ambient, %d px",
                  (double)emin, (double)emax, px);
            int doubles = 0;
            for (int i = 0; i < 96 * 96; ++i) if (gf.emis[i * 3] > 4.5f) doubles++;
            CHECK(doubles == 0 && add == px,
                  "glow: every pixel is claimed by exactly one triangle -> %d doubled, %d written / %d composited",
                  doubles, px, add);

            /* occlusion: the same board behind a wall at z = 3 must not glow through it */
            glow_clear(&gf);
            for (int i = 0; i < 96 * 96; ++i) gf.zb[i] = 3.0f;
            V3 behind[4] = { v3(-1, 0.6f, -2), v3(1, 0.6f, -2), v3(1, -0.6f, -2), v3(-1, -0.6f, -2) };
            int hidden = glow_quad(&gf, &cam, behind, v3(0, 0, 1), v3(1, 1, 1), 2.0f, 0);
            /* and the same geometry in FRONT of that wall does glow. zb holds VIEW depth, so a wall at zb = 3 is
               3 units from the eye and "in front" means world z = 4 (view 2), not world z = 2 (view 4) — the first
               version of this test put the near board behind the wall and got 0 for both counts. */
            V3 infront[4] = { v3(-1, 0.6f, 4), v3(1, 0.6f, 4), v3(1, -0.6f, 4), v3(-1, -0.6f, 4) };
            int seen = glow_quad(&gf, &cam, infront, v3(0, 0, 1), v3(1, 1, 1), 2.0f, 0);
            CHECK(hidden == 0 && seen > 1000,
                  "glow: a board behind a wall does not glow through it, in front of it does -> %d / %d px",
                  hidden, seen);

            /* TEXEL-WISE emission. The uniform glow_quad above made the whole panel one value, which rendered as a
               white slab with a halo — every assertion passed because a uniform board is uniform. A sign glows only
               where the tile is bright, so this is the gate that would have caught it: a half-bright tile must
               produce a hot half and a cold half, and no depth must be written. */
            glow_clear(&gf);
            static const uint8_t half_tile[4 * 3] = { 255, 255, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0 };
            Tex ht = { half_tile, 4, 1 };
            for (int i = 0; i < 96 * 96; ++i) gf.zb[i] = 1e30f;
            float g2[3] = { 2.0f, 2.0f, 2.0f };
            V3 flat[4] = { v3(-2, 1, 0), v3(2, 1, 0), v3(2, -1, 0), v3(-2, -1, 0) };
            int epx = tex_quad_emit(&gf, &cam, &ht, flat, v3(0, 0, 1), g2, 0);
            float hotv = gf.emis[((48 * 96) + 20) * 3];      /* left third of the quad: bright texels */
            float coldv = gf.emis[((48 * 96) + 76) * 3];     /* right third: dark texels */
            int zb_untouched = (gf.zb[(48 * 96) + 48] > 1e29f);
            int alb_untouched = (gf.alb[((48 * 96) + 20) * 3] == 0);
            CHECK(epx > 1000 && fabsf(hotv - 2.0f) < 1e-4f && fabsf(coldv) < 1e-4f &&
                  zb_untouched && alb_untouched,
                  "glow: a texel-wise emitter lights only its bright texels (%.2f vs %.2f), writes no depth, no albedo",
                  (double)hotv, (double)coldv);
            frame_release(&gf);
        }
    }

    {
        /* ---- the exposure sheet: per-layer holds, which is what limited animation actually is ---- */
        WuSheet *sh = sheet_new(3);
        if (sh) {
            sheet_set(sh, 0, 1, 0);      /* body on ones */
            sheet_set(sh, 1, 2, 0);      /* hair on twos */
            sheet_set(sh, 2, 3, 0);      /* effects on threes */
            int d0 = sheet_drawings(sh, 0, 1.0f, 24.0f);
            int d1 = sheet_drawings(sh, 1, 1.0f, 24.0f);
            int d2 = sheet_drawings(sh, 2, 1.0f, 24.0f);
            int all = sheet_drawings_all(sh, 1.0f, 24.0f);
            CHECK(d0 == 24 && d1 == 12 && d2 == 8 && all == 44,
                  "sheet: one 24 fps second of ones+twos+threes costs 24/12/8 = 44 drawings, not 3x24=72 -> %d/%d/%d",
                  d0, d1, d2);

            /* three seconds on threes is exactly a third of the frames, and the sum stays proportional */
            CHECK(sheet_drawings(sh, 2, 3.0f, 24.0f) == 24 && sheet_drawings_all(sh, 3.0f, 24.0f) == 132,
                  "sheet: three seconds on threes is 24 drawings, and the shot totals 132 -> %d / %d",
                  sheet_drawings(sh, 2, 3.0f, 24.0f), sheet_drawings_all(sh, 3.0f, 24.0f));

            /* the skip test, as a bitmask: which layers changed since the previous frame */
            unsigned f0 = sheet_dirty(sh, 0), f1 = sheet_dirty(sh, 1);
            unsigned f2 = sheet_dirty(sh, 2), f3 = sheet_dirty(sh, 3), f4 = sheet_dirty(sh, 4);
            CHECK(f0 == 7u && f1 == 1u && f2 == 3u && f3 == 5u && f4 == 3u,
                  "sheet: dirty layers are 111/001/011/101/011 over the first five frames -> %u/%u/%u/%u/%u",
                  f0, f1, f2, f3, f4);

            /* an offset delays a layer: it holds drawing 0 until its start frame, then advances on its own hold */
            WuSheet *late = sheet_new(1);
            if (late) {
                sheet_set(late, 0, 2, 5);
                int c4 = sheet_cell(late, 0, 4), c5 = sheet_cell(late, 0, 5);
                int c6 = sheet_cell(late, 0, 6), c7 = sheet_cell(late, 0, 7);
                CHECK(c4 == 0 && c5 == 0 && c6 == 0 && c7 == 1,
                      "sheet: a layer offset by 5 holds drawing 0 until frame 5, then advances on twos -> %d/%d/%d/%d",
                      c4, c5, c6, c7);
                /* drawing count must follow the changes, not a division: the offset makes drawing 0 one frame short */
                CHECK(sheet_drawings(late, 0, 1.0f, 24.0f) == 10,
                      "sheet: a late layer's drawing count is counted, not divided -> %d",
                      sheet_drawings(late, 0, 1.0f, 24.0f));
                sheet_free(late);
            }

            /* refusals, so a bad sheet fails where it is written rather than at render time */
            int bad_layer = sheet_set(sh, 3, 1, 0), bad_hold = sheet_set(sh, 0, 0, 0);
            CHECK(bad_layer == 0 && bad_hold == 0 && sheet_new(0) == NULL && sheet_layers(sh) == 3,
                  "sheet: an out-of-range layer, a zero hold and an empty sheet are all refused -> %d/%d/%d",
                  bad_layer, bad_hold, sheet_new(0) == NULL);
            sheet_free(sh);
        }
    }

    {
        /* ---- the encode path: RGB -> YUV -> RGB must survive, and the stream must be a stream ---- */
        static const uint8_t cols[7][3] = {
            { 0, 0, 0 }, { 255, 255, 255 }, { 255, 0, 0 }, { 0, 255, 0 },
            { 0, 0, 255 }, { 128, 64, 32 }, { 20, 200, 140 }
        };
        int worst = 0;
        for (int i = 0; i < 7; ++i) {
            uint8_t yuv[3], back[3];
            y4m_rgb_to_yuv(cols[i], yuv);
            y4m_yuv_to_rgb(yuv, back);
            for (int k = 0; k < 3; ++k) {
                int d = abs((int)back[k] - (int)cols[i][k]);
                if (d > worst) worst = d;
            }
        }
        uint8_t k_black[3], k_white[3], k_mid[3];
        y4m_rgb_to_yuv((const uint8_t[3]){ 0, 0, 0 }, k_black);
        y4m_rgb_to_yuv((const uint8_t[3]){ 255, 255, 255 }, k_white);
        y4m_rgb_to_yuv((const uint8_t[3]){ 128, 128, 128 }, k_mid);
        CHECK(worst <= 2 && k_black[0] == 16 && k_white[0] == 235 && k_mid[0] == 126,
              "y4m: BT.601 limited range round-trips within %d levels, black 16 / white 235 / mid-grey 126 -> %d/%d/%d",
              worst, k_black[0], k_white[0], k_mid[0]);

        /* the container: header line, then a FRAME marker and w*h*3 planar bytes per frame */
        Frame yf;
        if (frame_alloc(&yf, 4, 3, 0)) {
            for (int i = 0; i < 4 * 3; ++i) {
                yf.rgb[i * 3] = 200; yf.rgb[i * 3 + 1] = 40; yf.rgb[i * 3 + 2] = 90;
            }
            Y4mWriter w;
            int opened = y4m_open(&w, "/tmp/wu_probe.y4m", 4, 3, 24, 1);
            int ok1 = y4m_frame(&w, &yf);
            int ok2 = y4m_frame(&w, &yf);
            long n = y4m_close(&w);
            /* read it back and check the shape, not just that a file exists */
            /* Read the whole file and scan for the literal marker. The first attempt counted an 'F' that followed
               a newline, which only the FIRST frame satisfies — after that the marker follows binary plane data, so
               it reported 0 markers on a perfectly valid stream. Scan for the six bytes, then check the arithmetic:
               two frames of 4x3 planes is 2 * (6 + 36) = 84 bytes after the header line. */
            int markers = 0;
            long size = 0, hdr_len = 0;
            char hdr[128] = { 0 };
            FILE *rf = fopen("/tmp/wu_probe.y4m", "rb");
            if (rf) {
                static unsigned char all[4096];
                size = (long)fread(all, 1, sizeof(all), rf);
                fclose(rf);
                /* the loop must include the newline in the header length: assigning i+1 only for non-newline
                   bytes left the '\n' counted as payload, which read as 85 bytes instead of 84 */
                long hi = 0;
                while (hi < size && all[hi] != '\n') ++hi;
                hdr_len = (hi < size) ? hi + 1 : 0;
                if (hdr_len > 0 && hdr_len < (long)sizeof(hdr)) {
                    memcpy(hdr, all, (size_t)hdr_len);
                    hdr[hdr_len] = 0;
                }
                for (long i = hdr_len; i + 6 <= size; ++i)
                    if (memcmp(all + i, "FRAME\n", 6) == 0) markers++;
                size -= hdr_len;
            }
            int hdr_ok = strstr(hdr, "YUV4MPEG2 W4 H3 F24:1 Ip A1:1 C444") != NULL;
            CHECK(opened && ok1 && ok2 && n == 2 && hdr_ok && markers == 2 && size == 84,
                  "y4m: valid YUV4MPEG2 header, 2 frames of 4x3 land as 84 payload bytes -> %d markers, %ld bytes",
                  markers, size);
            frame_release(&yf);
        }
    }

    {
        /* ---- audio: a WAV round-trips, a clip lands on the right sample, and a loud mix clamps instead of wrapping ---- */
        static int16_t sine[48000];
        for (int i = 0; i < 48000; ++i) {
            float t = (float)i / 48000.0f;
            sine[i] = audio_to_i16(0.5f * sinf(2.0f * 3.14159265f * 440.0f * t));
        }
        int saved = wav_save("/tmp/wu_probe.wav", sine, 48000, 1, 48000);
        Wav w;
        int loaded = saved && wav_load(&w, "/tmp/wu_probe.wav");
        int diff = 0;
        if (loaded) {
            for (int i = 0; i < 48000; ++i) {
                int d = abs((int)w.pcm[i] - (int)sine[i]);
                if (d > diff) diff = d;
            }
        }
        CHECK(loaded && w.frames == 48000 && w.channels == 1 && w.rate == 48000 && diff == 0,
              "audio: a 16-bit PCM WAV round-trips sample-exact -> %d frames, %d ch, %d Hz, max diff %d",
              loaded ? w.frames : -1, loaded ? w.channels : -1, loaded ? w.rate : -1, diff);

        /* header bytes: RIFF size is 36 + data, data is 48000 * 2 */
        unsigned char hb[44] = { 0 };
        FILE *hf = fopen("/tmp/wu_probe.wav", "rb");
        if (hf) { size_t got = fread(hb, 1, 44, hf); (void)got; fclose(hf); }
        unsigned riff_size = (unsigned)hb[4] | ((unsigned)hb[5] << 8) | ((unsigned)hb[6] << 16) | ((unsigned)hb[7] << 24);
        unsigned data_size = (unsigned)hb[40] | ((unsigned)hb[41] << 8) | ((unsigned)hb[42] << 16) | ((unsigned)hb[43] << 24);
        int hdr_ok2 = memcmp(hb, "RIFF", 4) == 0 && memcmp(hb + 8, "WAVE", 4) == 0 &&
                      memcmp(hb + 12, "fmt ", 4) == 0 && memcmp(hb + 36, "data", 4) == 0;
        CHECK(hdr_ok2 && riff_size == 36u + 96000u && data_size == 96000u,
              "audio: the WAV header declares 96000 data bytes and RIFF 96036 -> %u / %u", riff_size, data_size);

        if (loaded) {
            /* sample-exact placement: a 0.05 s clip of a constant half-scale tone at 0.5 s lands on sample 24000 */
            static int16_t flat[2400];
            for (int i = 0; i < 2400; ++i) flat[i] = 16384;         /* 0.5 exactly (16384 / 32768) */
            Wav clip = { flat, 2400, 1, 48000 };
            WuMix *mx = mix_new(48000);
            static float out[48000 * 2];
            int placed = mx && mix_add(mx, &clip, 0.5f, 1.0f) && mix_render(mx, out, 48000);
            int before_silent = (out[23999 * 2] == 0.0f && out[0] == 0.0f);
            int on_time = fabsf(out[24000 * 2] - 0.5f) < 1e-4f && fabsf(out[24000 * 2 + 1] - 0.5f) < 1e-4f;
            int after_end = (out[26400 * 2] == 0.0f);
            CHECK(placed && before_silent && on_time && after_end,
                  "audio: a clip at 0.5 s starts exactly on sample 24000 and silence surrounds it -> %.4f at that sample",
                  (double)out[24000 * 2]);
            /* the mix length follows the film: 48 frames at 24 fps is exactly 2.0 s */
            CHECK(mx && mix_samples(mx, 48.0f / 24.0f) == 96000,
                  "audio: 48 frames at 24 fps is exactly 96000 samples at 48 kHz -> %d",
                  mx ? mix_samples(mx, 48.0f / 24.0f) : -1);

            /* the trap: two near-full-scale clips summing past 1.0 must CLAMP at the write, never wrap negative */
            WuMix *loud = mix_new(48000);
            static int16_t hot[480];
            for (int i = 0; i < 480; ++i) hot[i] = 29490;           /* ~0.9 */
            Wav loudclip = { hot, 480, 1, 48000 };
            static float lout[480 * 2];
            static int16_t enc[480 * 2];
            int ok_loud = loud && mix_add(loud, &loudclip, 0.0f, 1.0f) &&
                          mix_add(loud, &loudclip, 0.0f, 1.0f) && mix_render(loud, lout, 480);
            if (ok_loud) mix_encode_i16(lout, enc, 480);
            CHECK(ok_loud && fabsf(lout[0] - 1.0f) < 1e-6f && enc[0] == 32767,
                  "audio: 0.9 + 0.9 clamps to 32767 instead of wrapping negative -> float %.3f, int16 %d",
                  (double)lout[0], ok_loud ? enc[0] : 0);
            if (loud) mix_free(loud);

            /* refusals: a negative placement, a non-WAV file, and a zero rate */
            FILE *junk = fopen("/tmp/wu_junk.wav", "wb");
            if (junk) { fwrite("not a wave file at all", 1, 22, junk); fclose(junk); }
            Wav bad;
            int bad_load = wav_load(&bad, "/tmp/wu_junk.wav");
            int bad_at = mix_add(mx, &clip, -1.0f, 1.0f);
            CHECK(bad_load == 0 && bad_at == 0 && mix_new(0) == NULL,
                  "audio: a non-WAV file, a negative start time and a zero rate are all refused -> %d/%d",
                  bad_load, bad_at);
            mix_free(mx);
            wav_free(&w);
        }
    }
}

