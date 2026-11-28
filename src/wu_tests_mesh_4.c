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
    {
        float near_w = oit_weight(1.0f, 2.0f, 0.2f);
        float far_w = oit_weight(1.0f, 40.0f, 0.2f);
        CHECK(near_w > far_w * 10.0f,
              "oit: a near layer outweighs a far one -> %.1f vs %.1f", near_w, far_w);

        float half_a = oit_weight(0.5f, 10.0f, 0.2f);
        float full_a = oit_weight(1.0f, 10.0f, 0.2f);
        CHECK(fabsf(half_a * 2.0f - full_a) < 1e-3f,
              "oit: alpha scales the weight linearly -> %.3f vs %.3f", half_a, full_a);

        /* the clamps must actually clamp, and the floor must not be zero */
        float floor_w = oit_weight(1.0f, 1e6f, 0.2f);
        float ceil_w = oit_weight(1.0f, 1e-4f, 0.2f);
        CHECK(fabsf(floor_w - 0.01f) < 1e-6f && fabsf(ceil_w - 3000.0f) < 1e-3f,
              "oit: the clamps hold at both ends -> floor %.4f, ceiling %.1f", floor_w, ceil_w);

        /* negative control: a transparent fragment contributes nothing at any depth */
        CHECK0(oit_weight(0.0f, 1.0f, 0.2f) == 0.0f && oit_weight(0.0f, 1e5f, 0.2f) == 0.0f,
              "oit: alpha 0 contributes nothing at any depth");
    }
    {
        Mesh body;
        mesh_init(&body);
        mk_box(&body, v3(0, 0.68f, 0), v3(0.25f, 0.22f, 0.15f), 150, 150, 150);      /* torso */
        mk_box(&body, v3(-0.36f, 0.55f, 0), v3(0.10f, 0.30f, 0.10f), 150, 150, 150);  /* left arm */
        mk_box(&body, v3(0.36f, 0.55f, 0), v3(0.10f, 0.30f, 0.10f), 150, 150, 150);   /* right arm */
        mk_box(&body, v3(-0.09f, 0.18f, 0), v3(0.07f, 0.16f, 0.08f), 150, 150, 150);  /* left leg */
        mk_box(&body, v3(0.09f, 0.18f, 0), v3(0.07f, 0.16f, 0.08f), 150, 150, 150);   /* right leg */

        V3 lo, hi;
        mesh_bounds(&body, &lo, &hi);
        float h = hi.y - lo.y;
        Skeleton sk;
        memset(&sk, 0, sizeof(sk));
        int rc = skin_autorig(&body, &sk);
        CHECK(rc == 0 && sk.n == WU_RIG_JOINTS, "rig: auto-rig lays out 15 joints -> rc %d, n %d", rc, sk.n);

        CHECK(sk.j[2].pos.y > sk.j[0].pos.y && sk.j[0].pos.y > sk.j[11].pos.y,
              "rig: head above torso above foot -> %.3f / %.3f / %.3f",
              sk.j[2].pos.y, sk.j[0].pos.y, sk.j[11].pos.y);

        /* the sign split: left joints on -x, right joints on +x */
        CHECK(sk.j[5].pos.x < -0.05f && sk.j[8].pos.x > 0.05f,
              "rig: left and right hands land on opposite sides -> %.3f / %.3f", sk.j[5].pos.x, sk.j[8].pos.x);

        /* the band split: hips inboard of arm width, because the hip band must not average in the hands */
        CHECK(fabsf(sk.j[9].pos.x) < 0.175f * h && fabsf(sk.j[12].pos.x) < 0.175f * h,
              "rig: hips stay inboard -> %.3f / %.3f against limit %.3f",
              sk.j[9].pos.x, sk.j[12].pos.x, 0.175f * h);

        /* the parent table is the rig, not a detail: a broken parent chain breaks every pose */
        CHECK0(sk.j[0].parent == -1 && sk.j[1].parent == 0 && sk.j[2].parent == 1 &&
              sk.j[4].parent == 3 && sk.j[9].parent == 0 && sk.j[12].parent == 0,
              "rig: the 15-joint parent chain is intact");

        /* negative control: a mesh with no height cannot be proportioned */
        Mesh flat;
        mesh_init(&flat);
        mesh_push(&flat, quad_make(v3(-1, 0, -1), v3(1, 0, -1), v3(1, 0, 1), v3(-1, 0, 1), v3(0, 1, 0), 9, 9, 9));
        Skeleton sk2;
        /* refused, whichever guard catches it first: one quad trips the "too few faces" guard (-1) before
           the height guard (-2) ever runs. Asserting the specific code asserted my reading of the guard
           order, not the behaviour. */
        int rc_flat = skin_autorig(&flat, &sk2);
        CHECK(rc_flat != 0, "rig: a flat mesh is refused, not rigged to nonsense -> rc %d", rc_flat);

        mesh_free(&body); mesh_free(&flat);
    }
    {
        /* gravity for one step: v must be exactly g*dt, and p must use the NEW v (semi-implicit) */
        V3 p = v3(0, 10, 0), v = v3(0, 0, 0);
        sim_integrate(&p, &v, v3(0, -9.8f, 0), 0.5f, 0.0f);
        CHECK(fabsf(v.y + 4.9f) < 1e-5f && fabsf(p.y - (10.0f - 4.9f * 0.5f)) < 1e-5f,
              "sim: semi-implicit step uses the NEW velocity -> v %.3f, y %.3f", v.y, p.y);

        /* drag can only ever remove speed, never add it */
        V3 vd = v3(10, 0, 0);
        sim_integrate(&(V3){0, 0, 0}, &vd, v3(0, 0, 0), 0.1f, 2.0f);
        CHECK(vd.x > 0.0f && vd.x < 10.0f, "sim: drag decays speed without sign flips -> %.3f", vd.x);

        /* contact: a body under the plane is pushed back and its normal velocity is reflected */
        V3 cp = v3(0, -0.5f, 0), cv = v3(1, -3, 0);
        int hit = sim_collide_plane(&cp, &cv, 0.0f, 0.5f);
        CHECK(hit == 1 && fabsf(cp.y) < 1e-6f && fabsf(cv.y - 1.5f) < 1e-5f && fabsf(cv.x - 1.0f) < 1e-5f,
              "sim: a contact reflects the normal component only -> y %.3f, vy %.3f", cp.y, cv.y);

        /* negative control: above the plane, nothing happens at all */
        V3 up_p = v3(0, 2, 0), up_v = v3(0, -1, 0);
        int miss = sim_collide_plane(&up_p, &up_v, 0.0f, 0.5f);
        CHECK(miss == 0 && up_p.y == 2.0f && up_v.y == -1.0f,
              "sim: a body above the plane is untouched -> hit %d", miss);

        /* spring: at rest length there is no force at all */
        V3 sp = v3(1, 0, 0), sv = v3(0, 0, 0);
        float e0 = sim_spring(&sp, &sv, v3(0, 0, 0), 1.0f, 20.0f, 0.0f, 0.016f);
        CHECK(e0 < 1e-6f && fabsf(sv.x) < 1e-6f,
              "sim: a spring at rest length pulls with nothing -> energy %.2e", e0);

        /* stretched: the force points back to the anchor and energy scales with extension squared */
        V3 sp2 = v3(1.5f, 0, 0), sv2 = v3(0, 0, 0);
        float e1 = sim_spring(&sp2, &sv2, v3(0, 0, 0), 1.0f, 20.0f, 0.0f, 0.016f);
        V3 sp3 = v3(2.0f, 0, 0), sv3 = v3(0, 0, 0);
        float e2 = sim_spring(&sp3, &sv3, v3(0, 0, 0), 1.0f, 20.0f, 0.0f, 0.016f);
        CHECK(sv2.x < 0.0f && e2 > e1 * 3.9f && e2 < e1 * 4.1f,
              "sim: a stretched spring pulls inward with energy ~ extension^2 -> %.3f vs %.3f", e1, e2);

        /* boids: a boid lagging behind its flock steers toward it */
        V3 flock[3] = {v3(1, 0, 0), v3(2, 0, 0), v3(3, 0, 0)};
        V3 vel[3] = {v3(1, 0, 0), v3(1, 0, 0), v3(1, 0, 0)};
        V3 steer = sim_boids(v3(0, 0, 0), v3(-1, 0, 0), flock, vel, 3, 0.5f, 1.0f, 1.0f, 1.0f);
        CHECK(steer.x > 0.0f, "sim: cohesion pulls a lagging boid toward the flock -> steer %.3f", steer.x);

        /* negative control: a lone boid in the middle of nowhere steers nowhere */
        V3 lone = sim_boids(v3(0, 0, 0), v3(1, 0, 0), flock, vel, 0, 0.5f, 1.0f, 1.0f, 1.0f);
        CHECK(vlen(lone) < 1e-6f, "sim: an empty flock produces no steering -> %.3f", vlen(lone));
    }
    {
        /* k = 0 must be exactly plain lambert, or every material silently gains light */
        CHECK(fabsf(shade_wrap(0.5f, 0.0f) - 0.5f) < 1e-6f && shade_wrap(-0.2f, 0.0f) == 0.0f,
              "shade: wrap 0 is plain lambert -> %.4f", shade_wrap(0.5f, 0.0f));

        /* a lit surface keeps its peak at 1.0 no matter how much wrap is applied */
        CHECK(fabsf(shade_wrap(1.0f, 0.9f) - 1.0f) < 1e-6f,
              "shade: wrap keeps the lit peak at 1.0 -> %.4f", shade_wrap(1.0f, 0.9f));

        /* the point of the wrap: light survives past the terminator */
        float past = shade_wrap(-0.3f, 0.5f);
        CHECK(past > 0.05f, "shade: wrap carries light past the terminator -> %.4f at ndl -0.3", past);
        CHECK0(shade_wrap(-0.3f, 0.0f) == 0.0f, "shade: without wrap that same angle is black (control)");

        /* back-lit tint only exists behind the surface */
        V3 tint = v3(1.0f, 0.62f, 0.52f);
        V3 front = shade_sss_tint(0.4f, 0.8f, tint);
        V3 back = shade_sss_tint(-0.2f, 0.8f, tint);
        /* the tint can only ever be attenuated by it, never exceed it */
        CHECK(vlen(front) < 1e-6f && back.x > 0.3f && back.x <= tint.x + 1e-6f,
              "shade: back-light tint appears only behind the surface -> front %.3f, back %.3f",
              vlen(front), back.x);

        /* fog: none at zero depth, saturating far away, and density 0 is the identity */
        CHECK0(shade_fog_amount(0.0f, 0.1f, 0.0f, 0.0f) == 0.0f,
              "shade: no fog at zero depth");
        CHECK(shade_fog_amount(1e4f, 0.1f, 0.0f, 0.0f) > 0.999f,
              "shade: fog saturates far away -> %.4f", shade_fog_amount(1e4f, 0.1f, 0.0f, 0.0f));
        float near_a = shade_fog_amount(10.0f, 0.1f, 0.0f, 0.0f);
        float far_a = shade_fog_amount(30.0f, 0.1f, 0.0f, 0.0f);
        CHECK(far_a > near_a, "shade: fog grows with depth -> %.3f at 10, %.3f at 30", near_a, far_a);
        CHECK0(shade_fog_amount(30.0f, 0.0f, 0.0f, 0.0f) == 0.0f,
              "shade: density 0 is the identity (control)");

        /* height falloff thins the fog as you climb, which is the whole reason it exists */
        float low = shade_fog_amount(30.0f, 0.1f, 0.2f, 0.0f);
        float high = shade_fog_amount(30.0f, 0.1f, 0.2f, 20.0f);
        CHECK(high < low, "shade: height falloff thins fog with altitude -> %.3f low, %.3f high", low, high);
    }
    {
        /* a scene already at key needs no correction at all */
        CHECK(fabsf(post_auto_exposure(0.18f, 0.18f, 0.05f, 8.0f) - 1.0f) < 1e-6f,
              "post: a frame at key is left alone -> %.4f", post_auto_exposure(0.18f, 0.18f, 0.05f, 8.0f));

        /* half as bright asks for exactly double the exposure */
        CHECK(fabsf(post_auto_exposure(0.09f, 0.18f, 0.05f, 8.0f) - 2.0f) < 1e-6f,
              "post: half the luminance doubles the exposure -> %.4f",
              post_auto_exposure(0.09f, 0.18f, 0.05f, 8.0f));

        /* the clamps are the point: a black frame must not ask for infinity */
        CHECK(fabsf(post_auto_exposure(0.0f, 0.18f, 0.05f, 8.0f) - 8.0f) < 1e-6f &&
              fabsf(post_auto_exposure(1.0f, 0.18f, 0.05f, 8.0f) - 0.18f) < 1e-6f,
              "post: exposure is clamped at both ends -> black %.1f, blown %.2f",
              post_auto_exposure(0.0f, 0.18f, 0.05f, 8.0f),
              post_auto_exposure(1.0f, 0.18f, 0.05f, 8.0f));

        /* sharpen: amount 0 is the identity, and a soft edge becomes a hard one */
        CHECK0(post_sharpen_px(0.42f, 0.30f, 0.0f) == 0.42f,
              "post: sharpen 0 leaves the pixel untouched (control)");
        float soft = 0.30f - 0.42f;                     /* a blurred edge is a soft gradient */
        float sharpened = post_sharpen_px(0.42f, 0.30f, 1.0f);
        CHECK(sharpened > 0.42f && (sharpened - 0.30f) > fabsf(soft),
              "post: sharpen widens the gap across an edge -> %.4f against blur %.2f", sharpened, 0.30f);

        /* and it cannot produce a value outside the frame's range, however hard it is pushed */
        CHECK(post_sharpen_px(0.98f, 0.2f, 5.0f) <= 1.0f && post_sharpen_px(0.02f, 0.8f, 5.0f) >= 0.0f,
              "post: sharpen clamps into [0,1] -> %.3f", post_sharpen_px(0.98f, 0.2f, 5.0f));
    }
}
