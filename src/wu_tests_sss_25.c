/* wu_test_sss_25 — surface-level shading probes: normals, derivatives, edge cases.

   Split out of wu_tests_pcf_1.c (483 lines), which held eleven independent `{ int w, h; Frame f; if (frame_alloc(...)) }`
   scopes in one function. Each scope declared its own size and frames, so the seams are structural: nothing here reads
   a variable from a sibling scope. Boundaries were found by counting braces with comments and string literals stripped —
   the naive count is wrong in this file too, because the CHECK format strings contain braces. */
#include "wu_tests.h"

void wu_test_sss_25(void)
{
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
        CHECK0(found != NULL, "hierarchy: find works 400 levels deep");
        node_update(root, m4_identity());
        CHECK(found && fabsf(found->world.m[7] - 4.0f) < 1e-3f,
              "hierarchy: 400 accumulated transforms stay accurate -> y %.4f want 4.0", found ? found->world.m[7] : -1.0f);
        node_free(root);
    }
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
        CHECK0(fabsf(measure(panel, p).h - 1.7f) < 1e-5f, "layout: measure ignores the extent it is given");
        node_free(panel);
    }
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
}
