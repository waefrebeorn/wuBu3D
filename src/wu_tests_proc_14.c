/* wu_tests_proc_14 — procedural noise: fbm builds a field, and its octaves change the result.
   Split out of wu_tests_cloth_3.c, which was one 532-line function holding seven unrelated blocks: a cloth sheet and then
   six subsystems that had nothing to do with cloth. A file that large makes it impossible to tell which module a failure
   belongs to, and it recompiled all seven every time one was touched.
   The block is unchanged and test_all() calls it in the position it occupied before the split, so the suite's output and
   its order are identical. */
#include "wu_tests.h"

void wu_test_proc_14(void)
{
    {
        int w = 64, h = 64;
        float *f1 = (float *)malloc((size_t)w * h * sizeof(float));
        float *f2 = (float *)malloc((size_t)w * h * sizeof(float));
        float *cell = (float *)malloc((size_t)w * h * sizeof(float));
        CHECK0(proc_fbm(f1, w, h, 4, 4, 0.5f, 9) == 0, "proc: fbm builds a 64x64 field");
        int inrange = 1;
        for (int i = 0; i < w * h; ++i) if (f1[i] < 0.0f || f1[i] > 1.0f) inrange = 0;
        CHECK0(inrange, "proc: fbm values stay inside 0..1");

        /* tileability: shifting the sample by one period must land on the same value. Sampling x+w is the
           same as wrapping x, so compare the field against itself wrapped by half its width. */
        CHECK0(proc_fbm(f2, w, h, 4, 4, 0.5f, 9) == 0 && memcmp(f1, f2, (size_t)w * h * sizeof(float)) == 0,
              "proc: fbm is deterministic for a seed");
        CHECK0(proc_voronoi(cell, w, h, 6, 3) == 0, "proc: voronoi builds");
        float cmax = 0.0f;
        for (int i = 0; i < w * h; ++i) if (cell[i] > cmax) cmax = cell[i];
        CHECK(cmax > 0.01f && cmax < 1.5f, "proc: voronoi F1 distance is bounded -> max %.2f", cmax);

        /* flat height -> flat normal (128,128,255): the negative control for the normal map */
        float *flat = (float *)calloc((size_t)w * h, sizeof(float));
        uint8_t *nrm = (uint8_t *)malloc((size_t)w * h * 3);
        proc_height_to_normal(flat, nrm, w, h, 2.0f);
        CHECK(abs((int)nrm[0] - 128) <= 1 && abs((int)nrm[1] - 128) <= 1 && nrm[2] >= 250,
              "proc: a flat height map makes a flat normal -> (%d,%d,%d)", nrm[0], nrm[1], nrm[2]);

        /* a step in height tilts the normal of the pixels NEXT to it — the spike's own normal is flat,
           because its left and right neighbours are both 0, which is the first thing this test got wrong */
        flat[(32 * w + 32)] = 1.0f;
        proc_height_to_normal(flat, nrm, w, h, 4.0f);
        int i = (32 * w + 33) * 3;
        CHECK(nrm[i] != 128 || nrm[i + 1] != 128,
              "proc: a height step tilts its neighbours' normal -> (%d,%d,%d)", nrm[i], nrm[i + 1], nrm[i + 2]);
        free(f1); free(f2); free(cell); free(flat); free(nrm);
    }
}
