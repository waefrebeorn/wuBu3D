/* Contiguous run 2 of 3 carved out of one 900-line function. Cut at top-level block boundaries only; the block order is the original order. */

/* wu_tests_y4m_7 — test blocks 8..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_y4m_7_b(void)
{
    {
        /* ---- the shot record: a film as data, not as a for-loop ---- */
        FilmShot s;
        memset(&s, 0, sizeof s);
        s.set = WU_SET_STAGE; s.cam[2] = 8.0f; s.look[2] = 0.0f; s.fov_deg = 50.0f;

        WuFilm *fl = film_new(16, 24.0f);
        s.set = WU_SET_STAGE; s.cue = WU_CUE_NONE;  s.cue_gain = 0.0f;
        int i0 = film_add(fl, 1.0f, 1, &s);
        s.set = WU_SET_SIGN;  s.cue = WU_CUE_THUD;  s.cue_gain = 1.0f;
        int i1 = film_add(fl, 1.0f, 1, &s);
        s.set = WU_SET_BOXES; s.cue = WU_CUE_TICK;  s.cue_gain = 0.6f;
        int i2 = film_add(fl, 0.5f, 1, &s);

        /* the schedule agrees with the cut, including at the boundary: t == 1.0 belongs to shot 1, not shot 0 */
        FilmFrame a = film_at(fl, 0.0f), b = film_at(fl, 1.0f), c = film_at(fl, 2.4999f), d = film_at(fl, 2.5f);
        CHECK(i0 == 0 && i1 == 1 && i2 == 2 && film_count(fl) == 3 && fabsf(film_duration(fl) - 2.5f) < 1e-6f &&
              a.shot == 0 && a.frame == 0 && b.shot == 1 && b.frame == 0 && c.shot == 2 && d.shot == -1,
              "film: three shots of 1.0/1.0/0.5 s schedule to 2.5 s; t=1.0 is shot 1 frame 0, t=2.5 is nothing "
              "-> %d/%d %d/%d %d/%d", a.shot, a.frame, b.shot, b.frame, c.shot, d.shot);

        /* a shot on twos: the frame number advances by two and half the samples are not a new update */
        WuFilm *tw = film_new(4, 24.0f);
        FilmShot t2 = s;
        t2.cue = WU_CUE_NONE;
        film_add(tw, 1.0f, 2, &t2);
        int changes = 0, dupes = 0, mono = 1;
        int prev_frame = -1;
        for (int k = 0; k < 24; ++k) {
            FilmFrame fr = film_at(tw, (float)k / 24.0f);
            if (fr.changed) changes++;
            else dupes++;
            if (prev_frame >= 0 && fr.frame != prev_frame && fr.frame != prev_frame + 2) mono = 0;
            prev_frame = fr.frame;
        }
        CHECK(changes == 12 && dupes == 12 && mono,
              "film: a shot on twos updates 12 of 24 frames and the frame number steps by 2 -> %d/%d", changes, dupes);
        film_free(tw);

        /* the soundtrack is built from the same record: silence before a cue's shot starts, sound after, exactly */
        int ok = film_cues_to_wav(fl, 48000.0f, "/tmp/wu_film_a.wav");
        int ok2 = film_cues_to_wav(fl, 48000.0f, "/tmp/wu_film_b.wav");
        int16_t *pcm = NULL;
        int got = 0;
        if (ok) {
            FILE *fp = fopen("/tmp/wu_film_a.wav", "rb");
            if (fp) {
                fseek(fp, 0, SEEK_END);
                long sz = ftell(fp);
                fseek(fp, 0, SEEK_SET);
                pcm = (int16_t *)malloc((size_t)sz);
                got = (int)fread(pcm, 1, (size_t)sz, fp) == sz;
                fclose(fp);
                if (!got) { free(pcm); pcm = NULL; }
            }
        }
        /* find the WAV data offset (44 bytes for the header we write) and measure energy around 1.0 s */
        int before = 0, after = 0;
        if (pcm) {
            int data_at = 44 / 2;                       /* 16-bit samples */
            for (int k = 0; k < 2400; ++k) {            /* 50 ms before the cut */
                int idx = data_at + (48000 - 2400 + k) * 2;
                if (abs(pcm[idx]) > 40) before++;
            }
            for (int k = 0; k < 2400; ++k) {            /* 50 ms after the cut */
                int idx = data_at + (48000 + k) * 2;
                if (abs(pcm[idx]) > 40) after++;
            }
        }
        CHECK(pcm && before == 0 && after > 200,
              "film: the thud's cue is silent before its shot and present after it -> %d loud samples before, "
              "%d after the 1.0 s boundary", before, after);
        free(pcm);

        /* two renders of the same record are the same file, byte for byte: the soundtrack is data, not a take */
        int same = 0;
        if (ok && ok2) {
            FILE *fa = fopen("/tmp/wu_film_a.wav", "rb"), *fb = fopen("/tmp/wu_film_b.wav", "rb");
            if (fa && fb) {
                int ca, cb; long n_same = 0; same = 1;
                while ((ca = fgetc(fa)) != EOF) {
                    cb = fgetc(fb);
                    if (cb == EOF || ca != cb) { same = 0; break; }
                    n_same++;
                }
                if (same && n_same < 1000) same = 0;
            }
            if (fa) fclose(fa);
            if (fb) fclose(fb);
        }
        CHECK(same, "film: two renders of one record are byte-identical -> %d", same);

        /* the record round-trips: what was added is what comes back */
        FilmShot back;
        int have = film_shot(fl, 1, &back);
        CHECK(have && back.set == WU_SET_SIGN && back.cue == WU_CUE_THUD && fabsf(back.fov_deg - 50.0f) < 1e-6f,
              "film: the shot record round-trips its set, cue and lens -> %d set %d cue %d", have, back.set, back.cue);
        film_free(fl);
    }
    {
        /* ---- a lit box must not be black ----
           The defect this holds: draw_mesh_forward shades into rgb while shade_pass overwrites every covered pixel
           from the G-buffer, so a forward-drawn mesh on a deferred frame came out black with nothing failing. The
           gate is two-sided — the deferred box must be lit, and the forward box must agree with it, because
           "deferred equals forward" is a claim the shader makes in its own comment. */
        const int W2 = 64, H2 = 48;
        Frame f;
        int okf = frame_alloc(&f, W2, H2, 1);
        Mesh b;
        memset(&b, 0, sizeof b);
        mk_box(&b, v3(0, 0, 0), v3(0.6f, 0.6f, 0.6f), 210, 210, 210);
        Cam cam = cam_make(v3(0.0f, 0.9f, 3.2f), v3(0.0f, 0.25f, 0.0f), 50.0f, W2, H2);
        f.lights[0] = v3(0.6f, 2.6f, 2.2f);
        f.lint[0] = 12.0f;

        frame_clear(&f, 0, 0, 0);
        draw_mesh_deferred(&f, &cam, &b, m4_identity(), 0);
        int covered = 0;
        for (int i = 0; i < W2 * H2; ++i) if (f.zb[i] < 1e30f) covered++;
        shade_pass(&f, &cam);
        long s1 = 0; int n1 = 0;
        for (int i = 0; i < W2 * H2; ++i)
            if (f.zb[i] < 1e30f) { s1 += f.rgb[i * 3] + f.rgb[i * 3 + 1] + f.rgb[i * 3 + 2]; n1++; }
        float def_mean = n1 ? (float)s1 / (float)(n1 * 3) : 0.0f;

        /* a FORWARD frame for the forward pass: drawing forward on a deferred frame is exactly the misuse the guard
           now reports, and this test is about the maths agreeing, not about surviving the wrong path */
        f.deferred = 0;
        frame_clear(&f, 0, 0, 0);
        draw_mesh_forward(&f, &cam, &b, m4_identity(), 0, 0);
        long s2 = 0; int n2 = 0;
        for (int i = 0; i < W2 * H2; ++i) {
            if (f.zb[i] < 1e30f) {
                s2 += f.rgb[i * 3] + f.rgb[i * 3 + 1] + f.rgb[i * 3 + 2];
                n2++;
            }
        }
        float fwd_mean = n2 ? (float)s2 / (float)(n2 * 3) : 0.0f;
        CHECK(okf && covered > 300 && def_mean > 40.0f && fabsf(def_mean - fwd_mean) < fwd_mean * 0.15f,
              "mesh: a lit box is not black and deferred equals forward -> covered %d, deferred %.1f, forward %.1f",
              covered, (double)def_mean, (double)fwd_mean);
        frame_release(&f);
    }
    {
        /* ---- ASSEMBLED-FRAME GATE ----
           Every module in this suite was tested; nothing tested a whole frame end to end, and that is exactly where
           the defects lived. Between one afternoon of rendering and looking, the pipeline had: no light rig at all
           (shade_pixel's f->lights[] never set, so ambient 0.22 was the whole light), a forward-drawn mesh whose
           pixels shade_pass overwrote from an empty G-buffer (black boxes), quads dropped whole for crossing the eye
           plane (missing floor), and an sRGB buffer run twice through ACES + encode (a grey wash: 34/255 -> 89).
           All four are the same class — "the frame is assembled correctly" — so they get one gate: build a frame
           the way a renderer does and check it is lit, covered, and deterministic. */
        const int W3 = 48, H3 = 36;
        Frame fa, fb;
        int ok_a = frame_alloc(&fa, W3, H3, 1);
        int ok_b = frame_alloc(&fb, W3, H3, 1);
        Mesh bx;
        memset(&bx, 0, sizeof bx);
        mk_box(&bx, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 210, 190, 120);
        Cam cam = cam_make(v3(0.0f, 1.4f, 4.0f), v3(0.0f, 0.5f, -1.0f), 55.0f, W3, H3);
        const uint8_t fl_px[3] = { 132, 126, 138 }, wl_px[3] = { 104, 98, 122 };
        Tex fl_tex = { fl_px, 1, 1 }, wl_tex = { wl_px, 1, 1 };
        float one[3] = { 1, 1, 1 };
        float lin3[W3 * H3 * 3];

        for (int pass = 0; pass < 2; ++pass) {
            Frame *fr2 = pass == 0 ? &fa : &fb;
            frame_clear(fr2, 20, 22, 28);
            glow_clear(fr2);
            fr2->lights[0] = v3(-3.0f, 6.0f, 2.0f); fr2->lint[0] = 22.0f;
            fr2->lights[1] = v3(3.5f, 2.0f, 3.0f);  fr2->lint[1] = 6.0f;
            V3 fq[4] = { v3(-8, 0, 3.4f), v3(8, 0, 3.4f), v3(8, 0, -9), v3(-8, 0, -9) };
            tex_quad(fr2, &cam, &fl_tex, fq, v3(0, 1, 0), one, 1);
            V3 wq[4] = { v3(-6, 3, -2), v3(6, 3, -4), v3(6, 0, -4), v3(-6, 0, -2) };
            tex_quad(fr2, &cam, &wl_tex, wq, v3(0, 0, 1), one, 1);
            M4 mw = m4_identity();
            mw.m[3] = 0.0f; mw.m[7] = 0.5f; mw.m[11] = -1.2f;
            draw_mesh_deferred(fr2, &cam, &bx, mw, 0);
            shade_pass(fr2, &cam);
            for (int i = 0; i < W3 * H3 * 3; ++i)
                lin3[i] = post_srgb_decode((float)fr2->rgb[i] * (1.0f / 255.0f));
            PostParams pp;
            post_defaults(&pp);
            pp.tonemap = 1; pp.bloom_threshold = 0.5f; pp.bloom_strength = 0.4f; pp.bloom_radius = 6;
            pp.grain = 0.0f; pp.seed = 7;
            post_process(lin3, W3, H3, pp);
            post_encode(lin3, fr2->rgb, W3 * H3);
        }

        int cov = 0;
        long lum = 0;
        for (int i = 0; i < W3 * H3; ++i) {
            if (fa.zb[i] < 1e30f) {
                cov++;
                lum += fa.rgb[i * 3] + fa.rgb[i * 3 + 1] + fa.rgb[i * 3 + 2];
            }
        }
        float mean = cov ? (float)lum / (float)(cov * 3) : 0.0f;
        float cover = (float)cov / (float)(W3 * H3);
        int identical = memcmp(fa.rgb, fb.rgb, (size_t)(W3 * H3 * 3)) == 0;
        CHECK(ok_a && ok_b && cover > 0.55f && mean > 25.0f && mean < 235.0f && identical,
              "frame: an assembled frame is lit and covered (mean %.1f over %.0f%% of pixels) and renders "
              "byte-identically twice -> %d", (double)mean, (double)(cover * 100.0f), identical);
        frame_release(&fa);
        frame_release(&fb);

        /* ---- and the misuse is now countable, not silent ----
           Two frames, one deferred and one forward. Each path is used correctly, then wrongly, and the counter must
           move ONLY for the two wrong uses. This is the gate for "a defect must be visible": the black-box bug was
           invisible for three render iterations because the renderer never said anything. */
        Frame df, ff;
        int ok_d = frame_alloc(&df, 24, 18, 1);
        int ok_ff = frame_alloc(&ff, 24, 18, 0);
        Mesh bb;
        mesh_init(&bb);
        mk_box(&bb, v3(0, 0, 0), v3(0.5f, 0.5f, 0.5f), 180, 180, 180);
        Cam c2 = cam_make(v3(0, 0.8f, 3.0f), v3(0, 0.2f, 0), 55.0f, 24, 18);
        int w0 = draw_path_warnings();
        if (ok_d) draw_mesh_deferred(&df, &c2, &bb, m4_identity(), 0);   /* right */
        if (ok_ff) draw_mesh_forward(&ff, &c2, &bb, m4_identity(), 0, 0); /* right */
        int w_clean = draw_path_warnings();
        if (ok_d) draw_mesh_forward(&df, &c2, &bb, m4_identity(), 0, 0);  /* WRONG */
        if (ok_ff) draw_mesh_deferred(&ff, &c2, &bb, m4_identity(), 0);   /* WRONG */
        int w_dirty = draw_path_warnings();
        CHECK(w_clean == w0 && w_dirty == w0 + 2,
              "frame: drawing a mesh on the wrong path for its frame is counted, not silent -> %d clean, %d after "
              "two misuses", w_clean - w0, w_dirty - w0);
        frame_release(&df);
        frame_release(&ff);
    }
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
