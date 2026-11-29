/* wu_tests_hierarchy_0_b — the tail of wu_test_hierarchy_0, moved out because the unit had grown past the ceiling the doctrine sets for a test function.
   Cut at a top-level block boundary, in call order, so the suite's output is unchanged. Called by its parent unit. */
#include "wu_tests.h"

void wu_test_hierarchy_0_b(void)
{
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
