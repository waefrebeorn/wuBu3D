/* wu_tests_ink_shadow_8 — ink that survives a shadow.
   Item 4 of the workqueue: a multiplier can only remove the value a pixel has, so on a surface the
   shade pass already pushed to black the line removes nothing and disappears. The gate measures the
   pass's own mask (f->inkm) inside the shadow footprint, on a black cube — a cube because its 90-degree
   edges put ink in the middle of a face, where a black surface really is 0; a sphere's 18-degree
   segments never trip the normal test and its silhouettes all carry the rim lift. */
#include "wu_tests.h"
#include "wu_ink.h"

static double t_lum(int r, int g, int b) { return 0.2126 * r + 0.7152 * g + 0.0722 * b; }

void wu_test_ink_shadow_8(void)
{
    {
        /* the rule itself, without a scene: darken while subtraction can be seen, reflect when it cannot */
        Frame f;
        memset(&f, 0, sizeof(f));
        f.ink_min_contrast = 14.0f;
        float a1 = ink_apply(&f, 200.0f, 0.75f, 1.0f);
        float a2 = ink_apply(&f, 0.0f, 0.75f, 1.0f);
        float a3 = ink_apply(&f, 60.0f, 0.75f, 1.0f);
        float a4 = ink_apply(&f, 60.0f, 0.75f, 0.22f);   /* far line: its floor thins with the weight */
        f.ink_min_contrast = 0.0f;
        float a5 = ink_apply(&f, 40.0f, 0.75f, 1.0f);    /* floor off = the old multiply, exactly */
        CHECK(a1 == 50.0f, "ink shadow: a lit pixel still just darkens -> %.1f (want 50.0)", a1);
        CHECK(fabsf(a2 - 14.0f) < 1e-4f, "ink shadow: a black pixel is lifted by the floor -> %.1f (want 14.0)", a2);
        CHECK(fabsf(a3 - 15.0f) < 1e-4f, "ink shadow: 60 is dark enough to subtract, not to lift -> %.1f (want 15.0)", a3);
        CHECK(fabsf(a4 - 50.1f) < 1e-2f, "ink shadow: a far line is thinned by weight, not lifted -> %.1f (want 50.1)", a4);
        CHECK(fabsf(a5 - 10.0f) < 1e-4f, "ink shadow: floor 0 is the old multiply -> %.1f (want 10.0)", a5);
        /* and it never turns a line on a mid-grown surface into a highlight */
        int lifted_bright = 0;
        for (int s = 5; s <= 100; ++s)
            for (int v = 64; v <= 255; v += 7)
                if (ink_apply(&f, (float)v, s / 100.0f, 1.0f) > (float)v) lifted_bright++;
        f.ink_min_contrast = 14.0f;
        for (int s = 5; s <= 100; ++s)
            for (int v = 64; v <= 255; v += 7)
                if (ink_apply(&f, (float)v, s / 100.0f, 1.0f) > (float)v) lifted_bright++;
        CHECK(lifted_bright == 0, "ink shadow: no pixel above 64 is ever brightened by the line -> %d", lifted_bright);
    }
    {
        int w = 320, h = 320;
        Frame f;
        if (!frame_alloc(&f, w, h, 1)) { CHECK(0, "ink shadow: frame_alloc failed"); return; }
        f.lights[0] = v3(0.0f, 4.0f, 0.6f);
        f.lint[0] = 18.0f;
        Scene s;
        memset(&s, 0, sizeof(s));
        s.root = node_new("r", v3(0, 0, 0));
        Node *fl = node_new("floor", v3(0, 0, 0));
        fl->has_mesh = 1;
        mk_box(&fl->mesh, v3(0, -0.05f, 0), v3(2.5f, 0.05f, 2.5f), 40, 40, 40);
        node_add(s.root, fl);
        Node *cube = node_new("cube", v3(0, 0.6f, 0));   /* albedo 0: a black object in a shadow */
        cube->has_mesh = 1;
        mk_box(&cube->mesh, v3(0, 0, 0), v3(0.55f, 0.6f, 0.55f), 0, 0, 0);
        node_add(s.root, cube);
        scene_update(&s);

        int texels = shadow_build(&f, &s, f.lights[0], v3(0, 0, 0), 256, 80.0f, 0.02f);
        f.shadow.pcf = 9;
        Cam cam = cam_make(v3(0.0f, 2.2f, 3.4f), v3(0, 0.3f, 0), 50.0f, w, h);
        render_scene_mt(&f, &cam, &s, 1, 1);

        size_t n = (size_t)w * h;
        uint8_t *base = (uint8_t *)malloc(n * 3);
        float *sh = (float *)malloc(n * sizeof(float));
        memcpy(base, f.rgb, n * 3);
        for (size_t i = 0; i < n; ++i)
            sh[i] = f.zb[i] < 1e30f ? shadow_at(&f, v3(f.gwp[i * 3], f.gwp[i * 3 + 1], f.gwp[i * 3 + 2])) : 1.0f;

        /* ---- the engine as it should be ---- */
        f.ink_min_contrast = 14.0f;
        memset(f.inkm, 0, n);
        int painted = ink_pass(&f, 0.02f, 0.86f, 0.75f);
        int mask_n = 0;
        for (size_t i = 0; i < n; ++i) mask_n += f.inkm[i] != 0;
        int in = 0, black = 0, low = 0, invis = 0, lit_up = 0;
        double mn = 1e9, mean = 0;
        for (size_t i = 0; i < n; ++i) {
            if (!f.inkm[i]) continue;
            double l0 = t_lum(base[i * 3], base[i * 3 + 1], base[i * 3 + 2]);
            double l1 = t_lum(f.rgb[i * 3], f.rgb[i * 3 + 1], f.rgb[i * 3 + 2]);
            double c = fabs(l0 - l1);
            if (sh[i] < 0.9f) {
                in++; mean += c;
                if (c < mn) mn = c;
                if (c < 8.0) low++;
                if (c < 0.5) invis++;
                if (l0 < 0.5) black++;
            }
            if (l0 >= 64.0 && l1 > l0) lit_up++;
        }
        if (in) mean /= in;
        CHECK(texels > 1000 && painted > 300 && mask_n == painted,
              "ink shadow: the pass publishes what it drew -> %d texels, %d px, mask %d", texels, painted, mask_n);
        CHECK(in > 150 && black > 100,
              "ink shadow: the line crosses the shadow and a black face -> %d px in footprint, %d on black",
              in, black);
        CHECK(mn > 8.0, "ink shadow: every shadowed ink px keeps its contrast -> min %.1f levels (floor 8)", mn);
        CHECK(mean > 12.0, "ink shadow: the shadowed line is not merely legible, it reads -> mean %.1f levels", mean);
        CHECK(low == 0 && invis == 0,
              "ink shadow: no shadowed ink px falls under 8, none is invisible -> %d under, %d invisible",
              low, invis);
        CHECK(lit_up == 0, "ink shadow: the lift never brightens a lit surface -> %d px", lit_up);

        /* ---- the same frame with the floor off: the defect, measured ---- */
        memcpy(f.rgb, base, n * 3);
        memset(f.inkm, 0, n);
        f.ink_min_contrast = 0.0f;
        int painted_old = ink_pass(&f, 0.02f, 0.86f, 0.75f);
        int in_old = 0, invis_old = 0, low_old = 0;
        double mn_old = 1e9;
        for (size_t i = 0; i < n; ++i) {
            if (!f.inkm[i] || sh[i] >= 0.9f) continue;
            double l0 = t_lum(base[i * 3], base[i * 3 + 1], base[i * 3 + 2]);
            double l1 = t_lum(f.rgb[i * 3], f.rgb[i * 3 + 1], f.rgb[i * 3 + 2]);
            double c = fabs(l0 - l1);
            in_old++;
            if (c < mn_old) mn_old = c;
            if (c < 8.0) low_old++;
            if (c < 0.5) invis_old++;
        }
        CHECK(painted_old == painted && in_old == in,
              "ink shadow: floor 0 draws the same line, only quieter -> %d px, %d in footprint",
              painted_old, in_old);
        CHECK(invis_old > 100 && mn_old < 1.0 && low_old > 100,
              "ink shadow: without the floor the black face's line is invisible -> min %.1f, %d under 8, %d unseen",
              mn_old, low_old, invis_old);

        free(base); free(sh);
        frame_release(&f);
        node_free(s.root);
    }
}
