/* wu_tests_y4m_7_b_tail — the tail of wu_test_y4m_7_b, moved out because the unit had passed the ceiling the doctrine sets for a test function.
   Cut at a top-level block boundary, in call order, so the suite's output is unchanged. Called by its parent unit. */
#include "wu_tests.h"

void wu_test_y4m_7_b_tail(void)
{
    {
        /* ---- a cue that outlives the film is faded, not chopped ----
           A 1.2 s whoosh on a 0.4 s final shot ends mid-envelope. Writing the buffer edge there leaves a step from
           whatever the envelope was at to zero, which is a click — audible immediately, invisible on any meter. */
        FilmShot s2;
        memset(&s2, 0, sizeof s2);
        s2.set = WU_SET_STAGE; s2.fov_deg = 50.0f;
        s2.cue = WU_CUE_WHOOSH; s2.cue_gain = 1.0f;
        WuFilm *shortf = film_new(2, 24.0f);
        film_add(shortf, 0.4f, 1, &s2);
        int t0 = film_cue_truncations();
        int wrote = film_cues_to_wav(shortf, 48000.0f, "/tmp/wu_trunc.wav");
        int t1 = film_cue_truncations();
        int16_t *pcm2 = NULL;
        long bytes = 0;
        FILE *fp = fopen("/tmp/wu_trunc.wav", "rb");
        if (fp) {
            fseek(fp, 0, SEEK_END); bytes = ftell(fp); fseek(fp, 0, SEEK_SET);
            pcm2 = (int16_t *)malloc((size_t)bytes);
            if (pcm2 && fread(pcm2, 1, (size_t)bytes, fp) != (size_t)bytes) { free(pcm2); pcm2 = NULL; }
            fclose(fp);
        }
        long frames2 = pcm2 ? (bytes - 44) / 4 : 0;       /* stereo 16-bit */
        /* A click is a STEP, not a level: the room keeps sounding after the dry cue stops, so the last sample is not
           near zero and asserting that was measuring the wrong object (the third time this session). What a chop
           would leave is a jump between adjacent samples at the buffer edge; a fade leaves the tail smooth. */
        int last = 0, mid = 0, worst_jump = 0, tail_mean = 0, tail_n = 0;
        if (pcm2 && frames2 > 400) {
            for (long i = frames2 / 4; i < frames2 / 2; ++i) {
                int v = abs(pcm2[i * 2]);
                if (v > mid) mid = v;
            }
            for (long i = frames2 - 300; i < frames2; ++i) {
                int a = pcm2[(i - 1) * 2], b = pcm2[i * 2];
                int j = a > b ? a - b : b - a;
                if (j > worst_jump) worst_jump = j;
                tail_mean += abs(b);
                tail_n++;
            }
            if (tail_n) tail_mean /= tail_n;
            last = pcm2[(frames2 - 1) * 2];
        }
        /* Two bounds, because either alone can pass for the wrong reason: the last sample must be well below the
           cue's own level (without the fade it would be sitting at ~half the mid level, and the chop happens between
           the end of the file and the silence after it, which no in-file measurement can see), and the tail must be
           smooth. Together they are falsifiable. */
        CHECK(wrote && t1 == t0 + 1 && frames2 > 1000 && mid > 500 && worst_jump < 400 &&
              tail_mean < mid / 2 && abs(last) < mid / 2,
              "film: a 1.2 s cue on a 0.4 s shot is counted as truncated (%d) and the edge is a decay, not a chop "
              "-> worst adjacent jump %d (mid level %d), last sample %d, tail mean %d",
              t1 - t0, worst_jump, mid, last, tail_mean);
        free(pcm2);
        film_free(shortf);
    }
    {
        /* ---- the light rig: distance-invariant by construction, and colour that reaches the shader ---- */
        Frame lf;
        int okf = frame_alloc(&lf, 32, 24, 1);
        WuRig *rig = rig_new(12);
        V3 white = v3(1, 1, 1), subject = v3(0.0f, 1.0f, 0.0f), facing = v3(0.0f, 0.0f, 1.0f);

        /* a rig with more lights than the shader has must clamp to 8 rather than write past the array */
        for (int i = 0; i < 10; ++i) rig_add(rig, v3((float)i, 2, 3), 4.0f, white);
        int applied = rig_apply(rig, &lf);
        CHECK(okf && applied == RIG_MAX && lf.lint[7] > 0.0f && lf.lint[0] == 4.0f,
              "light: a 10-light rig applies 8 and never writes past the array -> %d applied, lint[7] %.1f",
              applied, (double)lf.lint[7]);

        /* THE claim: the same strength at 4 m and at 12 m lights a surface to the same value. This is the defect that
           cost three render iterations when the rig was hand-written, made structural. */
        rig_three_point(rig, subject, 4.0f, 1.0f, white, white, white);
        float lit4 = rig_lit_value(rig, subject, facing);
        rig_apply(rig, &lf);
        float fill_over_key = lf.lint[1] / (lf.lint[0] > 0.0f ? lf.lint[0] : 1.0f);
        rig_three_point(rig, subject, 12.0f, 1.0f, white, white, white);
        float lit12 = rig_lit_value(rig, subject, facing);
        CHECK(fabsf(lit4 - lit12) < lit4 * 0.01f && fabsf(fill_over_key - (1.0f / 3.0f)) < 0.01f,
              "light: a 3-point rig at 4 m and 12 m lights to %.3f and %.3f (within 1%%), fill is %.2f of key",
              (double)lit4, (double)lit12, (double)fill_over_key);

        /* colour must actually reach the shader: a red key on a white surface gives R > G, not a grey */
        WuRig *red = rig_new(4);
        rig_three_point(red, subject, 5.0f, 1.0f, v3(1.0f, 0.15f, 0.10f), v3(0.2f, 0.3f, 1.0f), v3(1, 1, 1));
        rig_apply(red, &lf);
        Cam lcam = cam_make(v3(0, 1.0f, 6.0f), v3(0, 1, 0), 50.0f, 32, 24);
        const uint8_t grey[3] = { 180, 180, 180 };
        float o[3];
        shade_pixel(&lf, &lcam, subject, facing, grey, 6.0f, o);
        CHECK(o[0] > o[1] * 1.15f && o[0] > 40.0f,
              "light: a red key tints a white surface -> R %.0f vs G %.0f (%.0f%%)",
              (double)o[0], (double)o[1], (double)(100.0f * o[0] / (o[1] > 0.0f ? o[1] : 1.0f)));

        rig_free(rig);
        rig_free(red);
        frame_release(&lf);
    }
    {
        /* ---- the shadow map actually shades a floor point under an object, and leaves the rest lit ----
           Measured through shade_pixel at two world points rather than by counting pixels: one directly under a box,
           one well away from it, same normal, same light. With no map both are lit; with the map the first drops to
           the 0.35 shadow floor. This is the gate the props shot could not give me — there the floor measures 24.7/255
           after tonemapping, so a shadow is present and invisible, which is why a number is the only honest proof. */
        Frame sf;
        int oksf = frame_alloc(&sf, 32, 24, 1);
        sf.lights[0] = v3(0.0f, 8.0f, 4.0f);
        sf.lint[0] = 60.0f;
        Cam scam = cam_make(v3(0, 3, 8), v3(0, 0.5f, 0), 50.0f, 32, 24);
        const uint8_t grey2[3] = { 200, 200, 200 };
        V3 under = v3(0.0f, 0.0f, -1.5f), away = v3(3.0f, 0.0f, -1.5f), up = v3(0, 1, 0);
        float o_under[3], o_away[3], o_under_nomap[3];

        shade_pixel(&sf, &scam, under, up, grey2, 8.0f, o_under_nomap);
        shade_pixel(&sf, &scam, away, up, grey2, 8.0f, o_away);

        Scene s2;
        s2.root = node_new("root", v3(0, 0, 0));
        s2.count = 0;
        /* where the blocker has to be, worked out rather than guessed: the light is at (0,8,4) and the floor point at
           (0,0,-1.5), so the ray crosses y = 1.5 at z ≈ -0.47. The first version put the box at z = -1.5 — nowhere
           near the ray — and the test failed with the shadow code perfectly correct. */
        Node *nb2 = node_new("blocker", v3(0.0f, 1.5f, -0.47f));
        if (nb2) { nb2->has_mesh = 1; mesh_init(&nb2->mesh); mk_box(&nb2->mesh, v3(0, 0, 0), v3(0.6f, 0.4f, 0.6f), 10, 10, 10); node_add(s2.root, nb2); }
        scene_update(&s2);
        int built = shadow_build(&sf, &s2, sf.lights[0], v3(0.0f, 1.0f, -1.5f), 128, 70.0f, 0.05f);
        node_free(s2.root);

        shade_pixel(&sf, &scam, under, up, grey2, 8.0f, o_under);
        float away_after[3];
        shade_pixel(&sf, &scam, away, up, grey2, 8.0f, away_after);
        CHECK(oksf && built > 0 && o_under[0] < o_under_nomap[0] * 0.75f &&
              fabsf(away_after[0] - o_away[0]) < o_away[0] * 0.02f,
              "shadow: a floor point under a box darkens (%.1f -> %.1f) while a point away from it is unchanged "
              "(%.1f -> %.1f); map built %d texels",
              (double)o_under_nomap[0], (double)o_under[0], (double)o_away[0], (double)away_after[0], built);
        frame_release(&sf);
    }
}
