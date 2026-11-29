/* wu_tests_caption_2_tail — the tail of wu_test_caption_2, cut at a top-level block boundary in call order. The unit was still over the doctrine's
   ceiling for a test function; the suite's output is unchanged because the parent calls it in the same position. */
#include "wu_tests.h"

void wu_test_caption_2_tail(void)
{
    {
        int w = 96, h = 96, n = w * h;
        float *r1 = (float *)calloc((size_t)n * 3, sizeof(float));
        /* one small bright blob at the light position, black elsewhere */
        for (int y = 44; y < 52; ++y)
            for (int x = 44; x < 52; ++x)
                for (int c = 0; c < 3; ++c) r1[(y * w + x) * 3 + c] = 1.0f;
        int near_light = (48 * w + 40) * 3;      /* 8 px left of the blob, on the same row */
        post_rays(r1, w, h, 0.5f, 0.5f, 0.5f, 1.0f, 24, 0.94f);
        CHECK(r1[near_light] > 0.01f, "post: rays carry light away from the source -> %.3f", r1[near_light]);

        /* negative control: a frame entirely under the threshold gets no shafts at all */
        float *r2 = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) r2[i] = 0.2f;
        post_rays(r2, w, h, 0.5f, 0.5f, 0.5f, 1.0f, 24, 0.94f);
        int untouched = 1;
        for (int i = 0; i < n * 3; ++i) if (fabsf(r2[i] - 0.2f) > 1e-6f) untouched = 0;
        CHECK0(untouched, "post: rays add nothing when nothing is above the threshold");

        /* accumulation: four different subframes must average exactly, and index 0 must reset */
        float *acc = (float *)malloc((size_t)12 * sizeof(float));
        for (int i = 0; i < 12; ++i) acc[i] = 99.0f;   /* dirty buffer on purpose */
        float sub[4][12];
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < 12; ++i) sub[k][i] = (float)(k + 1);
        for (int k = 0; k < 4; ++k) post_accum(acc, sub[k], 12, k, 4);
        CHECK(fabsf(acc[0] - 2.5f) < 1e-6f && fabsf(acc[11] - 2.5f) < 1e-6f,
              "post: 4 subframes of 1..4 accumulate to the mean 2.5 -> %.4f (no 99 leaked)",
              acc[0]);
        free(acc);
        free(r1); free(r2);
    }
    {
        float m[16];
        skin_bone_matrix(v3(0, 0, 0), v3(1, 0, 0), v3(1, 0, 0), v3(2, 0, 0), m);
        float p0[3] = {0, 0, 0}, p1[3] = {0.5f, 0.5f, 0}, out[3];
        float W1[2] = {1.0f, 0.0f};
        skin_lbs(p0, W1, 1, 2, m, out);
        CHECK(fabsf(out[0] - 1.0f) < 1e-5f && fabsf(out[1]) < 1e-5f,
              "skin: a bone translated +1 moves its vertex +1 -> (%.4f %.4f %.4f)", out[0], out[1], out[2]);
        skin_lbs(p1, W1, 1, 2, m, out);
        CHECK(fabsf(out[0] - 1.5f) < 1e-5f && fabsf(out[1] - 0.5f) < 1e-5f,
              "skin: rotation-free pose is a pure translation -> (%.4f %.4f)", out[0], out[1]);

        /* 50/50 between two translations must land exactly halfway */
        float mats[32];
        skin_bone_matrix(v3(0, 0, 0), v3(1, 0, 0), v3(2, 0, 0), v3(3, 0, 0), mats);
        skin_bone_matrix(v3(0, 0, 0), v3(1, 0, 0), v3(0, 4, 0), v3(1, 4, 0), mats + 16);
        float W2[2] = {0.5f, 0.5f};
        skin_lbs(p0, W2, 1, 2, mats, out);
        CHECK(fabsf(out[0] - 1.0f) < 1e-5f && fabsf(out[1] - 2.0f) < 1e-5f,
              "skin: 50/50 weights land halfway -> (%.4f %.4f) want (1, 2)", out[0], out[1]);

        /* the candy-wrapper: two bones twisting 90 deg opposite ways about X. LBS averages the POSITIONS
           and collapses the point onto the axis; DQS averages the ROTATIONS and keeps it where it is. */
        float R1[16] = {1,0,0,0, 0,0,-1,0, 0,1,0,0, 0,0,0,1};     /* +90 about X */
        float R2[16] = {1,0,0,0, 0,0,1,0, 0,-1,0,0, 0,0,0,1};     /* -90 about X */
        float tw[32];
        memcpy(tw, R1, sizeof(R1));
        memcpy(tw + 16, R2, sizeof(R2));
        float twistp[3] = {0, 1, 0};
        float lo[3], do_[3];
        skin_lbs(twistp, W2, 1, 2, tw, lo);
        skin_dqs(twistp, W2, 1, 2, tw, do_);
        float len_lbs = sqrtf(lo[0]*lo[0] + lo[1]*lo[1] + lo[2]*lo[2]);
        float len_dqs = sqrtf(do_[0]*do_[0] + do_[1]*do_[1] + do_[2]*do_[2]);
        CHECK(len_lbs < 0.05f && len_dqs > 0.99f,
              "skin: candy-wrapper -> LBS collapses to %.3f, DQS holds %.3f", len_lbs, len_dqs);

        /* DQS must agree with LBS on a single bone: same rigid transform, no exotic behaviour */
        float one_W[2] = {1.0f, 0.0f};
        skin_lbs(p1, one_W, 1, 2, mats, out);
        skin_dqs(p1, one_W, 1, 2, mats, do_);
        CHECK(fabsf(out[0] - do_[0]) < 1e-4f && fabsf(out[1] - do_[1]) < 1e-4f,
              "skin: one bone, the two blends agree -> (%.4f %.4f) vs (%.4f %.4f)",
              out[0], out[1], do_[0], do_[1]);

        /* distance weights: a vertex sitting on bone 0 belongs to it, and the row normalises */
        V3 ba[2] = {v3(0, 0, 0), v3(10, 0, 0)};
        V3 bb[2] = {v3(1, 0, 0), v3(11, 0, 0)};
        float pos[3] = {0.5f, 0.05f, 0.0f};
        float Wd[2];
        int rc = skin_weights_by_distance(ba, bb, 2, pos, 1, 2.0f, Wd);
        CHECK(rc == 0 && Wd[0] > 0.9f && fabsf(Wd[0] + Wd[1] - 1.0f) < 1e-5f,
              "skin: distance weights favour the nearest bone -> %.3f / %.3f", Wd[0], Wd[1]);

        /* normalisation of what assets actually ship */
        float messy[2] = {3.0f, 1.0f};
        skin_normalize(messy, 1, 2);
        CHECK(fabsf(messy[0] - 0.75f) < 1e-6f && fabsf(messy[1] - 0.25f) < 1e-6f,
              "skin: unnormalised weights are fixed -> %.3f / %.3f", messy[0], messy[1]);
    }
}
