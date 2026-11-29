/* wu_tests_rig_33 — the auto-rig's joints must be inside the body it rigged.

   Item 18 wired a walk and the walk immediately asked a question nothing had asked before: where IS the knee? The
   answer was the world origin. `skin_autorig` measures each joint from the vertices inside a band 4.5% of the body's
   height wide, centred on the joint's fraction of that height — and a box body has vertices only at its corners, so
   ten of these fifteen bands contained nothing. An empty band set `pz` and `px` to zero and the joint landed at
   (midx, cy, 0): both hips, both knees, both upper arms and the whole spine sitting metres away from the character,
   in a body built at (-0.55, 0, -2). Nothing showed it. The idle pose rotates the arms about their own vertical, the
   bone matrices are rest->posed so a wrong rest cancels out, and the skin weights are normalised.

   So the assertion is the plain one the rig should always have had: every joint is inside the mesh's own bounding
   box, and the leg chain is a leg — three joints in one sagittal plane, adding up to less than the body's height.
   On the pre-item tree this file reports ten joints outside a 1.70 m body and a shin 2.019 m long.
*/
#include "wu_tests.h"

/* Six boxes, in the proportions the film's character uses, built anywhere: the position is part of the test, because
   the defect was a joint at the ORIGIN and a body somewhere else. */
static void build_at(Mesh *m, V3 o)
{
    mesh_init(m);
    mk_box(m, v3(o.x - 0.18f, o.y + 0.38f, o.z), v3(0.13f, 0.38f, 0.13f), 46, 56, 82);
    mk_box(m, v3(o.x + 0.18f, o.y + 0.38f, o.z), v3(0.13f, 0.38f, 0.13f), 46, 56, 82);
    mk_box(m, v3(o.x, o.y + 1.07f, o.z), v3(0.24f, 0.32f, 0.15f), 232, 232, 228);
    mk_box(m, v3(o.x - 0.345f, o.y + 1.04f, o.z), v3(0.075f, 0.26f, 0.085f), 180, 180, 178);
    mk_box(m, v3(o.x + 0.345f, o.y + 1.04f, o.z), v3(0.075f, 0.26f, 0.085f), 180, 180, 178);
    mk_box(m, v3(o.x, o.y + 1.52f, o.z), v3(0.18f, 0.18f, 0.18f), 228, 186, 156);
}

static int joint_index(const Skeleton *sk, const char *name)
{
    for (int i = 0; i < sk->n; ++i) if (!strcmp(sk->name[i], name)) return i;
    return -1;
}

