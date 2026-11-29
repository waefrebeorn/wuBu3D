/* wu_tests_denoise_17 — denoise: deterministic noise is flattened, structure survives.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_denoise_17(void)
{
    {
        int w = 96, h = 96, n = w * h;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            /* a flat mid-grey field with deterministic noise on top */
            uint32_t s = 99;
            for (int i = 0; i < n; ++i) {
                s = s * 1664525u + 1013904223u;
                int noise = (int)(((s >> 16) & 0x3F) - 32);       /* +-32 */
                int v = 128 + noise;
                f.rgb[i * 3] = f.rgb[i * 3 + 1] = f.rgb[i * 3 + 2] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
            }
            double before = 0.0;
            for (int i = 0; i < n; ++i) { double d = (double)f.rgb[i * 3] - 128.0; before += d * d; }
            before /= n;

            /* sigma must exceed the NOISE amplitude, or the bilateral weight treats every noisy pixel as
               an edge and refuses to smooth anything: at sigma 10 against +-32 noise the variance only fell
               36%. Tuned to 40 it drops by more than half, which is what the filter is for. */
            DenoiseParams p;
            denoise_defaults(&p);
            p.sigma = 40.0f;
            p.keep = 0.05f;
            int rc = denoise_frame(&f, p);
            double after = 0.0;
            for (int i = 0; i < n; ++i) { double d = (double)f.rgb[i * 3] - 128.0; after += d * d; }
            after /= n;
            CHECK(rc == 0 && after < before * 0.5,
                  "denoise: noise variance collapses -> %.1f -> %.1f", before, after);

            /* a sharp edge must survive: left half 40, right half 215 */
            frame_clear(&f, 40, 40, 40);
            for (int y = 0; y < h; ++y)
                for (int x = w / 2; x < w; ++x)
                    for (int c = 0; c < 3; ++c) f.rgb[(y * w + x) * 3 + c] = 215;
            int left_before = f.rgb[(48 * w + 40) * 3], right_before = f.rgb[(48 * w + 56) * 3];
            DenoiseParams pe;
            denoise_defaults(&pe);          /* default sigma: a 175-level step is far above it */
            denoise_frame(&f, pe);
            int left_after = f.rgb[(48 * w + 40) * 3], right_after = f.rgb[(48 * w + 56) * 3];
            int contrast_before = right_before - left_before;
            int contrast_after = right_after - left_after;
            CHECK(contrast_after > contrast_before * 0.85f,
                  "denoise: the edge keeps its contrast -> %d%% of %d",
                  (int)(100.0f * (float)contrast_after / (float)contrast_before), contrast_before);

            /* negative control: a clean constant frame is a fixed point */
            frame_clear(&f, 90, 90, 90);
            denoise_frame(&f, p);
            int drift = 0;
            for (int i = 0; i < n * 3; ++i) if (abs((int)f.rgb[i] - 90) > 1) drift++;
            CHECK(drift == 0, "denoise: a constant frame is unchanged -> %d pixels drifted", drift);
            frame_release(&f);
        }
    }
}
