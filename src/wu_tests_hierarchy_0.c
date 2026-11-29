/* wu_tests_hierarchy_0 — test blocks 1..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_hierarchy_0(void)
{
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
    {
        long f1, f2, f3;
        float t1 = run_fixed(30, 2.0f, -1, &f1);
        float t2 = run_fixed(60, 2.0f, -1, &f2);
        float t3 = run_fixed(30, 2.0f, 10, &f3);
        CHECK(fabsf(t1 - t2) < 0.05f, "engine: same wall time, same simulated time -> %.3f vs %.3f", t1, t2);
        CHECK(fabsf(t1 - t3) < 0.10f, "engine: a hitch does not teleport -> %.3f vs %.3f", t1, t3);
    }
    wu_test_hierarchy_0_tail();   /* the tail of this unit lives in wu_tests_hierarchy_0_tail.c */
    wu_test_hierarchy_0_b();   /* the tail of this unit lives in wu_tests_hierarchy_0_b.c */
}
