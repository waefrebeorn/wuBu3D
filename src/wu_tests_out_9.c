#include "wu_tests.h"

#include "wu_iout.h"
#include "wu_post.h"

/* 16-bit output. The queue's gate was "round-trip a frame through the writer and read back 756 unique levels or more on
   a gradient ramp" — 756 rather than 256 because eight bits is where the banding comes from: after fog, a smooth
   gradient crosses only a couple of hundred distinct values, and every one of those steps is a visible edge on a dark
   background. The count is checked by reading the file back, not by inspecting the buffer that was written. */
void wu_test_out_9(void)
{
    enum { RW = 1024, RH = 8 };

    {
        float *ramp = (float *)malloc((size_t)RW * RH * 3 * sizeof(float));
        uint16_t *back = (uint16_t *)malloc((size_t)RW * RH * 3 * sizeof(uint16_t));
        uint8_t *eight = (uint8_t *)malloc((size_t)RW * RH * 3);
        const char *path = "build_ramp16.ppm";
        int ok = ramp && back && eight;

        if (ok) {
            for (int i = 0; i < RW; ++i) {
                float v = ((float)i + 0.5f) / (float)RW;
                for (int y = 0; y < RH; ++y) {
                    float *p = ramp + ((size_t)y * RW + i) * 3;
                    p[0] = p[1] = p[2] = v;
                }
            }
            /* The writer takes display-referred values, so encode the ramp first — exactly the domain `to8` truncates.
               Passing linear radiance here double-encodes the picture, which is the defect this module shipped with for
               one build. */
            float *enc = (float *)malloc((size_t)RW * RH * 3 * sizeof(float));
            int wr = -9;
            if (enc) {
                for (int i = 0; i < RW * RH * 3; ++i) enc[i] = post_srgb_encode(ramp[i]);
                wr = ppm16_write(path, enc, RW, RH);
                free(enc);
            }
            int rd = ppm16_read(path, back, RW, RH);
            post_encode(ramp, eight, RW * RH);

            int l16 = rd == 0 ? ppm16_levels(back, RW, RH) : -1;

            /* 8-bit comparison from the same buffer, so the pair differs in precision and nothing else */
            unsigned char seen8[256];
            memset(seen8, 0, sizeof seen8);
            for (int i = 0; i < RW * RH * 3; ++i) seen8[eight[i]] = 1;
            int l8 = 0;
            for (int v = 0; v < 256; ++v) l8 += seen8[v];

            CHECK(wr == 0 && rd == 0 && l16 >= 756,
                  "16-bit: the writer round-trips a %d-step ramp through the file and reads back %d levels (want >= 756; "
                  "8-bit gives %d)", RW, l16, l8);

            /* A gate that cannot fail is not a gate: the same data at eight bits must NOT reach the threshold. */
            CHECK(l8 <= 256 && l16 > l8 * 3,
                  "16-bit: the same ramp at 8 bits stops at %d levels while 16 bits carries %d — the ceiling is the "
                  "format, not the render", l8, l16);

            /* And the reader refuses an 8-bit file rather than misreading its samples as high bytes. */
            FILE *fp = fopen("build_ramp8.ppm", "wb");
            int refused = 0;
            if (fp) {
                fprintf(fp, "P6\n4 1\n255\n");
                fputc(0, fp); fputc(0, fp); fputc(0, fp);
                fclose(fp);
                uint16_t small[12];
                refused = ppm16_read("build_ramp8.ppm", small, 4, 1) != 0;
                remove("build_ramp8.ppm");
            }
            CHECK(refused, "16-bit: the reader refuses an 8-bit PPM instead of shifting its bytes -> %d", refused);

            remove(path);
        }
        free(ramp);
        free(back);
        free(eight);
    }
}
