/* wu_tests_y4m_7 — test blocks 8..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_y4m_7(void)
{
    {
        /* ---- the encode path: RGB -> YUV -> RGB must survive, and the stream must be a stream ---- */
        static const uint8_t cols[7][3] = {
            { 0, 0, 0 }, { 255, 255, 255 }, { 255, 0, 0 }, { 0, 255, 0 },
            { 0, 0, 255 }, { 128, 64, 32 }, { 20, 200, 140 }
        };
        int worst = 0;
        for (int i = 0; i < 7; ++i) {
            uint8_t yuv[3], back[3];
            y4m_rgb_to_yuv(cols[i], yuv);
            y4m_yuv_to_rgb(yuv, back);
            for (int k = 0; k < 3; ++k) {
                int d = abs((int)back[k] - (int)cols[i][k]);
                if (d > worst) worst = d;
            }
        }
        uint8_t k_black[3], k_white[3], k_mid[3];
        y4m_rgb_to_yuv((const uint8_t[3]){ 0, 0, 0 }, k_black);
        y4m_rgb_to_yuv((const uint8_t[3]){ 255, 255, 255 }, k_white);
        y4m_rgb_to_yuv((const uint8_t[3]){ 128, 128, 128 }, k_mid);
        CHECK(worst <= 2 && k_black[0] == 16 && k_white[0] == 235 && k_mid[0] == 126,
              "y4m: BT.601 limited range round-trips within %d levels, black 16 / white 235 / mid-grey 126 -> %d/%d/%d",
              worst, k_black[0], k_white[0], k_mid[0]);

        /* the container: header line, then a FRAME marker and w*h*3 planar bytes per frame */
        Frame yf;
        if (frame_alloc(&yf, 4, 3, 0)) {
            for (int i = 0; i < 4 * 3; ++i) {
                yf.rgb[i * 3] = 200; yf.rgb[i * 3 + 1] = 40; yf.rgb[i * 3 + 2] = 90;
            }
            Y4mWriter w;
            int opened = y4m_open(&w, "/tmp/wu_probe.y4m", 4, 3, 24, 1);
            int ok1 = y4m_frame(&w, &yf);
            int ok2 = y4m_frame(&w, &yf);
            long n = y4m_close(&w);
            /* read it back and check the shape, not just that a file exists */
            /* Read the whole file and scan for the literal marker. The first attempt counted an 'F' that followed
               a newline, which only the FIRST frame satisfies — after that the marker follows binary plane data, so
               it reported 0 markers on a perfectly valid stream. Scan for the six bytes, then check the arithmetic:
               two frames of 4x3 planes is 2 * (6 + 36) = 84 bytes after the header line. */
            int markers = 0;
            long size = 0, hdr_len = 0;
            char hdr[128] = { 0 };
            FILE *rf = fopen("/tmp/wu_probe.y4m", "rb");
            if (rf) {
                static unsigned char all[4096];
                size = (long)fread(all, 1, sizeof(all), rf);
                fclose(rf);
                /* the loop must include the newline in the header length: assigning i+1 only for non-newline
                   bytes left the '\n' counted as payload, which read as 85 bytes instead of 84 */
                long hi = 0;
                while (hi < size && all[hi] != '\n') ++hi;
                hdr_len = (hi < size) ? hi + 1 : 0;
                if (hdr_len > 0 && hdr_len < (long)sizeof(hdr)) {
                    memcpy(hdr, all, (size_t)hdr_len);
                    hdr[hdr_len] = 0;
                }
                for (long i = hdr_len; i + 6 <= size; ++i)
                    if (memcmp(all + i, "FRAME\n", 6) == 0) markers++;
                size -= hdr_len;
            }
            int hdr_ok = strstr(hdr, "YUV4MPEG2 W4 H3 F24:1 Ip A1:1 C444") != NULL;
            CHECK(opened && ok1 && ok2 && n == 2 && hdr_ok && markers == 2 && size == 84,
                  "y4m: valid YUV4MPEG2 header, 2 frames of 4x3 land as 84 payload bytes -> %d markers, %ld bytes",
                  markers, size);
            frame_release(&yf);
        }
    }
    {
        /* ---- audio: a WAV round-trips, a clip lands on the right sample, and a loud mix clamps instead of wrapping ---- */
        static int16_t sine[48000];
        for (int i = 0; i < 48000; ++i) {
            float t = (float)i / 48000.0f;
            sine[i] = audio_to_i16(0.5f * sinf(2.0f * 3.14159265f * 440.0f * t));
        }
        int saved = wav_save("/tmp/wu_probe.wav", sine, 48000, 1, 48000);
        Wav w;
        int loaded = saved && wav_load(&w, "/tmp/wu_probe.wav");
        int diff = 0;
        if (loaded) {
            for (int i = 0; i < 48000; ++i) {
                int d = abs((int)w.pcm[i] - (int)sine[i]);
                if (d > diff) diff = d;
            }
        }
        CHECK(loaded && w.frames == 48000 && w.channels == 1 && w.rate == 48000 && diff == 0,
              "audio: a 16-bit PCM WAV round-trips sample-exact -> %d frames, %d ch, %d Hz, max diff %d",
              loaded ? w.frames : -1, loaded ? w.channels : -1, loaded ? w.rate : -1, diff);

        /* header bytes: RIFF size is 36 + data, data is 48000 * 2 */
        unsigned char hb[44] = { 0 };
        FILE *hf = fopen("/tmp/wu_probe.wav", "rb");
        if (hf) { size_t got = fread(hb, 1, 44, hf); (void)got; fclose(hf); }
        unsigned riff_size = (unsigned)hb[4] | ((unsigned)hb[5] << 8) | ((unsigned)hb[6] << 16) | ((unsigned)hb[7] << 24);
        unsigned data_size = (unsigned)hb[40] | ((unsigned)hb[41] << 8) | ((unsigned)hb[42] << 16) | ((unsigned)hb[43] << 24);
        int hdr_ok2 = memcmp(hb, "RIFF", 4) == 0 && memcmp(hb + 8, "WAVE", 4) == 0 &&
                      memcmp(hb + 12, "fmt ", 4) == 0 && memcmp(hb + 36, "data", 4) == 0;
        CHECK(hdr_ok2 && riff_size == 36u + 96000u && data_size == 96000u,
              "audio: the WAV header declares 96000 data bytes and RIFF 96036 -> %u / %u", riff_size, data_size);

        if (loaded) {
            /* sample-exact placement: a 0.05 s clip of a constant half-scale tone at 0.5 s lands on sample 24000 */
            static int16_t flat[2400];
            for (int i = 0; i < 2400; ++i) flat[i] = 16384;         /* 0.5 exactly (16384 / 32768) */
            Wav clip = { flat, 2400, 1, 48000 };
            WuMix *mx = mix_new(48000);
            static float out[48000 * 2];
            int placed = mx && mix_add(mx, &clip, 0.5f, 1.0f) && mix_render(mx, out, 48000);
            int before_silent = (out[23999 * 2] == 0.0f && out[0] == 0.0f);
            int on_time = fabsf(out[24000 * 2] - 0.5f) < 1e-4f && fabsf(out[24000 * 2 + 1] - 0.5f) < 1e-4f;
            int after_end = (out[26400 * 2] == 0.0f);
            CHECK(placed && before_silent && on_time && after_end,
                  "audio: a clip at 0.5 s starts exactly on sample 24000 and silence surrounds it -> %.4f at that sample",
                  (double)out[24000 * 2]);
            /* the mix length follows the film: 48 frames at 24 fps is exactly 2.0 s */
            CHECK(mx && mix_samples(mx, 48.0f / 24.0f) == 96000,
                  "audio: 48 frames at 24 fps is exactly 96000 samples at 48 kHz -> %d",
                  mx ? mix_samples(mx, 48.0f / 24.0f) : -1);

            /* the trap: two near-full-scale clips summing past 1.0 must CLAMP at the write, never wrap negative */
            WuMix *loud = mix_new(48000);
            static int16_t hot[480];
            for (int i = 0; i < 480; ++i) hot[i] = 29490;           /* ~0.9 */
            Wav loudclip = { hot, 480, 1, 48000 };
            static float lout[480 * 2];
            static int16_t enc[480 * 2];
            int ok_loud = loud && mix_add(loud, &loudclip, 0.0f, 1.0f) &&
                          mix_add(loud, &loudclip, 0.0f, 1.0f) && mix_render(loud, lout, 480);
            if (ok_loud) mix_encode_i16(lout, enc, 480);
            CHECK(ok_loud && fabsf(lout[0] - 1.0f) < 1e-6f && enc[0] == 32767,
                  "audio: 0.9 + 0.9 clamps to 32767 instead of wrapping negative -> float %.3f, int16 %d",
                  (double)lout[0], ok_loud ? enc[0] : 0);
            if (loud) mix_free(loud);

            /* refusals: a negative placement, a non-WAV file, and a zero rate */
            FILE *junk = fopen("/tmp/wu_junk.wav", "wb");
            if (junk) { fwrite("not a wave file at all", 1, 22, junk); fclose(junk); }
            Wav bad;
            int bad_load = wav_load(&bad, "/tmp/wu_junk.wav");
            int bad_at = mix_add(mx, &clip, -1.0f, 1.0f);
            CHECK(bad_load == 0 && bad_at == 0 && mix_new(0) == NULL,
                  "audio: a non-WAV file, a negative start time and a zero rate are all refused -> %d/%d",
                  bad_load, bad_at);
            mix_free(mx);
            wav_free(&w);
        }

        /* A clip whose rate differs from the mix's cannot be placed by sample: 44100/48000 plays 8% fast and about
           1.5 semitones sharp, and it reads as "the sound is wrong" rather than as a bug. Refused, and counted. */
        WuMix *mx2 = mix_new(48000);
        Wav w48, w44;
        memset(&w48, 0, sizeof w48);
        memset(&w44, 0, sizeof w44);
        w48.rate = 48000; w48.channels = 1; w48.frames = 4800;
        w48.pcm = (int16_t *)calloc(4800, sizeof(int16_t));
        for (int i = 0; i < 4800; ++i) w48.pcm[i] = 16000;
        w44.rate = 44100; w44.channels = 1; w44.frames = 4410;
        w44.pcm = (int16_t *)calloc(4410, sizeof(int16_t));
        for (int i = 0; i < 4410; ++i) w44.pcm[i] = 16000;
        int r0 = mix_rate_mismatches();
        int took_ok = mix_add(mx2, &w48, 0.0f, 1.0f);
        int r1 = mix_rate_mismatches();
        /* the ONLY thing in this mix is the clip that must be refused, so any non-zero sample proves it was accepted.
           (Measuring "the tail" of a mix that also holds a full-length clip cannot distinguish the two cases — the
           first version of this assertion failed for exactly that reason.) */
        WuMix *mx3 = mix_new(48000);
        int took_bad = mix_add(mx3, &w44, 0.0f, 1.0f);
        int r2 = mix_rate_mismatches();
        float buf2[4800 * 2];        /* 2*n floats, interleaved: the first attempt passed 4800 and smashed the stack */
        float buf3[4800 * 2];
        for (int i = 0; i < 4800 * 2; ++i) { buf2[i] = 0.0f; buf3[i] = 0.0f; }
        int rendered2 = mx2 ? mix_render(mx2, buf2, 4800) : 0;
        int rendered3 = mx3 ? mix_render(mx3, buf3, 4800) : 0;
        float loudest = 0.0f;
        for (int i = 0; i < 4800 * 2; ++i) if (fabsf(buf3[i]) > loudest) loudest = fabsf(buf3[i]);
        CHECK(took_ok == 1 && took_bad == 0 && r1 == r0 && r2 == r1 + 1 && rendered2 == 4800 && rendered3 == 4800 &&
              fabsf(buf2[100 * 2] - 0.488f) < 0.02f && loudest == 0.0f,
              "audio: a 44.1 kHz clip is refused by a 48 kHz mix (counted %d), and a mix holding only it renders "
              "silence -> loudest %.6f; the 48 kHz clip still spans all 4800 samples (mid %.3f)",
              r2 - r1, (double)loudest, (double)buf2[100 * 2]);
        free(w48.pcm); free(w44.pcm);
        mix_free(mx2);
        mix_free(mx3);
    }

    {
        /* ---- DSP primitives, SLERMed from big-mac's wb_osc / wb_env / wb_biquad, asserted by number ---- */
        const float SR = 48000.0f;

        /* a 440 Hz sine must cross zero downward 440 times in one second */
        Osc o;
        osc_init(&o, SR, 440.0f, 12345u);
        int crossings = 0;
        float prev = 0.0f;
        for (int i = 0; i < (int)SR; ++i) {
            float v = osc_next(&o, WU_WAVE_SINE);
            if (i > 0 && prev > 0.0f && v <= 0.0f) crossings++;
            prev = v;
        }
        CHECK(abs(crossings - 440) <= 1 && o.phase >= 0.0f && o.phase < 1.0f,
              "dsp: a 440 Hz sine crosses zero 440 times a second -> %d, phase stays in range", crossings);

        /* noise is seeded, so the same seed is the same signal, and a uniform [-1,1) measures 1/sqrt(3) RMS */
        Osc n1, n2;
        osc_init(&n1, SR, 0.0f, 777u);
        osc_init(&n2, SR, 0.0f, 777u);
        double acc = 0.0;
        int same_noise = 1;
        for (int i = 0; i < (int)SR; ++i) {
            float a = osc_noise(&n1), b = osc_noise(&n2);
            if (a != b) same_noise = 0;
            acc += (double)(a * a);
        }
        float rms = (float)sqrt(acc / (double)SR);
        CHECK(same_noise && fabsf(rms - 0.5774f) < 0.02f,
              "dsp: seeded noise repeats exactly and measures 0.577 RMS -> %.4f", (double)rms);

        /* envelope: a 10 ms attack is ~99% up in its stated time, then settles to sustain */
        Adsr e;
        adsr_init(&e, SR);
        adsr_set(&e, 0.010f, 0.100f, 0.70f, 0.050f);
        adsr_on(&e);
        float at480 = 0.0f;
        for (int i = 0; i < 480; ++i) at480 = adsr_next(&e);
        float at_sustain = 0.0f;
        for (int i = 0; i < (int)(SR * 0.5f); ++i) at_sustain = adsr_next(&e);
        CHECK(at480 > 0.98f && at480 <= 1.0f && fabsf(at_sustain - 0.70f) < 5e-3f && adsr_stage(&e) == 3,
              "dsp: a 10 ms attack is 99%% up after 480 samples (%.3f), then sustains at 0.70 (%.3f)",
              (double)at480, (double)at_sustain);

        /* release from sustain, and the voice reports itself free when it is done */
        adsr_off(&e);
        int released_after = -1;
        for (int i = 0; i < (int)(SR * 0.20f); ++i) {
            adsr_next(&e);
            if (released_after < 0 && !adsr_active(&e)) released_after = i;
        }
        /* The release is exponential, so its TAIL outlives its stated time: a -5-pole is 99% down at t = r, and
           getting from the sustain level to silence is ln(0.7/1e-4)/5 * r = 1.77r. Asserting "free at r" was wrong
           about what an exponential release is; the useful claims are -40 dB by r and a freed voice by 2r. */
        CHECK(released_after > 0 && released_after < (int)(SR * 0.12f) && !adsr_active(&e),
              "dsp: a 50 ms exponential release is -40 dB by 50 ms and frees the voice by 120 ms -> %d samples",
              released_after);

        /* LP passes DC and stops the top; HP the reverse. Asserted from the coefficients, not by listening. */
        Biquad lp, hp;
        biquad_init(&lp, SR);
        biquad_set(&lp, WU_FILT_LP, 1000.0f, 0.7071f);
        biquad_init(&hp, SR);
        biquad_set(&hp, WU_FILT_HP, 1000.0f, 0.7071f);
        float lp_dc = biquad_mag_at(&lp, 0.0f), lp_top = biquad_mag_at(&lp, 20000.0f);
        float hp_dc = biquad_mag_at(&hp, 0.0f), hp_top = biquad_mag_at(&hp, 20000.0f);
        CHECK(fabsf(lp_dc - 1.0f) < 1e-3f && lp_top < 0.02f && hp_dc < 0.01f && fabsf(hp_top - 1.0f) < 0.05f,
              "dsp: LP passes DC %.3f and stops 20 kHz %.3f; HP the reverse %.3f/%.3f",
              (double)lp_dc, (double)lp_top, (double)hp_dc, (double)hp_top);

        /* a resonant bandpass on noise must stay finite: a bad coefficient explodes quietly */
        Biquad bp;
        biquad_init(&bp, SR);
        biquad_set(&bp, WU_FILT_BP, 2000.0f, 8.0f);
        Osc nz;
        osc_init(&nz, SR, 0.0f, 99u);
        float peak = 0.0f;
        int finite = 1;
        for (int i = 0; i < (int)SR; ++i) {
            float y = biquad_next(&bp, osc_noise(&nz));
            if (!(y == y) || fabsf(y) > 1e6f) finite = 0;
            if (fabsf(y) > peak) peak = fabsf(y);
        }
        CHECK(finite && peak < 100.0f,
              "dsp: a Q=8 bandpass on white noise stays bounded over a second -> peak %.2f", (double)peak);

        /* the limiter: a 2.0 sine must come out under the threshold, and the gain must be doing the work */
        Limiter lim;
        limiter_init(&lim, SR, 0.9f);
        Osc hot;
        osc_init(&hot, SR, 220.0f, 5u);
        float worst = 0.0f;
        for (int i = 0; i < (int)SR; ++i) {
            float y = limiter_next(&lim, 2.0f * osc_next(&hot, WU_WAVE_SINE));
            if (fabsf(y) > worst) worst = fabsf(y);
        }
        float g = limiter_gain(&lim);
        CHECK(worst <= 0.9f * 1.02f && g < 0.6f,
              "dsp: a 2.0 sine is held at %.3f (threshold 0.90) with gain %.2f", (double)worst, (double)g);
    }

    {
        /* ---- the room: delay and reverb, SLERMed from big-mac's wb_delay / wb_reverb ---- */
        const float SR = 48000.0f;

        /* an impulse into a 100 ms delay with feedback 0.5 at full wet must come back 1.0, 0.5, 0.25 at 4800,
           9600 and 14400 samples. With damping at zero the series is exact, which is the point of damping off. */
        WuDelay *dl = delay_new(SR, 1.0f);
        delay_set(dl, 0.100f, 0.5f, 1.0f);
        float e1 = 0.0f, e2 = 0.0f, e3 = 0.0f;
        for (int i = 0; i < 20000; ++i) {
            float y = delay_next(dl, i == 0 ? 1.0f : 0.0f);
            if (i == 4800) e1 = y;
            if (i == 9600) e2 = y;
            if (i == 14400) e3 = y;
        }
        CHECK(delay_samples(dl) == 4800 && fabsf(e1 - 1.0f) < 1e-6f && fabsf(e2 - 0.5f) < 1e-6f &&
              fabsf(e3 - 0.25f) < 1e-6f,
              "space: a 100 ms delay echoes 1.000/0.500/0.250 at 4800/9600/14400 -> %.3f/%.3f/%.3f",
              (double)e1, (double)e2, (double)e3);

        /* mix 0 must be a bypass, bit for bit — a delay inserted but dry cannot colour the signal at all */
        delay_set(dl, 0.100f, 0.5f, 0.0f);
        int bitwise = 1;
        for (int i = 0; i < 1000; ++i) {
            float x = (float)sin((double)i * 0.01) * 0.5f;
            if (delay_next(dl, x) != x) bitwise = 0;
        }
        CHECK(bitwise, "space: a fully dry delay returns the input bit for bit -> %d", bitwise);
        delay_free(dl);

        /* the reverb must do what its decay parameter says: measure the impulse response and compare with the
           network's own reported RT60, rather than trusting the formula that produced the gain */
        WuVerb *vb = verb_new(SR, 4);
        verb_set(vb, 1.5f, 0.2f, 1.0f);
        float rt_reported = verb_rt60(vb);
        const int N = (int)(SR * 3.0f);
        float *env = (float *)calloc((size_t)(N / 2400 + 2), sizeof(float));
        float pl = 0.0f, pr = 0.0f, tail_max = 0.0f, diff = 0.0f;
        int win = 0;
        for (int i = 0; i < N; ++i) {
            float l = i == 0 ? 1.0f : 0.0f, r = l;
            verb_frame(vb, &l, &r);
            env[win] += l * l + r * r;
            if (i % 2400 == 2399) win++;
            if (i > N - 4800) { if (fabsf(l) > tail_max) tail_max = fabsf(l); }
            diff += fabsf(l - r);
            pl = l; pr = r;
        }
        (void)pl; (void)pr;
        /* find the first 50 ms window at least 60 dB below the peak window */
        float peak_e = 0.0f;
        for (int i = 0; i <= win; ++i) if (env[i] > peak_e) peak_e = env[i];
        int t60_win = -1;
        for (int i = 0; i <= win; ++i) if (env[i] < peak_e * 1e-6f) { t60_win = i; break; }
        float rt_measured = t60_win < 0 ? -1.0f : (float)t60_win * 0.05f;
        CHECK(rt_measured > rt_reported * 0.5f && rt_measured < rt_reported * 2.0f && tail_max < 1e-4f,
              "space: reverb RT60 reports %.2f s and measures %.2f s, and the tail is silent (<1e-4) by 3 s",
              (double)rt_reported, (double)rt_measured);
        CHECK(diff > 1.0f, "space: the reverb is stereo, not a mono tail copied to both channels -> diff %.2f",
              (double)diff);
        free(env);
        verb_free(vb);
    }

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

    {
        /* ---- exposure belongs to the shot ----
           One albedo cannot serve two shots that see the same floor from different angles: brightening it until a
           shadow read in the props shot blew out the establishing shot. So the record carries the light, and this gate
           says the record is what decides: two shots of one film, different strengths, and the lit value follows the
           SHOT, not a constant. */
        FilmShot a, b;
        memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
        a.fov_deg = b.fov_deg = 55.0f;
        a.light.strength = 0.34f; a.light.dist = 14.0f;
        b.light.strength = 0.75f; b.light.dist = 9.0f;
        WuFilm *lf2 = film_new(4, 24.0f);
        film_add(lf2, 1.0f, 1, &a);
        film_add(lf2, 1.0f, 1, &b);

        float s0, d0, s1, d1, k0[3], f0[3], r0[3], k1[3], f1[3], r1[3];
        film_shot_light(lf2, 0, &s0, &d0, k0, f0, r0);
        film_shot_light(lf2, 1, &s1, &d1, k1, f1, r1);
        WuRig *ra = rig_new(4), *rb = rig_new(4);
        V3 subj = v3(0, 0.9f, -1.0f), face = v3(0, 0, 1);
        rig_three_point(ra, subj, d0, s0, v3(k0[0], k0[1], k0[2]), v3(f0[0], f0[1], f0[2]), v3(r0[0], r0[1], r0[2]));
        rig_three_point(rb, subj, d1, s1, v3(k1[0], k1[1], k1[2]), v3(f1[0], f1[1], f1[2]), v3(r1[0], r1[1], r1[2]));
        float la = rig_lit_value(ra, subj, face), lb = rig_lit_value(rb, subj, face);

        /* a shot that never set a light gets the default, so every film written before this field is unchanged */
        memset(&b.light, 0, sizeof b.light);
        WuFilm *lf3 = film_new(2, 24.0f);
        film_add(lf3, 1.0f, 1, &b);
        float sd, dd, kd[3], fd[3], rd[3];
        film_shot_light(lf3, 0, &sd, &dd, kd, fd, rd);
        /* 0.75/0.34 is 2.2× the strength but only 1.77× the lit value: ambient is a constant 0.22 added to every
           surface, so it compresses the ratio, and the two rigs sit at 14 m and 9 m. The gate asserts the ratio is
           clearly more than the 1.0 a constant would give, not the 2.2 the strengths would suggest — the difference
           between those two numbers is what ambient does, and pretending otherwise would hide it. */
        CHECK(fabsf(s0 - 0.34f) < 1e-6f && fabsf(s1 - 0.75f) < 1e-6f && lb > la * 1.7f &&
              fabsf(sd - 0.55f) < 1e-6f && fabsf(dd - 8.0f) < 1e-6f,
              "film: exposure comes from the shot -> 0.34 lights to %.2f, 0.75 to %.2f; an unset shot defaults to "
              "%.2f at %.0f m", (double)la, (double)lb, (double)sd, (double)dd);
        rig_free(ra); rig_free(rb); film_free(lf2); film_free(lf3);
    }

    {
        /* ---- a light with a size has a penumbra, and it widens with the blocker's distance ----
           The two defects left in the props shot — acne and a hard stair-stepped edge — are both "the light has no
           size". PCSS-lite: find the nearest blocker, widen the tap spacing by (gap / zblocker) · radius. The gate
           walks a line of floor points across the shadow edge and counts the samples that are PARTLY lit: with a
           point light (radius 0) the edge is binary, with a radius it is a ramp, and a blocker twice as far from the
           floor gives a wider ramp than one hugging it. */
        float soft_near = 0.0f, soft_far = 0.0f, soft_point = 0.0f;
        for (int which = 0; which < 3; ++which) {
            Frame pf;
            frame_alloc(&pf, 32, 24, 1);
            pf.lights[0] = v3(0.0f, 8.0f, 4.0f);
            pf.lint[0] = 60.0f;
            pf.shadow.pcf = 3;
            pf.shadow.pcf_texels = 1.0f;
            pf.shadow_radius = (which == 0) ? 0.0f : 0.55f;
            /* 0.8 m and 2.6 m above the floor, both well clear of it: at 0.25 m with a 0.25 m half-height the box sat
               ON the floor, the sampled line ran underneath it, and every sample was fully shadowed — no edge, so no
               penumbra to measure, and the first version of this test reported 0 for the near case. */
            float by = (which == 1) ? 0.8f : 2.6f;
            Scene ss;
            ss.root = node_new("root", v3(0, 0, 0));
            ss.count = 0;
            Node *blk = node_new("blk", v3(0.0f, by, -0.47f));
            if (blk) {
                blk->has_mesh = 1;
                mesh_init(&blk->mesh);
                mk_box(&blk->mesh, v3(0, 0, 0), v3(0.6f, 0.3f, 0.6f), 10, 10, 10);
                node_add(ss.root, blk);
            }
            scene_update(&ss);
            shadow_build(&pf, &ss, pf.lights[0], v3(0.0f, 1.0f, -1.5f), 192, 70.0f, 0.02f);
            node_free(ss.root);
            int partial = 0;
            for (int i = 0; i <= 120; ++i) {
                float t = (float)i / 120.0f;
                V3 pt = v3(-2.0f + 4.0f * t, 0.0f, -1.5f);   /* a line across the floor, through the shadow */
                float s = shadow_at_taps(&pf, pt, 3, 1.0f);
                if (s > 0.05f && s < 0.95f) partial++;
            }
            if (which == 0) soft_point = (float)partial;
            else if (which == 1) soft_near = (float)partial;
            else soft_far = (float)partial;
            frame_release(&pf);
        }
        CHECK(soft_far > soft_near && soft_near > soft_point && soft_far > soft_point + 2.0f,
              "shadow: a light with a radius has a penumbra that widens with the blocker's distance -> point light "
              "%0.f partly-lit samples, near blocker %.0f, far blocker %.0f",
              (double)soft_point, (double)soft_near, (double)soft_far);
    }

    {
        /* ---- motion blur by accumulation: exact where nothing moves, a smear where something does ---- */
        int n180 = shutter_samples(180.0f, 8), n360 = shutter_samples(360.0f, 8);
        int n0 = shutter_samples(0.0f, 8), ncap = shutter_samples(720.0f, 4);
        CHECK(n180 == 4 && n360 == 8 && n0 == 1 && ncap == 4,
              "shutter: 180 deg with a budget of 8 is 4 samples, 360 is 8, a closed shutter is 1, >360 clamps -> "
              "%d/%d/%d/%d", n180, n360, n0, ncap);

        float t1 = shutter_time(1.0f, 24.0f, 180.0f, 0, 1);
        float lo = shutter_time(1.0f, 24.0f, 180.0f, 0, 4);
        float hi = shutter_time(1.0f, 24.0f, 180.0f, 3, 4);
        CHECK(fabsf(t1 - 1.0f) < 1e-6f && lo < 1.0f && hi > 1.0f && fabsf((lo + hi) * 0.5f - 1.0f) < 0.02f,
              "shutter: one sample sits on t (%.4f); four straddle it (%.4f .. %.4f), centred on the frame",
              (double)t1, (double)lo, (double)hi);

        /* THE gate: averaging n copies of one image must return that image bit for bit, or every static shot pays
           for a feature that buys it nothing. */
        uint8_t src[24] = { 0, 17, 128, 255, 1, 2, 3, 200, 45, 90, 135, 180, 255, 0, 7, 33, 66, 99, 132, 165, 198,
                            231, 12, 24 };
        double acc[24];
        uint8_t out[24];
        shutter_clear(acc, 24);
        for (int s = 0; s < 3; ++s) shutter_add(acc, src, 24);
        shutter_resolve(acc, 3, out, 24);
        int exact = memcmp(src, out, 24) == 0;

        uint8_t black[3] = { 0, 0, 0 }, white[3] = { 255, 255, 255 }, mid[3];
        double acc2[3];
        shutter_clear(acc2, 3);
        shutter_add(acc2, black, 3);
        shutter_add(acc2, white, 3);
        shutter_resolve(acc2, 2, mid, 3);
        /* Averaging is not the same as blurring, and the difference is what the feature is FOR: two renders of a box
           at two positions must produce values BETWEEN them — coverage the box never occupied in either frame. This
           renders the same box twice, one metre apart, and looks for pixels that are neither background nor box. */
        Frame fa2, fb2;
        int ok_a = frame_alloc(&fa2, 96, 72, 1);
        int ok_b = frame_alloc(&fb2, 96, 72, 1);
        Mesh bm;
        mesh_init(&bm);
        mk_box(&bm, v3(0, 0, 0), v3(0.45f, 0.45f, 0.45f), 240, 40, 40);
        Cam bc = cam_make(v3(0.0f, 1.2f, 5.0f), v3(0.0f, 0.6f, 0.0f), 50.0f, 96, 72);
        M4 m1 = m4_identity();
        m1.m[3] = -0.9f; m1.m[7] = 0.6f; m1.m[11] = 0.0f;
        M4 m2b = m4_identity();
        m2b.m[3] = 0.9f; m2b.m[7] = 0.6f; m2b.m[11] = 0.0f;
        int between = 0;
        if (ok_a && ok_b) {
            int npx = 96 * 72 * 3;
            double *acc3 = (double *)calloc((size_t)npx, sizeof(double));
            frame_clear(&fa2, 20, 20, 20);
            draw_mesh_deferred(&fa2, &bc, &bm, m1, 0);
            frame_clear(&fb2, 20, 20, 20);
            draw_mesh_deferred(&fb2, &bc, &bm, m2b, 0);
            if (acc3) {
                shutter_clear(acc3, npx);
                shutter_add(acc3, fa2.alb, npx);
                shutter_add(acc3, fb2.alb, npx);
                uint8_t *avg = (uint8_t *)calloc((size_t)npx, 1);
                if (avg) {
                    shutter_resolve(acc3, 2, avg, npx);
                    /* a pixel that is neither the (20,20,20) background nor the (240,40,40) box anywhere in the middle
                       band must have been produced by the average alone */
                    for (int i = 0; i < 96 * 72; ++i) {
                        int r = avg[i * 3], g = avg[i * 3 + 1];
                        if (g > 22 && g < 38 && r > 100 && r < 200) between++;
                    }
                    free(avg);
                }
                free(acc3);
            }
        }
        CHECK(exact && mid[0] == 128 && between > 30,
              "shutter: one image averages back to itself (%d), black+white rounds to 128 not 127 (%d), and two "
              "positions of a box produce %d pixels that are neither", exact, mid[0], between);
        frame_release(&fa2);
        frame_release(&fb2);
        mesh_free(&bm);
    }
}
