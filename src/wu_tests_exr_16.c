/* wu_tests_exr_16 — EXR passes: writing B/G/R plus Z and normals, then reading them back.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_exr_16(void)
{
    {
        int w = 8, h = 4, n = w * h;
        float *rgb = (float *)malloc((size_t)n * 3 * sizeof(float));
        float *zb = (float *)malloc((size_t)n * sizeof(float));
        float *nrm = (float *)malloc((size_t)n * 3 * sizeof(float));
        for (int i = 0; i < n; ++i) {
            rgb[i * 3] = (float)i / (float)(n - 1);
            rgb[i * 3 + 1] = 1.0f - (float)i / (float)(n - 1);
            rgb[i * 3 + 2] = 0.5f;
            zb[i] = 1.0f + (float)i * 0.25f;
            nrm[i * 3] = 0.0f; nrm[i * 3 + 1] = 0.0f; nrm[i * 3 + 2] = 1.0f;
        }
        int rc = exr_write_rgb("/tmp/wu_rgb.exr", rgb, w, h);
        CHECK(rc == 0, "exr: writes an RGB file -> rc %d", rc);

        /* the magic number is the first thing any reader checks */
        FILE *f = fopen("/tmp/wu_rgb.exr", "rb");
        uint8_t magic[4] = {0};
        if (f) { fread(magic, 1, 4, f); fclose(f); }
        CHECK(magic[0] == 0x76 && magic[1] == 0x2f && magic[2] == 0x31 && magic[3] == 0x01,
              "exr: file starts with the OpenEXR magic -> %02x %02x %02x %02x",
              magic[0], magic[1], magic[2], magic[3]);

        float *back = (float *)calloc((size_t)n * 3, sizeof(float));
        int bw = 0, bh = 0;
        int rr = exr_read("/tmp/wu_rgb.exr", back, NULL, NULL, &bw, &bh);
        CHECK(rr == 0 && bw == w && bh == h, "exr: reads its own file back -> %dx%d rc %d", bw, bh, rr);
        float worst = 0.0f;
        for (int i = 0; i < n * 3; ++i) worst = fmaxf(worst, fabsf(back[i] - rgb[i]));
        CHECK(worst < 1e-3f, "exr: HALF round trip is within half precision -> worst %.2e", worst);

        /* the Z pass survives too, and it is the reason this module exists */
        float *zb_back = (float *)calloc((size_t)n, sizeof(float));
        int rz = exr_write_rgb_z("/tmp/wu_rgbz.exr", rgb, zb, w, h);
        int rr2 = rz == 0 ? exr_read("/tmp/wu_rgbz.exr", back, zb_back, NULL, &bw, &bh) : -1;
        float zworst = 0.0f;
        if (rr2 == 0) for (int i = 0; i < n; ++i) zworst = fmaxf(zworst, fabsf(zb_back[i] - zb[i]));
        CHECK(rz == 0 && rr2 == 0 && zworst < 1e-3f,
              "exr: the Z pass round trips -> worst %.2e", zworst);

        /* full pass set: colour, depth and normals in one file */
        float *nrm_back = (float *)calloc((size_t)n * 3, sizeof(float));
        int rp = exr_write_passes("/tmp/wu_passes.exr", rgb, zb, nrm, w, h);
        int rr3 = rp == 0 ? exr_read("/tmp/wu_passes.exr", back, zb_back, nrm_back, &bw, &bh) : -1;
        CHECK(rp == 0 && rr3 == 0 && fabsf(nrm_back[2] - 1.0f) < 1e-3f,
              "exr: the pass file carries NX/NY/NZ as well -> z %.3f", nrm_back[2]);

        /* negative control: a file that is not an EXR is refused, not misread */
        FILE *bad = fopen("/tmp/wu_notexr.exr", "wb");
        if (bad) { fwrite("not an exr at all", 1, 17, bad); fclose(bad); }
        int rbad = exr_read("/tmp/wu_notexr.exr", back, NULL, NULL, &bw, &bh);
        CHECK(rbad != 0, "exr: a non-EXR file is refused -> rc %d", rbad);

        free(rgb); free(zb); free(nrm); free(back); free(zb_back); free(nrm_back);
    }
}
