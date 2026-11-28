/* wu_tests_pcf_1 — test blocks 2..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

/* Sharpness = sum of SQUARED horizontal gradient over a +-5 px window: wide enough to hold the stripe edge, narrow
   enough never to reach the card's silhouette (background at infinity is always blurred, which is what made an
   earlier +-20 window report a 50% loss on a pixel that never changed).
   Total variation is useless here: a box blur spreads a step but conserves total variation (measured 3034 of 3075,
   a 1% "collapse"), while the squared gradient drops with the peak — which is what focus actually is.
   This was a `({ ... })` statement-expression macro, a GNU extension. A static function is C11, is not expanded at
   every call site, and can be stepped through in a debugger. */
static float tv_at(const Frame *f, int w, int h, int cx, int cy)
{
    float tv = 0.0f;
    for (int yy = cy - 5; yy <= cy + 5; ++yy) {
        if (yy < 0 || yy >= h) continue;
        for (int xx = cx - 5; xx < cx + 5; ++xx) {
            if (xx < 0 || xx + 1 >= w) continue;
            int p0 = (yy * w + xx) * 3, p1 = p0 + 3;
            float dd = (float)f->rgb[p0] - (float)f->rgb[p1];
            tv += dd * dd;
        }
    }
    return tv;
}

void wu_test_pcf_1(void)
{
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
                /* capture with the sampler the SHADER runs, including the receiver's normal offset. Capturing with
                   the un-offset shadow_at_taps made this invariant compare two different functions: a pixel whose
                   1-tap and 9-tap terms agreed could still shade differently, because the offset had moved both
                   samples into different texels than the capture predicted. */
                V3 nn = v3(a.gnrm[i * 3], a.gnrm[i * 3 + 1], a.gnrm[i * 3 + 2]);
                s1[i] = cov ? shadow_at_n_taps(&a, wp, nn, 1, 1.0f) : 1.0f;
                s9[i] = cov ? shadow_at_n_taps(&b, wp, nn, 9, 1.0f) : 1.0f;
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
    {
        int w = 240, h = 240;
        Frame f;
        memset(&f, 0, sizeof(f));
        /* forward frame: the dof pass blurs the colour buffer, so it must exist */
        if (!frame_alloc(&f, w, h, 0)) { CHECK0(0, "dof: frame_alloc failed"); return; }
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
        float near_before = tv_at(&f, w, h, (int)sx_near, (int)sy_near);
        float far_before  = tv_at(&f, w, h, (int)sx_far, (int)sy_far);

        DofParams dp = {6.0f, 2.5f, 8.0f, 3};
        CHECK0(dof_pass(&f, dp) == 1, "dof: pass runs on a 240x240 frame");
        float near_after = tv_at(&f, w, h, (int)sx_near, (int)sy_near);
        float far_after  = tv_at(&f, w, h, (int)sx_far, (int)sy_far);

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
}
