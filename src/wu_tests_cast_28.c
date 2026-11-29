/* wu_tests_cast_28 — a blocky body that the engine's own autorig can resolve.

   `wu_skin` (14 functions), `wu_anim` (6) and `wu_ik` (3) have been dormant since they were written, with the recorded
   reason "no characters". This is the first half of the answer: a body built from the engine's own box primitive, in the
   proportions the references use (block torsos, cylinder-ish limbs, a cube head), and proof that `skin_autorig` finds a
   skeleton in it without any hand-authored joint list.

   If autorig returns 0 joints, or puts them somewhere absurd, every pose later is built on a lie — so the assertions here
   are about the SKELETON, not the mesh.
*/
#include "wu_tests.h"

/* The body, in metres, standing on y = 0. Proportions from the reference shorts at 1080x1920: a head that is roughly a
   fifth of the height, limbs about half the torso width, and a torso that is wider than it is deep. */
static void build_body(Mesh *m)
{
    mesh_init(m);
    /* legs */
    mk_box(m, v3(-0.18f, 0.38f, 0.0f), v3(0.13f, 0.38f, 0.13f), 62, 70, 92);
    mk_box(m, v3( 0.18f, 0.38f, 0.0f), v3(0.13f, 0.38f, 0.13f), 62, 70, 92);
    /* torso */
    mk_box(m, v3(0.0f, 1.07f, 0.0f), v3(0.31f, 0.32f, 0.16f), 214, 92, 74);
    /* arms */
    mk_box(m, v3(-0.44f, 1.06f, 0.0f), v3(0.11f, 0.31f, 0.11f), 214, 92, 74);
    mk_box(m, v3( 0.44f, 1.06f, 0.0f), v3(0.11f, 0.31f, 0.11f), 214, 92, 74);
    /* head */
    mk_box(m, v3(0.0f, 1.62f, 0.0f), v3(0.18f, 0.18f, 0.18f), 232, 190, 150);
}

void wu_test_cast_28(void)
{
    Mesh body;
    build_body(&body);
    CHECK(body.n == 36, "cast: the body built %d faces, expected 36 (six boxes)", body.n);

    Skeleton sk;
    memset(&sk, 0, sizeof sk);
    int rc = skin_autorig(&body, &sk);
    CHECK(rc == 0, "cast: skin_autorig returned %d on a six-box body", rc);
    CHECK(sk.n >= 10, "cast: autorig found %d joints, expected at least 10 for a torso+head+4 limbs", sk.n);

    /* the skeleton must span the body it came from: a rig whose joints all sit at one height is a degenerate solve */
    float ymin = 1e9f, ymax = -1e9f;
    for (int i = 0; i < sk.n; ++i) {
        if (sk.j[i].pos.y < ymin) ymin = sk.j[i].pos.y;
        if (sk.j[i].pos.y > ymax) ymax = sk.j[i].pos.y;
    }
    CHECK(ymax - ymin > 0.8f,
          "cast: the rig spans %.2f m vertically (joints %.2f..%.2f) — expected most of a 1.8 m body",
          (double)(ymax - ymin), (double)ymin, (double)ymax);

    /* every joint except the root must have a parent that exists */
    int roots = 0;
    for (int i = 0; i < sk.n; ++i) {
        if (sk.j[i].parent < 0) roots++;
        else if (sk.j[i].parent >= sk.n) {
            CHECK(0, "cast: joint %d has parent %d, outside a rig of %d", i, sk.j[i].parent, sk.n);
            mesh_free(&body);        /* the early exit still owns its fixture */
            return;
        }
    }
    CHECK(roots == 1, "cast: %d root joints — a body has exactly one, and two roots means a broken hierarchy", roots);

    printf("cast: body %d faces, rig %d joints over %.2f m\n", body.n, sk.n, (double)(ymax - ymin));
    mesh_free(&body);
}
