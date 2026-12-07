/* grasp_probe — the finger/grasp solver's own evidence, numeric and pictured.

   --check (the gate): analytic cases against grasp_solve_curl. A free hand must stay open; a hand resting
   on a sphere/cone must curl just enough to stop penetrating; a hand wrapping a sphere on its palm side
   must curl until contact; a finger over the torus hole must barely curl; a hand staged inside a collider
   must not wind up. Clearances are recomputed here from the solved curl with an independent FK copy, so
   the gate fails if the solver and the draw ever disagree about where the segments are.

   default: renders five stills (hand over faceted sphere, torus, cone, sphere, cube — the AutoPose
   teaser row) as PPMs grasp_<i>.ppm for the eye: fingers conforming, none through a surface. */
#include "toon_grasp.h"
#include "film_finish.h"

#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Probe fixtures, named once (values unchanged): the clearance pass tolerance, the
   stills' prop white and skin tone, and the default hand z behind each prop. */
#define GRASP_CL_TOL     (-0.0015f) /* clearance pass threshold (m of allowed penetration) */
#define PROBE_WHITE_R    232
#define PROBE_WHITE_G    232
#define PROBE_WHITE_B    234
#define PROBE_SKIN_R     214
#define PROBE_SKIN_G     172
#define PROBE_SKIN_B     140
#define PROBE_HAND_Z     (-0.44f)   /* default hand z behind the prop (cone apex differs) */

/* toon.c owns these two globals in every film host; the probe links the stage without toon.c's main. */
int g_labels;
int g_planar_shadow = 1;

/* independent FK copy of the draw matrices, for the checker's clearance recompute */
static void probe_mats(M4 handM, V3 knuckle, float thumb_yaw, float len_scale, float s, float curl,
                       M4 *seg1, M4 *seg2)
{
    M4 root = m4_mul(handM, m4_trs(knuckle, 0.0f, 1.0f));
    if (thumb_yaw != 0.0f) root = m4_mul(root, m4_trs(v3(0, 0, 0), thumb_yaw, 1.0f));
    M4 sc = m4_identity();
    sc.m[5] = len_scale;
    *seg1 = m4_mul(m4_mul(root, m4_rotx(curl)), sc);
    M4 at_joint = m4_mul(root, m4_mul(m4_rotx(curl),
                 m4_mul(m4_trs(v3(0, -GRASP_LEN1 * s * len_scale, 0), 0.0f, 1.0f),
                        m4_rotx(curl * GRASP_JOINT2_RATIO))));
    *seg2 = m4_mul(at_joint, sc);
}

static float probe_clearance(const GraspCollider *cols, int n, M4 handM, V3 knuckle, float yaw,
                             float ls, float s, float radius, float curl)
{
    M4 s1, s2;
    probe_mats(handM, knuckle, yaw, ls, s, curl, &s1, &s2);
    float best = 1e30f;
    static const float fr[5] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    for (int i = 0; i < 5; ++i) {
        V3 p1 = m4_point(s1, v3(0, -GRASP_LEN1 * s * fr[i], 0));
        V3 p2 = m4_point(s2, v3(0, -GRASP_LEN2 * s * fr[i], 0));
        for (int k = 0; k < n; ++k) {
            float d1 = grasp_sdf(&cols[k], p1) - radius;
            float d2 = grasp_sdf(&cols[k], p2) - radius;
            if (d1 < best) best = d1;
            if (d2 < best) best = d2;
        }
    }
    return best;
}

