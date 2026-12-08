/* wu_tests_mesh_4_tail — the tail of wu_test_mesh_4, cut at a top-level block boundary in call order. The unit was still over the doctrine's
   ceiling for a test function; the suite's output is unchanged because the parent calls it in the same position. */
#include "wu_tests.h"

void wu_test_mesh_4_tail(void)
{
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
                Quad q = *mesh_at(&floor_mesh, i);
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
}
