/* Contiguous run 1 of 3 carved out of one 900-line function. Cut at top-level block boundaries only; the block order is the original order. */

/* wu_tests_y4m_7 — test blocks 8..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_y4m_7_a(void)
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
    wu_test_y4m_7_a_tail();   /* the tail of this unit lives in wu_tests_y4m_7_a_tail.c */
}
