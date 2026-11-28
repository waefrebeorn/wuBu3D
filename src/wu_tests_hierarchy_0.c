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
    {
        int kinds[7] = {EASE_LINEAR, EASE_IN, EASE_OUT, EASE_INOUT, EASE_BACK, EASE_ELASTIC, EASE_BOUNCE};
        int ends_ok = 1;
        for (int i = 0; i < 7; ++i) {
            if (fabsf(ease(0.0f, kinds[i])) > 1e-5f || fabsf(ease(1.0f, kinds[i]) - 1.0f) > 1e-5f) ends_ok = 0;
        }
        CHECK0(ends_ok, "ease: all 7 curves hit 0 and 1 exactly");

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
        CHECK0(b1.x == b2.x && b1.y == b2.y, "boil: same frame and seed reproduce exactly");
        CHECK(b1.x != b3.x || b1.y != b3.y, "boil: consecutive frames differ -> (%.4f %.4f) vs (%.4f %.4f)",
              b1.x, b1.y, b3.x, b3.y);
        int bounded = 1;
        for (uint32_t f = 0; f < 200; ++f) {
            V3 b = boil_offset(f, 7, 0.02f);
            if (fabsf(b.x) > 0.0201f || fabsf(b.y) > 0.0201f) bounded = 0;
        }
        CHECK0(bounded, "boil: stays inside its amplitude over 200 frames");
    }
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
            CHECK0(head->child && head->child->sibling && head->child->sibling->sibling,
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
            grade_pass(&f, grade_day());
            CHECK(f.rgb[i_mid * 3] == before[0] && f.rgb[i_mid * 3 + 1] == before[1],
                  "grade: DAY is identity -> %d/%d", f.rgb[i_mid * 3], before[0]);
            grade_pass(&f, grade_night());
            int r2 = f.rgb[i_mid * 3], b2 = f.rgb[i_mid * 3 + 2];
            CHECK(r2 < before[0] && b2 >= before[2] * 0.5f && (float)b2 / (float)(r2 + 1) >
                  (float)before[2] / (float)(before[0] + 1),
                  "grade: NIGHT darkens and cools -> r %d->%d, blue/red %.2f -> %.2f",
                  before[0], r2, (float)before[2] / (float)(before[0] + 1), (float)b2 / (float)(r2 + 1));
            frame_release(&f);
            node_free(s.root);
        }
    }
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
}
