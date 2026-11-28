/* wu_tests_caption_2 — test blocks 3..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_caption_2(void)
{
    {
        int w = 200, h = 120;
        Frame f;
        memset(&f, 0, sizeof(f));
        if (!frame_alloc(&f, w, h, 0)) { CHECK0(0, "caption: frame_alloc failed"); return; }
        frame_clear(&f, 200, 200, 200);            /* a blown-out classroom plate */
        uint8_t white[3] = {255, 255, 255}, dark[3] = {20, 18, 16};
        int plain = draw_caption(&f, "TEST", 0.35f, 3.0f, white);
        int outlined = draw_caption_o(&f, "TEST", 0.35f, 3.0f, white, dark, 2);
        int dark_px = 0;
        for (int i = 0; i < w * h; ++i)
            if (f.rgb[i * 3] < 40 && f.rgb[i * 3 + 1] < 40) dark_px++;
        CHECK(outlined == plain, "caption: the outline does not change the fill ink -> %d / %d",
              outlined, plain);
        CHECK(dark_px > plain, "caption: outline paints a dark ring -> %d dark px for %d ink px",
              dark_px, plain);
        frame_release(&f);
    }
    {
        Lut3D id;
        CHECK0(lut_alloc(&id, 17) == 0 && lut_identity(&id) == 0, "lut: identity built at size 17");

        float px[3] = {0.31f, 0.62f, 0.87f};
        float before[3] = {px[0], px[1], px[2]};
        lut_apply(&id, px, 1, 1.0f);
        CHECK(fabsf(px[0] - before[0]) < 2e-3f && fabsf(px[1] - before[1]) < 2e-3f &&
              fabsf(px[2] - before[2]) < 2e-3f,
              "lut: identity leaves a pixel alone -> (%.4f %.4f %.4f)", px[0], px[1], px[2]);

        /* axis order: a lattice that SWAPS red and blue must actually swap them. If the index were
           (r*size+g)*size+b this test would report them unchanged, which is the whole point. */
        Lut3D sw;
        lut_alloc(&sw, 17);
        for (int b = 0; b < 17; ++b)
            for (int g = 0; g < 17; ++g)
                for (int r = 0; r < 17; ++r) {
                    int i = ((b * 17 + g) * 17 + r) * 3;
                    sw.tab[i] = b / 16.0f;
                    sw.tab[i + 1] = g / 16.0f;
                    sw.tab[i + 2] = r / 16.0f;
                }
        float q[3] = {0.8f, 0.5f, 0.2f};
        lut_apply(&sw, q, 1, 1.0f);
        CHECK(fabsf(q[0] - 0.2f) < 3e-3f && fabsf(q[2] - 0.8f) < 3e-3f,
              "lut: red varies fastest -> (0.8,0.5,0.2) becomes (%.3f,%.3f,%.3f)", q[0], q[1], q[2]);

        /* strength blends, it does not switch */
        float h[3] = {0.8f, 0.5f, 0.2f};
        lut_apply(&sw, h, 1, 0.5f);
        CHECK(fabsf(h[0] - 0.5f) < 5e-3f, "lut: strength 0.5 is halfway -> r %.3f (want 0.500)", h[0]);

        /* a curve LUT must reproduce its own lattice exactly at the lattice points */
        Lut3D cu;
        lut_alloc(&cu, 9);
        lut_from_curve(&cu, 0.35f, 0.02f, 1.1f);
        float lattice[3] = {4.0f / 8.0f, 4.0f / 8.0f, 4.0f / 8.0f}, lat_in = lattice[0];
        float expect = cu.tab[((4 * 9 + 4) * 9 + 4) * 3];
        lut_apply(&cu, lattice, 1, 1.0f);
        CHECK(fabsf(lattice[0] - expect) < 2e-3f,
              "lut: curve LUT is exact at a lattice point -> %.4f vs %.4f (in %.3f)",
              lattice[0], expect, lat_in);

        /* round trip through the format every grading app reads */
        int wr = lut_write_cube(&sw, "/tmp/wu_lut_rt.cube");
        Lut3D rt;
        int rd = wr == 0 ? lut_read_cube(&rt, "/tmp/wu_lut_rt.cube") : -1;
        float rtpx[3] = {0.75f, 0.25f, 0.5f};
        if (rd == 0) lut_apply(&rt, rtpx, 1, 1.0f);
        CHECK(wr == 0 && rd == 0 && fabsf(rtpx[0] - 0.5f) < 4e-3f && fabsf(rtpx[2] - 0.75f) < 4e-3f,
              "lut: .cube round trip preserves the swap -> (%.3f %.3f %.3f)", rtpx[0], rtpx[1], rtpx[2]);
        if (rd == 0) lut_free(&rt);
        lut_free(&cu);
        lut_free(&sw);
        lut_free(&id);

        /* and on a real frame: the engine's 8-bit path */
        Frame fr;
        if (frame_alloc(&fr, 32, 32, 0)) {
            frame_clear(&fr, 204, 51, 128);       /* r 0.8, g 0.2, b 0.5 */
            Lut3D sw2;
            lut_alloc(&sw2, 17);
            for (int b = 0; b < 17; ++b)
                for (int g = 0; g < 17; ++g)
                    for (int r = 0; r < 17; ++r) {
                        int i = ((b * 17 + g) * 17 + r) * 3;
                        sw2.tab[i] = b / 16.0f; sw2.tab[i + 1] = g / 16.0f; sw2.tab[i + 2] = r / 16.0f;
                    }
            int rc = lut_apply_frame(&sw2, &fr, 1.0f);
            CHECK(rc == 0 && abs((int)fr.rgb[0] - 128) <= 2 && abs((int)fr.rgb[2] - 204) <= 2,
                  "lut: frame path swaps r/b in 8-bit -> (%d,%d,%d) from (204,51,128)",
                  fr.rgb[0], fr.rgb[1], fr.rgb[2]);
            lut_free(&sw2);
            frame_release(&fr);
        }
    }
    {
        /* ACES fit: monotonic, and 1.0 does not clip flat at 1.0 */
        CHECK(post_aces(0.18f) > 0.15f && post_aces(0.18f) < 0.35f,
              "post: mid grey maps into the shoulder -> 0.18 -> %.3f", post_aces(0.18f));
        CHECK(post_aces(4.0f) > 0.95f && post_aces(4.0f) <= 1.0f,
              "post: a 4.0 highlight is compressed, not clipped -> %.3f", post_aces(4.0f));
        CHECK(post_aces(0.5f) < post_aces(1.0f) && post_aces(1.0f) < post_aces(2.0f),
              "post: tonemap is monotonic -> %.3f < %.3f < %.3f",
              post_aces(0.5f), post_aces(1.0f), post_aces(2.0f));

        int w = 96, h = 96, n = w * h;
        float *img = (float *)calloc((size_t)n * 3, sizeof(float));
        /* a single bright square in a black field */
        for (int y = 40; y < 56; ++y)
            for (int x = 40; x < 56; ++x)
                for (int c = 0; c < 3; ++c) img[(y * w + x) * 3 + c] = 1.0f;
        int mid = (48 * w + 48) * 3;
        int halo = (48 * w + 62) * 3;            /* 6 px outside the square: inside two blurred radii */
        float mid_before = img[mid], halo_before = img[halo];

        PostParams p;
        post_defaults(&p);
        p.tonemap = 0;                            /* isolate bloom */
        p.bloom_threshold = 0.5f;
        p.bloom_strength = 1.0f;
        p.bloom_radius = 6;
        post_process(img, w, h, p);
        CHECK(img[mid] >= mid_before - 1e-6f && img[halo] > halo_before + 0.01f,
              "post: bloom spills past the highlight -> inside %.3f, halo %.3f (was %.3f)",
              img[mid], img[halo], halo_before);

        /* negative control: nothing above the threshold means bloom adds exactly nothing */
        float *dark = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) dark[i] = 0.30f;
        PostParams pd = p;
        pd.bloom_threshold = 0.9f;
        post_process(dark, w, h, pd);
        int same = 1;
        for (int i = 0; i < n * 3; ++i) if (fabsf(dark[i] - 0.30f) > 1e-5f) same = 0;
        CHECK0(same, "post: a frame under the bloom threshold is untouched");

        /* vignette darkens the corner and leaves the centre alone */
        float *vig = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) vig[i] = 0.8f;
        PostParams pv;
        post_defaults(&pv);
        pv.tonemap = 0; pv.vignette = 0.6f;
        post_process(vig, w, h, pv);
        CHECK(vig[mid] > 0.75f && vig[0] < 0.6f,
              "post: vignette keeps the centre (%.3f) and darkens the corner (%.3f)", vig[mid], vig[0]);

        /* grain is deterministic for a seed and different for another */
        float *g1 = (float *)calloc((size_t)n * 3, sizeof(float));
        float *g2 = (float *)calloc((size_t)n * 3, sizeof(float));
        for (int i = 0; i < n * 3; ++i) { g1[i] = 0.5f; g2[i] = 0.5f; }
        PostParams pg;
        post_defaults(&pg);
        pg.tonemap = 0; pg.grain = 0.2f; pg.seed = 7;
        post_process(g1, w, h, pg);
        post_process(g2, w, h, pg);
        int identical = memcmp(g1, g2, (size_t)n * 3 * sizeof(float)) == 0;
        PostParams pg2 = pg; pg2.seed = 8;
        post_process(g2, w, h, pg2);
        CHECK0(identical && memcmp(g1, g2, (size_t)n * 3 * sizeof(float)) != 0,
              "post: grain is seeded -> same seed identical, new seed differs");

        free(img); free(dark); free(vig); free(g1); free(g2);
    }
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
    {
        Mesh m;
        mesh_init(&m);
        /* two quads that share an edge, but with corners emitted twice at slightly different positions */
        mesh_push(&m, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 200,200,200));
        mesh_push(&m, quad_make(v3(0,0,0.0001f), v3(0,1,0), v3(-1,1,0), v3(-1,0,0),
                                v3(0,0,-1), 200,200,200));
        V3 shared_before = m.q[1].v[0];
        int merged = mesh_weld(&m, 0.001f);
        V3 shared_after = m.q[1].v[0];
        CHECK(merged >= 2 && fabsf(shared_after.z) < 1e-6f,
              "mesh: weld snaps a duplicated seam onto its twin -> %d corners, z %.5f -> %.5f",
              merged, shared_before.z, shared_after.z);

        /* normals: a quad in the XY plane winds to +Z, one on the XZ plane to +Y */
        Mesh n2;
        mesh_init(&n2);
        mesh_push(&n2, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,0), 1,1,1));
        mesh_push(&n2, quad_make(v3(0,0,0), v3(1,0,0), v3(1,0,1), v3(0,0,1), v3(0,0,0), 1,1,1));
        mesh_normals(&n2);
        V3 nA = n2.q[0].n, nB = n2.q[1].n;
        CHECK(fabsf(vlen(nA) - 1.0f) < 1e-5f && fabsf(nA.z) > 0.99f &&
              fabsf(vlen(nB) - 1.0f) < 1e-5f && fabsf(nB.y) > 0.99f,
              "mesh: normals are unit and match the winding -> (%.2f,%.2f,%.2f) / (%.2f,%.2f,%.2f)",
              nA.x, nA.y, nA.z, nB.x, nB.y, nB.z);
        mesh_free(&m);
        mesh_free(&n2);
    }
    {
        int w = 64, h = 64;
        int32_t *ids = (int32_t *)malloc((size_t)w * h * sizeof(int32_t));
        float *zb = (float *)malloc((size_t)w * h * sizeof(float));

        VisTri two[2] = {
            /* a far triangle covering the middle, id 7 */
            {10, 10, 9.0f, 54, 10, 9.0f, 32, 54, 9.0f, 7},
            /* a nearer, smaller one on top of it, id 3 */
            {26, 26, 2.0f, 38, 26, 2.0f, 32, 38, 2.0f, 3},
        };
        int covered = vis_raster(two, 2, w, h, ids, zb);
        int centre = 32 * w + 32;
        CHECK(covered > 0 && ids[centre] == 3 && fabsf(zb[centre] - 2.0f) < 0.2f,
              "vis: the nearer triangle wins the id buffer -> id %d z %.2f (%d px covered)",
              ids[centre], zb[centre], covered);
        int corner = 2 * w + 2;
        CHECK(ids[corner] == -1 && zb[corner] >= WU_VIS_FAR - 1.0f,
              "vis: untouched pixels stay empty -> id %d", ids[corner]);

        /* occlusion: a wall filling the screen at z=1 hides a box whose near plane is 5 */
        float *wall = (float *)malloc((size_t)w * h * sizeof(float));
        for (int i = 0; i < w * h; ++i) wall[i] = 1.0f;
        CHECK0(vis_box_visible(wall, w, h, 10, 10, 40, 40, 5.0f) == 0,
              "vis: a box behind a full wall is culled");
        CHECK0(vis_box_visible(wall, w, h, 10, 10, 40, 40, 0.5f) == 1,
              "vis: a box in front of the wall survives (negative control)");
        for (int i = 0; i < w * h; ++i) wall[i] = WU_VIS_FAR;
        CHECK0(vis_box_visible(wall, w, h, 10, 10, 40, 40, 5.0f) == 1,
              "vis: an empty depth buffer never culls (negative control)");
        float boxes[8] = {10,10,40,40, 0,0,8,8};
        float nz[2] = {5.0f, 5.0f};
        uint8_t vis[2];
        int nvis = vis_cull(wall, w, h, boxes, nz, 2, vis);
        CHECK(nvis == 2 && vis[0] && vis[1], "vis: cull keeps both boxes against an empty buffer -> %d", nvis);

        /* OIT: two half-alpha fragments resolve to a blend, not to whichever came last */
        OitBuffer oit;
        CHECK0(oit_init(&oit, w, h) == 0, "vis: oit buffer initialises");
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            frame_clear(&f, 0, 0, 0);
            oit_clear(&oit);
            oit_add(&oit, 20, 20, v3(255, 0, 0), 0.5f, 1.0f, 0.05f);
            oit_add(&oit, 20, 20, v3(0, 0, 255), 0.5f, 2.0f, 0.05f);
            oit_resolve(&oit, &f);
            int i = (20 * w + 20) * 3;
            CHECK(f.rgb[i] > 40 && f.rgb[i + 2] > 40,
                  "vis: two fragments resolve to a blend -> rgb(%d,%d,%d)", f.rgb[i], f.rgb[i + 1], f.rgb[i + 2]);

            /* one opaque fragment leans the composite toward its colour */
            frame_clear(&f, 0, 0, 0);
            oit_clear(&oit);
            oit_add(&oit, 30, 30, v3(0, 255, 0), 1.0f, 1.0f, 0.05f);
            oit_resolve(&oit, &f);
            int j = (30 * w + 30) * 3;
            CHECK(f.rgb[j + 1] > 100 && f.rgb[j] == 0,
                  "vis: an opaque fragment dominates -> rgb(%d,%d,%d)", f.rgb[j], f.rgb[j + 1], f.rgb[j + 2]);

            /* and a pixel with no fragments is untouched */
            int k = (5 * w + 5) * 3;
            CHECK0(f.rgb[k] == 0 && f.rgb[k + 1] == 0 && f.rgb[k + 2] == 0,
                  "vis: pixels without fragments are untouched");
            frame_release(&f);
        }
        oit_free(&oit);
        free(ids); free(zb); free(wall);
    }
    {
        Mesh src;
        mesh_init(&src);
        mesh_push(&src, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 10,20,30));
        mesh_push(&src, quad_make(v3(0,0,1), v3(1,0,1), v3(1,1,1), v3(0,1,1), v3(0,0,1), 40,50,60));
        int wr = mesh_save_obj(&src, "/tmp/wu_mesh_rt.obj");
        Mesh back;
        mesh_init(&back);
        int rd = wr == 0 ? mesh_load_obj(&back, "/tmp/wu_mesh_rt.obj") : -1;
        CHECK(wr == 0 && rd == 0 && back.n == src.n,
              "mesh: OBJ round trip keeps the quad count -> %d of %d", back.n, src.n);
        float err = 0.0f;
        if (back.n == src.n)
            for (int i = 0; i < src.n; ++i)
                for (int k = 0; k < 4; ++k) err = fmaxf(err, vlen(vsub(src.q[i].v[k], back.q[i].v[k])));
        CHECK(err < 1e-4f, "mesh: OBJ round trip keeps the corners -> max error %.2e", err);

        /* a triangle in the file becomes a degenerate quad; slashes and polygon fans are handled */
        FILE *f = fopen("/tmp/wu_mesh_tri.obj", "w");
        if (f) {
            fprintf(f, "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\n");
            fprintf(f, "f 1/1/1 2/1/1 3/1/1\n");
            fprintf(f, "f 1 2 4 3\n");
            fclose(f);
        }
        Mesh tri;
        mesh_init(&tri);
        mesh_load_obj(&tri, "/tmp/wu_mesh_tri.obj");
        /* one triangle -> one degenerate quad; one 4-gon -> one real quad. Fanning the 4-gon would
           make it two, and a round trip would silently double the mesh every time it was saved. */
        CHECK(tri.n == 2, "mesh: a triangle and a 4-gon load as 2 quads -> %d", tri.n);
        CHECK0(vlen(vsub(tri.q[0].v[3], tri.q[0].v[2])) < 1e-9f,
              "mesh: a loaded triangle is a degenerate quad (v3 == v2)");
        V3 lo, hi;
        mesh_bounds(&src, &lo, &hi);
        CHECK(fabsf(lo.z) < 1e-6f && fabsf(hi.z - 1.0f) < 1e-6f && fabsf(hi.x - 1.0f) < 1e-6f,
              "mesh: bounds span the geometry -> z %.2f..%.2f, x hi %.2f", lo.z, hi.z, hi.x);
        mesh_transform(&src, m4_trs(v3(5, 0, 0), 0.0f, 1.0f));
        mesh_bounds(&src, &lo, &hi);
        CHECK(fabsf(lo.x - 5.0f) < 1e-5f && fabsf(hi.x - 6.0f) < 1e-5f,
              "mesh: transform moves the whole mesh -> x %.2f..%.2f", lo.x, hi.x);
        mesh_free(&src); mesh_free(&back); mesh_free(&tri);
    }
    {
        /* two quads sharing an edge; corner slots are 0..7 */
        Mesh m;
        mesh_init(&m);
        mesh_push(&m, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 1,1,1));
        mesh_push(&m, quad_make(v3(1,0,0), v3(2,0,0), v3(2,1,0), v3(1,1,0), v3(0,0,1), 1,1,1));
        int *off = NULL, *adj = NULL;
        int rc = skin_adjacency_quads(&m, &off, &adj);
        CHECK(rc == 0 && off[8] > 0, "skin: quad adjacency links the shared seam -> %d edges", off ? off[8] : -1);

        /* corner 1 of quad 0 (1,0,0) and corner 0 of quad 1 (1,0,0) are the same point */
        int nv = 8, bones = 2;
        float *W = (float *)calloc((size_t)nv * bones, sizeof(float));
        for (int i = 0; i < nv; ++i) W[i * 2] = 1.0f;      /* everything on bone 0 */
        /* corner slot 1 is (1,0,0) on quad 0; slot 4 is the same point on quad 1 — that pair is the seam,
           so it is the one place a lone weight has neighbours to bleed into (a free corner has none and
           smoothing must leave it alone, which is why the first version of this test failed at 1.000). */
        W[1 * 2] = 0.0f; W[1 * 2 + 1] = 1.0f;              /* one seam corner on bone 1 */
        skin_smooth(W, nv, bones, off, adj, 6, 0.5f);
        CHECK(W[1 * 2 + 1] < 0.95f && W[1 * 2 + 1] > 0.05f,
              "skin: smoothing bleeds a lone weight across the seam -> bone1 %.3f", W[1 * 2 + 1]);
        float sum = W[1 * 2] + W[1 * 2 + 1];
        CHECK(fabsf(sum - 1.0f) < 1e-5f, "skin: smoothing keeps the row normalised -> %.5f", sum);

        /* negative control: a uniform field is a fixed point of smoothing */
        for (int i = 0; i < nv * bones; ++i) W[i] = 0.5f;
        skin_smooth(W, nv, bones, off, adj, 6, 0.5f);
        CHECK(fabsf(W[0] - 0.5f) < 1e-6f && fabsf(W[7] - 0.5f) < 1e-6f,
              "skin: a uniform weight field stays uniform -> %.4f / %.4f", W[0], W[7]);

        /* top-k: keep the two strongest of four, renormalise */
        float row[4] = {0.5f, 0.3f, 0.15f, 0.05f};
        skin_topk(row, 1, 4, 2);
        CHECK(fabsf(row[0] - 0.625f) < 1e-5f && fabsf(row[1] - 0.375f) < 1e-5f &&
              row[2] == 0.0f && row[3] == 0.0f,
              "skin: top-2 keeps the strongest and renormalises -> (%.3f, %.3f, %.0f, %.0f)",
              row[0], row[1], row[2], row[3]);

        free(off); free(adj); free(W);
        mesh_free(&m);
    }
}