void wu_test_rig_33(void)
{
    static const V3 spots[2] = { { -0.55f, 0.0f, -2.0f }, { 3.25f, 0.0f, 7.50f } };
    for (int b = 0; b < 2; ++b) {
        Mesh m;
        build_at(&m, spots[b]);
        V3 lo, hi;
        mesh_bounds(&m, &lo, &hi);      /* the engine's own: a second copy score 0.88 on dupcheck, correctly */
        const float h = hi.y - lo.y;
        Skeleton sk;
        memset(&sk, 0, sizeof sk);
        CHECK(skin_autorig(&m, &sk) == 0, "rig: skin_autorig failed on a six-box body at (%.2f, %.2f) of %d",
              (double)spots[b].x, (double)spots[b].z, b);

        /* 1. EVERY joint inside the body. This is the check that fails on the pre-item tree, ten times. */
        int outside = 0;
        float worst = 0.0f;
        for (int i = 0; i < sk.n; ++i) {
            V3 p = sk.j[i].pos;
            float dx = fmaxf(0.0f, fmaxf(lo.x - p.x, p.x - hi.x));
            float dy = fmaxf(0.0f, fmaxf(lo.y - p.y, p.y - hi.y));
            float dz = fmaxf(0.0f, fmaxf(lo.z - p.z, p.z - hi.z));
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d > 1e-4f) outside++;
            if (d > worst) worst = d;
        }
        CHECK(outside == 0, "rig: %d of %d joints sit outside the body (worst %.3f m from its box) — a joint is "
              "measured from vertices, and an empty band is not a joint", outside, sk.n, (double)worst);

        /* 2. the spine is on the body's centre line, not at the world origin */
        for (int i = 0; i < 3; ++i) {
            V3 p = sk.j[i].pos;
            CHECK(fabsf(p.x - 0.5f * (lo.x + hi.x)) < 0.02f && fabsf(p.z - 0.5f * (lo.z + hi.z)) < 0.02f,
                  "rig: joint %d (spine) is at (%.2f, %.2f), not on the body's centre line", i, (double)p.x, (double)p.z);
        }

        /* 3. the leg chain is a leg: one sagittal plane, and shorter than the body is tall */
        for (int s = 0; s < 2; ++s) {
            int hi_j = joint_index(&sk, s ? "RUpperLeg" : "LUpperLeg");
            int kn = joint_index(&sk, s ? "RLowerLeg" : "LLowerLeg");
            int an = joint_index(&sk, s ? "RFoot" : "LFoot");
            CHECK(hi_j >= 0 && kn >= 0 && an >= 0, "rig: leg %d is missing a joint", s);
            if (hi_j < 0 || kn < 0 || an < 0) continue;
            V3 H = sk.j[hi_j].pos, K = sk.j[kn].pos, A = sk.j[an].pos;
            CHECK(fabsf(H.z - K.z) < 1e-3f && fabsf(K.z - A.z) < 1e-3f,
                  "rig: leg %d is not in one plane (z %.3f / %.3f / %.3f)", s, (double)H.z, (double)K.z, (double)A.z);
            float thigh = vlen(vsub(K, H)), shin = vlen(vsub(A, K));
            CHECK(shin < 0.25f * h, "rig: leg %d has a %.3f m shin on a %.2f m body", s, (double)shin, (double)h);
            CHECK(thigh + shin < 0.60f * h, "rig: leg %d is %.3f m long against a %.2f m body", s,
                  (double)(thigh + shin), (double)h);
            CHECK(A.y < lo.y + 0.10f * h, "rig: leg %d's ankle is %.2f m up a %.2f m body", s,
                  (double)(A.y - lo.y), (double)h);
            /* the ankle is under its own hip: a left leg that ends on the right side of the body is a crossed rig */
            float mx = 0.5f * (lo.x + hi.x);
            CHECK((A.x - mx) * (H.x - mx) > 0.0f, "rig: leg %d's ankle (%.2f) is on the other side of the body "
                  "from its hip (%.2f)", s, (double)A.x, (double)H.x);
        }

        /* 4. the arms are outboard of the hips, and the hands hang below the forearms */
        {
            int hip = joint_index(&sk, "LUpperLeg"), ua = joint_index(&sk, "LUpperArm");
            int la = joint_index(&sk, "LLowerArm"), hd = joint_index(&sk, "LHand");
            CHECK(hip >= 0 && ua >= 0 && la >= 0 && hd >= 0, "rig: the left arm is missing a joint");
            if (hip >= 0 && ua >= 0 && la >= 0 && hd >= 0) {
                CHECK(fabsf(sk.j[ua].pos.x - 0.5f * (lo.x + hi.x)) > fabsf(sk.j[hip].pos.x - 0.5f * (lo.x + hi.x)),
                      "rig: the upper arm (%.2f) is not outboard of the hip (%.2f)",
                      (double)sk.j[ua].pos.x, (double)sk.j[hip].pos.x);
                CHECK(sk.j[hd].pos.y < sk.j[la].pos.y && sk.j[la].pos.y < sk.j[ua].pos.y,
                      "rig: the arm does not descend (%.2f / %.2f / %.2f)", (double)sk.j[ua].pos.y,
                      (double)sk.j[la].pos.y, (double)sk.j[hd].pos.y);
                CHECK(fabsf(sk.j[hd].pos.x - sk.j[la].pos.x) < 1e-3f,
                      "rig: the hand (%.2f) is not under its forearm (%.2f)", (double)sk.j[hd].pos.x,
                      (double)sk.j[la].pos.x);
            }
        }

        /* 5. the same mesh rigs the same way twice: the band growth is deterministic, not seed-dependent */
        Skeleton again;
        memset(&again, 0, sizeof again);
        skin_autorig(&m, &again);
        int same = 1;
        for (int i = 0; i < sk.n && same; ++i)
            if (vlen(vsub(again.j[i].pos, sk.j[i].pos)) > 0.0f) same = 0;
        CHECK(same, "rig: two autorigs of the same mesh disagree");
        mesh_free(&m);
    }
}