static int run_check(void)
{
    int fails = 0;
    M4 hand = m4_trs(v3(0, 1.0f, 0), 0.0f, 1.0f);          /* arm hanging: local -Y is world down */
    V3 kn = v3(-0.016f, -0.638f, 0.012f);                  /* middle-finger knuckle, s = 1 */
    float radius = 0.0135f;
    struct { const char *name; GraspCollider col; float min_curl, max_curl; int clearance_checked; } cases[] = {
        { "free hand stays open",   { GRASP_SPHERE, { 0, 0.10f, 0.35f }, { 0, 0, 0 }, 0.09f, 0, 0 }, 0.0f, 0.001f, 0 },
        { "rests on sphere",        { GRASP_SPHERE, { 0, 0.17f, 0.012f }, { 0, 0, 0 }, 0.10f, 0, 0 }, 0.03f, 9.0f, 1 },
        { "wraps sphere (palm)",    { GRASP_SPHERE, { 0, 0.28f, -0.125f }, { 0, 0, 0 }, 0.09f, 0, 0 }, 0.15f, 9.0f, 1 },
        { "rests on cone tip",      { GRASP_CONE,   { 0, 0.15f, 0.012f }, { 0, 0, 0 }, 0.10f, 0.16f, 0 }, 0.03f, 9.0f, 1 },
        { "torus hole: stays open", { GRASP_TORUS,  { 0, 0.24f, 0.012f }, { 0, 0, 0 }, 0.09f, 0.03f, 0 }, 0.0f, 0.05f, 1 },
        { "inside collider: still", { GRASP_SPHERE, { 0, 0.36f, 0.012f }, { 0, 0, 0 }, 0.15f, 0, 0 }, 0.0f, 0.001f, 0 },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        float curl = grasp_solve_curl(&cases[i].col, 1, hand, kn, 0.0f, 1.0f, radius);
        float cl = probe_clearance(&cases[i].col, 1, hand, kn, 0.0f, 1.0f, 1.0f, radius, curl);
        int ok = curl >= cases[i].min_curl && curl <= cases[i].max_curl
              && (!cases[i].clearance_checked || cl >= GRASP_CL_TOL);
        printf("%-26s curl %.3f  clearance %+.4f  %s\n", cases[i].name, (double)curl, (double)cl,
               ok ? "ok" : "FAIL");
        if (!ok) ++fails;
    }
    /* pose-intent cases (grasp_solve_curl_pose): free air curls to the intent; a wrap stops at the contact
       boundary the plain solver measured; a loose intent stays loose; a resting intent never penetrates */
    {
        float want_free = 0.7f * GRASP_POSE_CURL;
        float pf = grasp_solve_curl_pose(&cases[0].col, 1, hand, kn, 0.0f, 1.0f, radius, 0.7f);
        int okf = fabsf(pf - want_free) <= 0.04f;
        printf("%-26s intent 0.7 curl %.3f %s\n", "pose free air", (double)pf, okf ? "ok" : "FAIL");
        if (!okf) ++fails;
        float ccon = grasp_solve_curl(&cases[2].col, 1, hand, kn, 0.0f, 1.0f, radius);
        float pw = grasp_solve_curl_pose(&cases[2].col, 1, hand, kn, 0.0f, 1.0f, radius, 1.0f);
        float clw = probe_clearance(&cases[2].col, 1, hand, kn, 0.0f, 1.0f, 1.0f, radius, pw);
        int okw = pw <= ccon + 0.01f && clw >= GRASP_CL_TOL;
        printf("%-26s curl %.3f (contact %.3f) cl %+.4f %s\n", "pose wrap stops", (double)pw, (double)ccon,
               (double)clw, okw ? "ok" : "FAIL");
        if (!okw) ++fails;
        float pl = grasp_solve_curl_pose(&cases[2].col, 1, hand, kn, 0.0f, 1.0f, radius, 0.09f);
        int okl = pl <= 0.15f && pl > 0.05f;
        printf("%-26s curl %.3f %s\n", "pose loose hold", (double)pl, okl ? "ok" : "FAIL");
        if (!okl) ++fails;
        float pr = grasp_solve_curl_pose(&cases[1].col, 1, hand, kn, 0.0f, 1.0f, radius, 0.5f);
        float clr = probe_clearance(&cases[1].col, 1, hand, kn, 0.0f, 1.0f, 1.0f, radius, pr);
        int okr = pr >= 0.20f && clr >= GRASP_CL_TOL;
        printf("%-26s curl %.3f cl %+.4f %s\n", "pose rest intent", (double)pr, (double)clr, okr ? "ok" : "FAIL");
        if (!okr) ++fails;
    }
    /* negative control: the same sphere case with the hand lifted clear must relax to zero */
    M4 lifted = m4_trs(v3(0, 1.6f, 0), 0.0f, 1.0f);
    float c2 = grasp_solve_curl(&cases[1].col, 1, lifted, kn, 0.0f, 1.0f, radius);
    int ok2 = c2 < 0.001f;
    printf("%-26s curl %.3f  %s\n", "control: lifted hand", (double)c2, ok2 ? "ok" : "FAIL");
    if (!ok2) ++fails;
    printf("grasp_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "grasp_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * 3, fp);
    fclose(fp);
}

