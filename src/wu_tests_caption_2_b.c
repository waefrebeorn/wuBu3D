/* wu_tests_caption_2_b — blocks 9..11 of the caption_2 unit, moved out because the function had reached 438 lines and the
   doctrine sets the ceiling at ~160 for a test unit. Cut at a top-level block boundary, in call order, so the suite's output
   is unchanged by the split. Called from wu_test_caption_2 so the registration and the order stay where they were. */
#include "wu_tests.h"

void wu_test_caption_2_b(void)
{
    {
        Mesh m;
        mesh_init(&m);
        /* two quads that share an edge, but with corners emitted twice at slightly different positions */
        mesh_push(&m, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,1), 200,200,200));
        mesh_push(&m, quad_make(v3(0,0,0.0001f), v3(0,1,0), v3(-1,1,0), v3(-1,0,0),
                                v3(0,0,-1), 200,200,200));
        V3 shared_before = (*mesh_at(&m, 1)).v[0];
        int merged = mesh_weld(&m, 0.001f);
        V3 shared_after = (*mesh_at(&m, 1)).v[0];
        CHECK(merged >= 2 && fabsf(shared_after.z) < 1e-6f,
              "mesh: weld snaps a duplicated seam onto its twin -> %d corners, z %.5f -> %.5f",
              merged, shared_before.z, shared_after.z);

        /* normals: a quad in the XY plane winds to +Z, one on the XZ plane to +Y */
        Mesh n2;
        mesh_init(&n2);
        mesh_push(&n2, quad_make(v3(0,0,0), v3(1,0,0), v3(1,1,0), v3(0,1,0), v3(0,0,0), 1,1,1));
        mesh_push(&n2, quad_make(v3(0,0,0), v3(1,0,0), v3(1,0,1), v3(0,0,1), v3(0,0,0), 1,1,1));
        mesh_normals(&n2);
        V3 nA = (*mesh_at(&n2, 0)).n, nB = (*mesh_at(&n2, 1)).n;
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
                for (int k = 0; k < 4; ++k) err = fmaxf(err, vlen(vsub((*mesh_at(&src, i)).v[k], (*mesh_at(&back, i)).v[k])));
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
        CHECK0(vlen(vsub((*mesh_at(&tri, 0)).v[3], (*mesh_at(&tri, 0)).v[2])) < 1e-9f,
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

        /* top-k on an UNSORTED row: weights stay in their own bone's column.
           The old in-place sort passed the sorted test above while handing
           every weight to the wrong bone here. */
        float urow[4] = {0.05f, 0.5f, 0.15f, 0.3f};
        skin_topk(urow, 1, 4, 2);
        CHECK(urow[0] == 0.0f && fabsf(urow[1] - 0.625f) < 1e-5f &&
              urow[2] == 0.0f && fabsf(urow[3] - 0.375f) < 1e-5f,
              "skin: top-2 unsorted keeps bone identity -> (%.0f, %.3f, %.0f, %.3f)",
              urow[0], urow[1], urow[2], urow[3]);

        /* paint: six bones in a row, vertex between bones 2 and 3. Real
           weights, at most 4 influences, nothing in (0, 0.01), sum 1, and
           the two nearest bones share the vertex equally. */
        V3 ba[6], bb[6];
        for (int i2 = 0; i2 < 6; ++i2) { ba[i2] = v3(i2 * 10.0f, 0, 0); bb[i2] = v3(i2 * 10.0f, 1, 0); }
        float ppos[3] = {25.0f, 0.5f, 3.0f};
        float pw[6] = {0, 0, 0, 0, 0, 0};
        int prc = skin_weights_paint(ba, bb, 6, ppos, 1, 2.0f, pw);
        int nz = 0; float psum = 0.0f, pmin = 1.0f;
        for (int i2 = 0; i2 < 6; ++i2) {
            if (pw[i2] > 0.0f) { nz++; if (pw[i2] < pmin) pmin = pw[i2]; }
            psum += pw[i2];
        }
        CHECK(prc == 0 && nz == 4 && pw[0] == 0.0f && pw[5] == 0.0f &&
              fabsf(pw[2] - pw[3]) < 1e-5f && pw[2] > pw[1] &&
              pmin >= 0.01f && fabsf(psum - 1.0f) < 1e-5f,
              "skin: paint gives 4 influences, nearest share, sum 1 -> nz %d sum %.5f",
              nz, psum);

        free(off); free(adj); free(W);
        mesh_free(&m);
    }
}
