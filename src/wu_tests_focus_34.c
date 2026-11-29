/* wu_test_focus_34 — WORKQUEUE item 21: the shot's focus field, and the pass it is allowed to run.

   The defect this unit exists for is not in wu_dof: the pass has been correct since the PCF split and wu_test_dof_26
   measures it. The defect is that no film could ask for it, so every frame this tree renders is sharp from the floor to
   the back wall. Two things then have to be true, and neither is visible in a diff:

     1. a record that does not describe a whole focus pull is REFUSED, not repaired — a band of zero divides the CoC by
        its 1e-4 floor and blurs the entire frame, which is the most expensive possible no-op;
     2. the focal plane is a FIXED POINT of the pass: not one byte inside the band moves, while the card in front of it
        loses its edges. That is what makes "off and on-but-focused-at-the-subject" safe to add to a renderer whose every
        baseline hash was taken without it.

   The frame is the same two striped cards wu_test_dof_26 uses, for the same reason: an edge that belongs entirely to a
   surface, so the measurement never straddles a silhouette and never sees background bleed. */
#include "wu_tests.h"
#include "wu_tests_tex.h"

void wu_test_focus_34(void)
{
    {
        /* A record is either a focus pull or it is nothing — and it says so itself. */
        FilmDof d;
        memset(&d, 0, sizeof d);
        CHECK(film_dof_ready(&d) == 0, "focus: a zeroed record is not a focus pull");
        CHECK(film_dof_ready(NULL) == 0, "focus: a NULL record reported ready");
        d.on = 1;
        CHECK(film_dof_ready(&d) == 0, "focus: on with no focal distance was accepted");
        d.focus_z = 2.0f;
        CHECK(film_dof_ready(&d) == 0, "focus: on with no band was accepted");
        d.band = 0.6f;
        CHECK(film_dof_ready(&d) == 0, "focus: on with no radius was accepted");
        d.max_radius = 8.0f;
        CHECK(film_dof_ready(&d) == 1, "focus: a complete record was refused");
        d.band = -0.1f;
        CHECK(film_dof_ready(&d) == 0, "focus: a negative band was accepted");
        d.band = 0.6f;
        d.on = 0;
        CHECK(film_dof_ready(&d) == 0, "focus: a cleared record still reported ready");
    }

    {
        int w = 240, h = 240;
        Frame f;
        memset(&f, 0, sizeof f);
        if (!frame_alloc(&f, w, h, 0)) { CHECK0(0, "focus: frame_alloc failed"); return; }
        frame_clear(&f, 0, 0, 0);
        Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);

        /* Two bright cards with a dark stripe down the middle: same construction, same depths, same sizes as
           wu_test_dof_26, so the numbers here are comparable with the ones that unit prints. */
        uint8_t card[3] = {240, 240, 240};
        const float near_z = -2.0f, far_z = -6.0f;
        const float near_cx = -0.50f, far_cx = 0.75f;
        const float near_s = 0.35f, far_s = 1.30f;
        f.lights[0] = v3(0.0f, 0.0f, 1.0f);
        f.lint[0] = 1.0f;
        uint8_t stripe[3] = {10, 10, 10};
        for (int k = 0; k < 2; ++k) {
            float z = k ? far_z : near_z, cx = k ? far_cx : near_cx, s = k ? far_s : near_s;
            float zb = z - 0.02f;
            V3 a = v3(cx - s, -s, zb), b = v3(cx + s, -s, zb), c = v3(cx + s, s, zb), d = v3(cx - s, s, zb);
            shade_tri(&f, &cam, a, b, c, v3(0, 0, 1), card);
            shade_tri(&f, &cam, a, c, d, v3(0, 0, 1), card);
            float hw = s * 0.20f, zz = z;
            V3 p0 = v3(cx - hw, -s * 0.9f, zz), p1 = v3(cx + hw, -s * 0.9f, zz);
            V3 p2 = v3(cx + hw, s * 0.9f, zz), p3 = v3(cx - hw, s * 0.9f, zz);
            shade_tri(&f, &cam, p0, p1, p2, v3(0, 0, 1), stripe);
            shade_tri(&f, &cam, p0, p2, p3, v3(0, 0, 1), stripe);
        }

        float ex, ey, ez;
        cam_project(&cam, cam_view(&cam, v3(far_cx - far_s * 0.20f, 0, far_z)), &ex, &ey, &ez);
        int fx = (int)clampf(ex, 4, (float)(w - 6)), fy = (int)clampf(ey, 6, (float)(h - 6));
        cam_project(&cam, cam_view(&cam, v3(near_cx - near_s * 0.20f, 0, near_z)), &ex, &ey, &ez);
        int nx = (int)clampf(ex, 4, (float)(w - 6)), ny = (int)clampf(ey, 6, (float)(h - 6));

        float far_before = tv_at(&f, w, h, fx, fy);
        float near_before = tv_at(&f, w, h, nx, ny);

        uint8_t *before = malloc((size_t)w * h * 3);
        if (!before) { CHECK0(0, "focus: scratch buffer"); frame_release(&f); return; }
        memcpy(before, f.rgb, (size_t)w * h * 3);

        FilmShot s;
        memset(&s, 0, sizeof s);
        s.dof.on = 1;
        s.dof.focus_z = 6.0f;      /* the far card */
        s.dof.band = 2.5f;
        s.dof.max_radius = 8.0f;
        s.dof.levels = 3;
        CHECK(film_dof_ready(&s.dof) == 1, "focus: the shot's record is not a focus pull");
        /* The record's numbers, handed to the pass the way tools/film_light.c hands them over. The conversion itself
           (and its `levels` clamp) is covered by `make dof_gate`, because film_light is a tools module and this suite
           links the engine alone — the same split the walk uses (`wu_test_rig_33` owns the rig, gait_gate the walk). */
        DofParams dp;
        dp.focus_z = s.dof.focus_z;
        dp.band = s.dof.band;
        dp.max_radius = s.dof.max_radius;
        dp.levels = s.dof.levels;

        /* OFF has to be a no-op at the call site as well as in the pass: a cleared record asks for nothing. */
        FilmShot off = s;
        off.dof.on = 0;
        CHECK(film_dof_ready(&off.dof) == 0, "focus: a cleared record still asked for the pass");

        DofStats st;
        memset(&st, 0, sizeof st);
        CHECK(dof_pass_stats(&f, dp, &st) == 1, "focus: the pass did not run on a 240x240 frame");

        /* THE FIXED POINT. Every pixel of the 11x11 window on the card that is ON the focal plane has to be identical:
           a foreground blur that bled backwards into the sharp background would be a halo, and this pass cannot make one
           because the composite is driven by the pixel's own CoC. */
        int far_changed = 0;
        for (int yy = fy - 5; yy <= fy + 5; ++yy)
            for (int xx = fx - 5; xx <= fx + 5; ++xx) {
                if (yy < 0 || yy >= h || xx < 0 || xx >= w) continue;
                int q = (yy * w + xx) * 3;
                if (f.rgb[q] != before[q] || f.rgb[q + 1] != before[q + 1] || f.rgb[q + 2] != before[q + 2])
                    far_changed++;
            }
        CHECK(far_changed == 0, "focus: the focal plane moved pixels -> %d of 121", far_changed);

        float near_after = tv_at(&f, w, h, nx, ny);
        CHECK(near_after < near_before * 0.55f, "focus: the card 4 m in front kept %.0f%% of its edges -> %.0f of %.0f",
              100.0 * (double)near_after / (double)(near_before > 0.0f ? near_before : 1.0f), near_after, near_before);
        CHECK(far_before > 0.0f, "focus: the in-focus card had no edges to keep -> %.1f", far_before);

        /* The tally the film host prints: some of the frame, not all of it, and never more than the frame. */
        CHECK(st.px > 0 && st.px < st.px_frame, "focus: reported %ld of %ld px rewritten", st.px, st.px_frame);
        CHECK(st.coc_max > 0.99f && st.coc_mean > 0.0f && st.coc_mean <= st.coc_max,
              "focus: CoC tally is not a distribution -> mean %.2f, peak %.2f", (double)st.coc_mean,
              (double)st.coc_max);

        free(before);
        frame_release(&f);
    }
}
