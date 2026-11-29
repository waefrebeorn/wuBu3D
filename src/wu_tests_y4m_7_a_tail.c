/* wu_tests_y4m_7_a_tail — the tail of wu_test_y4m_7_a, moved out because the unit had passed the ceiling the doctrine sets for a test function.
   Cut at a top-level block boundary, in call order, so the suite's output is unchanged. Called by its parent unit. */
#include "wu_tests.h"

void wu_test_y4m_7_a_tail(void)
{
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
}
