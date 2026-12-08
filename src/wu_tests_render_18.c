/* wu_tests_render_18 — render: a scene draws, and an empty scene draws only clear colour.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_render_18(void)
{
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
            f.lights[0] = v3(0, 0, 2); f.lint[0] = 8.0f;   /* was 1.0: point attenuation 1/(1+d^2) at 5 m
                                                           left the card at ~13% and red <= 28, under the
                                                           test's own >45 measurement threshold */
            Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);

            /* render_scene_mt clears to its own background (26,30,40) before drawing, so "did anything
               land" has to be measured above that, not above black */
            f.alpha_ref = 128;
            render_scene_mt(&f, &cam, &s, 2, 0);
            int cut_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) cut_px++;
            CHECK(cut_px == 0, "alpha: a fragment under the reference is discarded -> %d px", cut_px);

            /* the same quad, opaque enough to survive */
            (*mesh_at(&card->mesh, 0)).alpha = 200;
            frame_clear(&f, 0, 0, 0);
            render_scene_mt(&f, &cam, &s, 2, 0);
            int keep_px = 0;
            for (int i = 0; i < w * h; ++i) if (f.rgb[i * 3] > 45) keep_px++;
            CHECK(keep_px > 500, "alpha: a fragment above the reference is drawn -> %d px", keep_px);

            /* negative control: with the test off, alpha 40 geometry still draws */
            (*mesh_at(&card->mesh, 0)).alpha = 40;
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
}
