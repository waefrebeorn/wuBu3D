/* wu_tests_mesh_4 — test blocks 5..8 of the former single test function.
   Cut at top-level block boundaries only, and kept in call order with its siblings, so the suite's
   output is unchanged by the split. */
#include "wu_tests.h"

void wu_test_mesh_4(void)
{
    {
        Mesh sphere;
        mesh_init(&sphere);
        mk_sphere(&sphere, v3(0, 0, 0), 1.0f, 24, 12, 180, 180, 180);
        int before = sphere.n;
        V3 lo0, hi0, lo1, hi1;
        mesh_bounds(&sphere, &lo0, &hi0);
        /* the budget is OUTPUT faces: 288 quads tessellate to 576 triangles, so 300 faces is a real
           simplification of about half */
        int target = 300;
        int after = mesh_simplify(&sphere, target);
        mesh_bounds(&sphere, &lo1, &hi1);
        /* say the units out loud: 288 quads is 576 triangles, and the budget is faces */
        CHECK(after > 0 && after <= (int)(target * 1.15f) && after >= (int)(target * 0.8f),
              "mesh: QEM reaches roughly the requested face count -> %d quads (%d tris) to %d faces",
              before, before * 2, after);
        float dlo = vlen(vsub(lo1, lo0)), dhi = vlen(vsub(hi1, hi0));
        CHECK(dlo < 0.15f && dhi < 0.15f,
              "mesh: simplification keeps the silhouette -> bounds moved %.3f / %.3f", dlo, dhi);
        int finite = 1;
        for (int i = 0; i < sphere.n; ++i)
            for (int k = 0; k < 4; ++k) {
                V3 p = sphere.q[i].v[k];
                if (!isfinite(p.x) || !isfinite(p.y) || !isfinite(p.z)) finite = 0;
            }
        CHECK0(finite, "mesh: every simplified corner is finite");

        /* a cube has flat faces and axis-aligned corners: simplifying it must not move its bounds */
        Mesh cube;
        mesh_init(&cube);
        mk_box(&cube, v3(0, 0, 0), v3(1, 1, 1), 200, 200, 200);
        mesh_bounds(&cube, &lo0, &hi0);
        int cbefore = cube.n;
        /* a cube is 12 triangles: ask for 10, not 3. Collapsing a box to almost nothing is a legitimate
           request and it necessarily moves the corners — the assertion has to match how hard it was asked. */
        int cafter = mesh_simplify(&cube, 10);   /* 6 quads = 12 triangles; 10 faces is a mild collapse */
        mesh_bounds(&cube, &lo1, &hi1);
        CHECK(cafter > 0 && vlen(vsub(lo1, lo0)) < 0.35f && vlen(vsub(hi1, hi0)) < 0.35f,
              "mesh: a lightly simplified cube keeps its bounds -> %d -> %d faces, corners moved %.3f",
              cbefore, cafter, vlen(vsub(lo1, lo0)));

        /* negative control: asking for at least as many faces changes nothing */
        Mesh keep;
        mesh_init(&keep);
        mk_sphere(&keep, v3(0, 0, 0), 1.0f, 8, 6, 180, 180, 180);
        int kbefore = keep.n;
        int kafter = mesh_simplify(&keep, kbefore * 4);
        CHECK(kafter == kbefore, "mesh: a target above the face count leaves the mesh alone -> %d", kafter);

        mesh_free(&sphere); mesh_free(&cube); mesh_free(&keep);
    }
    {
        /* a strip of four quads in a row, so the adjacency graph is a chain */
        Mesh m;
        mesh_init(&m);
        for (int i = 0; i < 4; ++i)
            mesh_push(&m, quad_make(v3((float)i, 0, 0), v3((float)i + 1, 0, 0),
                                    v3((float)i + 1, 1, 0), v3((float)i, 1, 0), v3(0, 0, 1), 90, 90, 90));
        int *off = NULL, *adj = NULL;
        int rc = skin_adjacency_quads(&m, &off, &adj);
        int nv = 16, bones = 2;
        float *W = (float *)calloc((size_t)nv * bones, sizeof(float));
        unsigned char *pinned = (unsigned char *)calloc((size_t)nv, 1);
        /* a hard split first (left half bone 0, right half bone 1), then two pinned seeds — an all-zero
           row is not a weight field, it is an absence, and the fallback bakes it to bone 0 so nothing can
           ever diffuse. That was the first version of this test. */
        for (int v = 0; v < nv; ++v) {
            float x = m.q[v / 4].v[v % 4].x;
            W[v * 2 + (x < 2.0f ? 0 : 1)] = 1.0f;
        }
        pinned[0] = 1;
        pinned[15] = 1;
        int dr = skin_weights_diffuse(W, nv, bones, off, adj, pinned, 12, 0.5f);

        CHECK0(rc == 0 && dr == 0, "skin: diffusion runs on quad adjacency");
        CHECK(W[0] == 1.0f && W[1] == 0.0f,
              "skin: a pinned seed does not move -> (%.3f, %.3f)", W[0], W[1]);

        /* somewhere between the seeds, both bones must have some weight — the field spread */
        int spread = 0;
        for (int v = 1; v < nv; ++v)
            if (W[v * 2] > 0.01f && W[v * 2 + 1] > 0.01f) spread++;
        CHECK(spread > 0, "skin: the field spreads between the seeds -> %d blended slots", spread);

        int normalised = 1;
        for (int v = 0; v < nv; ++v)
            if (fabsf(W[v * 2] + W[v * 2 + 1] - 1.0f) > 1e-4f) normalised = 0;
        CHECK0(normalised, "skin: every row still sums to 1 after diffusion");

        free(off); free(adj); free(W); free(pinned);
        mesh_free(&m);
    }
    {
        /* a pure 90-degree twist about +Z: swing must be identity, twist must be 90 */
        float half = 45.0f * (PI / 180.0f);
        float qtw[4] = {0.0f, 0.0f, sinf(half), cosf(half)};
        float sw[4], tw_deg = 0.0f;
        skin_swing_twist(qtw, (float[]){0, 0, 1}, sw, &tw_deg);
        CHECK(fabsf(tw_deg - 90.0f) < 1.0f && fabsf(sw[0]) < 1e-3f && fabsf(sw[1]) < 1e-3f,
              "rig: a pure twist puts nothing in the swing -> twist %.1f deg, swing (%.3f, %.3f)",
              tw_deg, sw[0], sw[1]);

        /* a pure 90-degree swing about +X: the twist about Z must be ~0 */
        float qsw[4] = {sinf(half), 0.0f, 0.0f, cosf(half)};
        skin_swing_twist(qsw, (float[]){0, 0, 1}, sw, &tw_deg);
        CHECK(fabsf(tw_deg) < 1.0f, "rig: a pure swing leaves no twist -> %.1f deg", tw_deg);

        /* spread 180 degrees over three joints: each carries 60, and the total survives */
        float ang[3];
        float total = skin_twist_distribute(3, 180.0f, ang, 0);
        CHECK(fabsf(ang[0] - 60.0f) < 0.01f && fabsf(total - 180.0f) < 0.01f,
              "rig: twist spreads evenly over the chain -> %.1f / %.1f / %.1f (sum %.1f)",
              ang[0], ang[1], ang[2], total);
        /* the point of the fix: no single joint carries the whole turn */
        CHECK(ang[0] < 180.0f * 0.5f,
              "rig: no joint carries the whole twist -> max %.1f of 180", ang[0]);

        /* weighted mode puts more on the end joint, and still conserves the total */
        float wang[3], wsum = skin_twist_distribute(3, 180.0f, wang, 1);
        CHECK(wang[2] > wang[0] && fabsf(wsum - 180.0f) < 0.01f,
              "rig: weighted distribution leans to the end -> %.1f vs %.1f (sum %.1f)",
              wang[2], wang[0], wsum);

        /* FK/IK blend endpoints and the midpoint */
        float fk[4] = {sinf(half), 0, 0, cosf(half)};
        float ik[4] = {0, sinf(half), 0, cosf(half)};
        float out[4];
        skin_fkik_blend(fk, ik, 0.0f, out);
        int at_fk = fabsf(out[0] - fk[0]) < 1e-4f && fabsf(out[2]) < 1e-4f;
        skin_fkik_blend(fk, ik, 1.0f, out);
        int at_ik = fabsf(out[1] - ik[1]) < 1e-4f && fabsf(out[0]) < 1e-4f;
        skin_fkik_blend(fk, ik, 0.5f, out);
        float len = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
        CHECK(at_fk && at_ik && fabsf(len - 1.0f) < 1e-4f && out[0] > 0.01f && out[1] > 0.01f,
              "rig: FK/IK blend hits both ends and stays a unit quaternion -> |q| %.4f", len);
    }
    {
        int w = 128, h = 96;
        Frame f;
        if (frame_alloc(&f, w, h, 0)) {
            Cam cam = cam_make(v3(0, 2.2f, 3.4f), v3(0, 0.2f, 0), 52.0f, w, h);

            /* the floor is geometry, not a background: a wide quad at y = 0 */
            Mesh floor_mesh;
            mesh_init(&floor_mesh);
            mesh_push(&floor_mesh, quad_make(v3(-6, 0, -6), v3(6, 0, -6), v3(6, 0, 6), v3(-6, 0, 6),
                                             v3(0, 1, 0), 200, 200, 200));
            /* a box sitting above the floor, offset in +x, so a tilted light throws its shadow to -x */
            Mesh box_mesh;
            mesh_init(&box_mesh);
            mk_box(&box_mesh, v3(0.6f, 0.55f, 0), v3(0.45f, 0.55f, 0.45f), 120, 120, 120);

            V3 light = vnorm(v3(0.8f, -1.0f, 0.0f));    /* the box's shadow falls toward -x */

            /* baseline: floor only, no shadow pass */
            frame_clear(&f, 10, 11, 14);
            for (int i = 0; i < floor_mesh.n; ++i) {
                Quad q = floor_mesh.q[i];
                shade_tri_x(&f, &cam, q.v[0], q.v[1], q.v[2], q.n, q.col, 255, 1, 0);
                shade_tri_x(&f, &cam, q.v[0], q.v[2], q.v[3], q.n, q.col, 255, 1, 0);
            }
            /* find the pixel under the box's shadow: project the box centre onto the plane, then to screen */
            V3 centre = v3(0.6f, 0.55f, 0);
            float t = (0.0f - centre.y) / light.y;
            V3 hit = v3(centre.x + light.x * t, 0.0f, centre.z + light.z * t);
            /* cam_project expects VIEW space, not world: passing the world point put the sample outside
               the frame, which read as "the shadow landed nowhere" */
            float sx = 0.0f, sy = 0.0f, sz = 0.0f;
            cam_project(&cam, cam_view(&cam, hit), &sx, &sy, &sz);
            int px = (int)sx, py = (int)sy;
            int base = (py >= 0 && py < h && px >= 0 && px < w) ? f.rgb[(py * w + px) * 3] : -1;
            int fx = 4, fy = 6, away_before = f.rgb[(fy * w + fx) * 3];

            /* now the shadow */
            int nq = shadow_planar(&f, &cam, &box_mesh, m4_identity(), light, 0.0f, 0.85f);
            int dark = (py >= 0 && py < h && px >= 0 && px < w) ? f.rgb[(py * w + px) * 3] : -1;

            CHECK(nq == box_mesh.n && base > 0 && dark >= 0 && dark < base * 0.6f,
                  "shadow: the projected silhouette darkens the floor where the light points -> %d -> %d",
                  base, dark);

            /* a pixel far from the shadow is untouched — measured against itself, because the floor fills
               the frame and there is no background to compare with */
            int away = f.rgb[(fy * w + fx) * 3];
            CHECK(abs(away - away_before) <= 2, "shadow: a pixel away from the silhouette is left alone -> %d -> %d",
                  away_before, away);

            /* negative control: an empty mesh draws nothing */
            Mesh empty;
            mesh_init(&empty);
            int zero = shadow_planar(&f, &cam, &empty, m4_identity(), light, 0.0f, 0.85f);
            CHECK(zero == 0, "shadow: nothing is drawn for an empty mesh -> %d", zero);

            mesh_free(&floor_mesh); mesh_free(&box_mesh); mesh_free(&empty);
            frame_release(&f);
        }
    }
    {
        /* hand * grip must reproduce the authored pose exactly: that IS the definition of the grip */
        M4 hand = m4_trs(v3(1.2f, 0.4f, -0.6f), 0.7f, 1.0f);
        M4 want = m4_trs(v3(0.3f, 1.1f, 0.2f), 1.9f, 1.0f);
        M4 grip;
        int rc = grab_grip(hand, want, &grip);
        V3 probe = v3(0.25f, -0.5f, 0.75f);
        V3 through = m4_point(m4_mul(hand, grip), probe);
        V3 direct = m4_point(want, probe);
        float err = vlen(vsub(through, direct));
        CHECK(rc == 0 && err < 1e-4f,
              "grab: hand * grip reproduces the authored pose -> error %.2e", err);

        /* a singular hand has no grip, and saying so beats returning garbage */
        M4 flat = m4_trs(v3(0, 0, 0), 0.0f, 0.0f);
        M4 bad;
        CHECK0(grab_grip(flat, want, &bad) != 0, "grab: a zero-scaled hand is refused, not inverted");

        /* resting on a surface: lowest point lands exactly on it */
        V3 pts[4] = {v3(0, 0.55f, 0), v3(1, 1.5f, 0), v3(1, 0.7f, 1), v3(0, 1.1f, 1)};
        float dy = grab_place_on(pts, 4, 0.25f);
        float lowest = 1e9f;
        for (int i = 0; i < 4; ++i) if (pts[i].y + dy < lowest) lowest = pts[i].y + dy;
        CHECK(fabsf(lowest - 0.25f) < 1e-5f, "grab: placement rests the lowest point on the surface -> %.4f", lowest);

        /* grid snap moves an off-grid point and leaves an on-grid point alone (negative control) */
        V3 s1 = grab_snap3(v3(1.27f, 0.0f, -0.74f), 0.5f);
        V3 s2 = grab_snap3(v3(1.5f, 0.0f, -0.5f), 0.5f);
        CHECK(fabsf(s1.x - 1.5f) < 1e-5f && fabsf(s1.z + 0.5f) < 1e-5f &&
              fabsf(s2.x - 1.5f) < 1e-5f && fabsf(s2.z + 0.5f) < 1e-5f,
              "grab: grid snap rounds off-grid and preserves on-grid -> (%.2f, %.2f)", s1.x, s1.z);

        /* the reach target sits standoff units back along the approach */
        V3 tgt = grab_target(v3(0, 1, 0), v3(0, 0, 2), 0.6f);
        CHECK(fabsf(vlen(vsub(tgt, v3(0, 1, 0))) - 0.6f) < 1e-5f,
              "grab: the reach target is standoff units from the object -> %.4f", vlen(vsub(tgt, v3(0, 1, 0))));
    }
    wu_test_mesh_4_b();   /* the tail of this unit lives in wu_tests_mesh_4_b.c */
}