static int run_render(void)
{
    const int W = 560, H = 560;
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, W, H, 1)) { printf("grasp_probe: no frame\n"); return 1; }
    f.lights[0] = v3(0.45f, 0.75f, 0.55f);
    f.lint[0] = 1.25f;
    f.lcol[0] = v3(1, 1, 1);
    f.amb_sky = v3(0.35f, 0.38f, 0.42f);
    f.amb_ground = v3(0.30f, 0.27f, 0.24f);

    Mesh prox, dist, sleeve, mitt;
    grasp_build_segments(&prox, &dist, 1.0f, PROBE_SKIN_R, PROBE_SKIN_G, PROBE_SKIN_B);
    mesh_init(&sleeve);
    mk_rbox(&sleeve, v3(0, -0.25f, 0), v3(0.058f, 0.27f, 0.058f), 0.012f, 5, 62, 88, 150);
    mesh_init(&mitt);
    mk_rbox(&mitt, v3(0, -0.5692f, 0), v3(0.072f, 0.082f, 0.034f), 0.006f, 5, PROBE_SKIN_R, PROBE_SKIN_G, PROBE_SKIN_B);

    /* the primitive row, on a slab: faceted sphere, torus, cone, smooth sphere, cube */
    Mesh slab, props[5];
    mesh_init(&slab);
    mk_rbox(&slab, v3(0, 0.72f, 0), v3(1.15f, 0.08f, 0.34f), 0.01f, 4, 92, 96, 104);
    mesh_init(&props[0]); mk_sphere(&props[0], v3(-0.72f, 0.89f, 0), 0.09f, 7, 5, PROBE_WHITE_R, PROBE_WHITE_G, PROBE_WHITE_B);
    mesh_init(&props[1]); mk_torus(&props[1], v3(-0.36f, 0.845f, 0), 0.085f, 0.038f, 18, 9, PROBE_WHITE_R, PROBE_WHITE_G, PROBE_WHITE_B);
    mesh_init(&props[2]); mk_cone(&props[2], v3(0.0f, 0.80f, 0), 0.09f, 0.02f, 0.19f, 14, PROBE_WHITE_R, PROBE_WHITE_G, PROBE_WHITE_B);
    mesh_init(&props[3]); mk_sphere(&props[3], v3(0.36f, 0.89f, 0), 0.09f, 16, 11, PROBE_WHITE_R, PROBE_WHITE_G, PROBE_WHITE_B);
    mesh_init(&props[4]); mk_rbox(&props[4], v3(0.72f, 0.86f, 0), v3(0.06f, 0.06f, 0.06f), 0.008f, 3, PROBE_WHITE_R, PROBE_WHITE_G, PROBE_WHITE_B);
    GraspCollider cols[5] = {
        { GRASP_SPHERE, { -0.72f, 0.89f, 0 }, { 0, 0, 0 }, 0.09f, 0, 0 },
        { GRASP_TORUS,  { -0.36f, 0.845f, 0 }, { 0, 0, 0 }, 0.085f, 0.038f, 0 },
        { GRASP_CONE,   { 0.0f, 0.80f, 0 }, { 0, 0, 0 }, 0.09f, 0.19f, 0 },
        { GRASP_SPHERE, { 0.36f, 0.89f, 0 }, { 0, 0, 0 }, 0.09f, 0, 0 },
        { GRASP_BOX,    { 0.72f, 0.86f, 0 }, { 0.06f, 0.06f, 0.06f }, 0, 0, 0 },
    };
    static const float top_y[5] = { 0.98f, 0.883f, 0.99f, 0.98f, 0.92f };
    static const float px[5] = { -0.72f, -0.36f, 0.0f, 0.36f, 0.72f };
    /* hand z per prop: the cone narrows upward, so its hand sits behind the apex and the fingers,
       pointing down-forward, cross the cone body instead of passing in front of the tip */
    static const float pz[5] = { PROBE_HAND_Z, PROBE_HAND_Z, -0.51f, PROBE_HAND_Z, PROBE_HAND_Z };

    Cam cam = cam_make(v3(0, 1.18f, 1.55f), v3(0, 0.92f, 0), 42.0f, W, H);
    if (getenv("WU_GRASP_SIDE"))   /* profile view: the curl that reads as depth from the front reads here as bend */
        cam = cam_make(v3(1.75f, 1.02f, 0.62f), v3(0.36f, 0.93f, 0), 42.0f, W, H);
    FilmFinishReq req;
    memset(&req, 0, sizeof req);
    req.cam = &cam;
    req.fps = 30;

    for (int i = 0; i < 5; ++i) {
        frame_clear(&f, 0.16f, 0.17f, 0.19f);
        grasp_clear();
        grasp_add(&cols[i]);
        M4 id = m4_identity();
        draw_mesh_deferred(&f, &cam, &slab, id, 0);
        draw_mesh_deferred(&f, &cam, &props[i], id, 0);
        /* hand reaching down-front over the prop: knuckle lands ~45 mm over its top */
        M4 handM = m4_mul(m4_trs(v3(px[i], top_y[i] + 0.045f + 0.412f, pz[i]), 0.0f, 1.0f), m4_rotx(-0.85f));
        draw_mesh_deferred(&f, &cam, &sleeve, handM, 0);
        draw_mesh_deferred(&f, &cam, &mitt, handM, 0);
        grasp_draw_hand(&f, &cam, &prox, &dist, handM, 1, 1.0f, 0.0f);
        film_finish_frame(&f, &req);
        char path[64];
        snprintf(path, sizeof path, "grasp_%d.ppm", i);
        probe_write_ppm(&f, path);
        printf("wrote %s (prop %d)\n", path, i);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run_check();
    return run_render();
}
