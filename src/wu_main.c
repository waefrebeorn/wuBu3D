/* wu_main implementation. */
#define _POSIX_C_SOURCE 200809L

/* -std=c11 sets __STRICT_ANSI__, which hides Darwin's basic typedefs (u_int,
   u_char) from <sys/sysctl.h>'s includes; _DARWIN_C_SOURCE pulls them back. */
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

/* Demo defaults, named once (values unchanged): the film resolution fallback and the
   primitive figure's shirt/trouser colours. */
#define DEMO_W         540
#define DEMO_H         960
#define DEMO_MIN_DIM   16    /* env sizes below this fall back to the defaults */
#define ARM_R          0.085f /* demo figure limb capsules (both arms/legs) */
#define ARM_LEN        0.20f
#define ARM_SEG        12
#define ARM_RING       6
#define LEG_R          0.095f
#define LEG_LEN        0.30f
#define DEMO_CRIMSON_R 210   /* figure shirt (body + both sleeves) */
#define DEMO_CRIMSON_G 90
#define DEMO_CRIMSON_B 70
#define DEMO_NAVY_R    70    /* figure trousers (both legs) */
#define DEMO_NAVY_G    84
#define DEMO_NAVY_B    120
#include "wu_main.h"
#include "wu_post.h"      /* PostParams / post_defaults — the app configures the post chain itself */
#include "wu_lut.h"       /* Lut3D — the grade LUT the app applies */
#include "wu_ao.h"        /* AoParams / ao_pass — --ao=<strength> */
#include "wu_sky.h"       /* Sky / sky_apply — --sky=<strength> */

/* `--test` runs the suite. The prototype is here rather than the harness header: the application needs one symbol,
   and pulling wu_tests.h to get it dragged 49 engine headers into the shipping binary's translation unit. */
void test_all(void);
#include <stdio.h>
#include <string.h>
#include <time.h>
#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif
#include <pthread.h>


/* ---------------------------------------------------------------- demo render */

/* --ao=<strength> on the command line. Zero by default, so the demo's baseline image is exactly what it was
   before the AO module existed — the film's own gates hash that picture. */
static float g_demo_ao;

/* --sky=<strength>. Zero by default for the same reason the AO is: the demo's baseline image is a gate, and a new
   pass that is on by default silently moves the hash every other check is measured against. 1.0 replaces the clear
   colour with the sky itself. */
static float g_demo_sky;
static int   g_demo_threads = 0;   /* 0 = auto (wu_default_threads); --threads overrides */

/* Thread count is a property of the machine, not of the engine: the pool is
   grow-only and render_scene_mt splits the rows by thread count, so a fixed
   default is a guess. Measured on a 2-physical / 4-logical machine, 3 beats
   both 2 (leaves a core idle) and 4 (contends with hyperthread siblings) by
   a wide margin — 76 ms/frame vs 105 (2) and 91 (4) at 1280x720, 5 frames.
   Default is physical+1 clamped to logical; --threads still overrides, and
   the determinism gate holds at every count because rendering is independent
   of how the rows are divided. */
static int wu_logical_cpus(void)
{
#if defined(__APPLE__)
    int n = 0;
    size_t len = sizeof(n);
    if (sysctlbyname("hw.logicalcpu", &n, &len, NULL, 0) == 0 && n > 0) return n;
#elif defined(__linux__)
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (f) {
        int count = 0;
        char line[256];
        while (fgets(line, sizeof(line), f))
            if (strncmp(line, "processor", 9) == 0) count++;
        fclose(f);
        if (count > 0) return count;
    }
#endif
    return 1;
}

static int wu_physical_cpus(void)
{
#if defined(__APPLE__)
    int n = 0;
    size_t len = sizeof(n);
    if (sysctlbyname("hw.physicalcpu", &n, &len, NULL, 0) == 0 && n > 0) return n;
#elif defined(__linux__)
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (f) {
        int phys = -1, core = -1, count = 0, cap = 0, *pairs = NULL;
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (sscanf(line, "physical id : %d", &phys) == 1) {
                /* keep phys for the next core id */
            } else if (sscanf(line, "core id : %d", &core) == 1) {
                int dup = 0;
                for (int i = 0; i < count; i++)
                    if (pairs[2*i] == phys && pairs[2*i+1] == core) { dup = 1; break; }
                if (!dup) {
                    if (count == cap) {
                        int ncap = cap ? cap * 2 : 8;
                        int *np = realloc(pairs, (size_t)ncap * 2 * sizeof(int));
                        if (np) { pairs = np; cap = ncap; }
                    }
                    if (pairs) { pairs[2*count] = phys; pairs[2*count+1] = core; count++; }
                }
            }
        }
        fclose(f);
        free(pairs);
        if (count > 0) return count;
    }
#endif
    int l = wu_logical_cpus();
    return (l > 1) ? l / 2 : 1;   /* fallback: assume one thread per core */
}

static int wu_default_threads(void)
{
    int logical  = wu_logical_cpus();
    int physical = wu_physical_cpus();
    int t = physical + 1;         /* one helper above the physical cores */
    if (t > logical) t = logical;
    if (t < 1) t = 1;
    return t;
}

static int wu_resolve_threads(int requested)
{
    int t = (requested > 0) ? requested : wu_default_threads();
    if (t < 1) t = 1;
    if (t > 64) t = 64;
    g_demo_threads = t;
    if (getenv("WU_THREADS_INFO"))
        fprintf(stderr, "threads=%d (physical=%d logical=%d)\n", t, wu_physical_cpus(), wu_logical_cpus());
    return t;
}

/* Resolution is a runtime property of the engine, so the demo reads it from the environment instead of pinning it.
   The four-number doctrine applies to the engine's own demo: WU_W/WU_H lets anyone check a claim like "2160x3840"
   against the shipped binary without a rebuild. Defaults are the film resolution. */
static void demo_size(int *w, int *h)
{
    const char *ew = getenv("WU_W"), *eh = getenv("WU_H");
    *w = ew ? atoi(ew) : DEMO_W;
    *h = eh ? atoi(eh) : DEMO_H;
    if (*w < DEMO_MIN_DIM) *w = DEMO_W;
    if (*h < DEMO_MIN_DIM) *h = DEMO_H;
}

void render_demo(void)
{
    int W = DEMO_W, H = DEMO_H;
    demo_size(&W, &H);
    Frame f;
    if (!frame_alloc(&f, W, H, 1)) return;      /* deferred: the ink pass needs normals and depth */
    f.lights[0] = v3(2.2f, 4.0f, 2.4f); f.lint[0] = 26.0f;
    f.lights[1] = v3(-2.4f, 2.6f, 0.8f); f.lint[1] = 10.0f;
    f.fogd = 0.020f; f.fogh = 0.08f; f.fogc = v3(0.42f, 0.48f, 0.58f);

    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("root", v3(0, 0, 0));

    Node *floor_node = node_new("floor", v3(0, 0, 0));
    floor_node->has_mesh = 1;
    mk_box(&floor_node->mesh, v3(0, -0.05f, -4.0f), v3(6.0f, 0.05f, 10.0f), 96, 94, 100);
    node_add(s.root, floor_node);

    /* a character out of primitives: capsule limbs, sphere head, box body */
    Node *body = node_new("body", v3(0, 1.05f, -2.0f));
    body->has_mesh = 1;
    mk_box(&body->mesh, v3(0, 0, 0), v3(0.26f, 0.34f, 0.18f), DEMO_CRIMSON_R, DEMO_CRIMSON_G, DEMO_CRIMSON_B);
    node_add(s.root, body);

    Node *head = node_new("head", v3(0, 0.62f, 0));
    node_face(head, 0.30f, 0.36f, 0.32f);      /* eyes and mouth travel with the head */
    head->has_mesh = 1;
    mk_sphere(&head->mesh, v3(0, 0, 0), 0.30f, 18, 12, 238, 206, 176);
    node_add(body, head);

    const V3 arm_off = v3(0, -0.20f, 0); /* mirrored limbs share capsule params + offset */
    const V3 leg_off = v3(0, -0.28f, 0);
    Node *arm_l = node_new("arm_l", v3(-0.34f, 0.24f, 0));
    arm_l->has_mesh = 1;
    mk_capsule(&arm_l->mesh, arm_off, ARM_R, ARM_LEN, ARM_SEG, ARM_RING, DEMO_CRIMSON_R, DEMO_CRIMSON_G, DEMO_CRIMSON_B);
    node_add(body, arm_l);

    Node *arm_r = node_new("arm_r", v3(0.34f, 0.24f, 0));
    arm_r->has_mesh = 1;
    mk_capsule(&arm_r->mesh, arm_off, ARM_R, ARM_LEN, ARM_SEG, ARM_RING, DEMO_CRIMSON_R, DEMO_CRIMSON_G, DEMO_CRIMSON_B);
    node_add(body, arm_r);

    Node *leg = node_new("leg", v3(-0.12f, -0.34f, 0));
    leg->has_mesh = 1;
    mk_capsule(&leg->mesh, leg_off, LEG_R, LEG_LEN, ARM_SEG, ARM_RING, DEMO_NAVY_R, DEMO_NAVY_G, DEMO_NAVY_B);
    node_add(body, leg);
    Node *leg2 = node_new("leg2", v3(0.12f, -0.34f, 0));
    leg2->has_mesh = 1;
    mk_capsule(&leg2->mesh, leg_off, LEG_R, LEG_LEN, ARM_SEG, ARM_RING, DEMO_NAVY_R, DEMO_NAVY_G, DEMO_NAVY_B);
    node_add(body, leg2);

    /* props that exercise the rest of the primitive set */
    Node *vase = node_new("vase", v3(-1.25f, 0, -2.9f));
    vase->has_mesh = 1;
    float prof[10] = {0.0f, 0.0f, 0.20f, 0.04f, 0.14f, 0.36f, 0.22f, 0.52f, 0.17f, 0.62f};
    mk_lathe(&vase->mesh, v3(0, 0, 0), prof, 5, 16, 176, 176, 186);
    node_add(s.root, vase);

    Node *ring = node_new("ring", v3(1.35f, 0.42f, -3.4f));
    ring->has_mesh = 1;
    ring->rot_y = 0.6f;
    mk_torus(&ring->mesh, v3(0, 0, 0), 0.28f, 0.075f, 18, 10, 220, 186, 96);
    node_add(s.root, ring);

    Node *cone = node_new("cone", v3(1.15f, 0, -1.6f));
    cone->has_mesh = 1;
    mk_cone(&cone->mesh, v3(0, 0.22f, 0), 0.22f, 0.02f, 0.22f, 16, 120, 190, 150);
    node_add(s.root, cone);

    scene_update(&s);
    Cam cam = cam_make(v3(0.15f, 1.30f, 2.65f), v3(0.0f, 0.95f, -2.4f), 46.0f, W, H);
    render_scene_mt(&f, &cam, &s, wu_resolve_threads(g_demo_threads), 1);

    /* The sky body goes on first, right after shading: it fills exactly the pixels no geometry reached, and the ink
       pass, the grade and the LUT then treat it like any other surface. Applied after them it would be the one part of
       the picture that did not receive the film's look. */
    if (g_demo_sky > 0.0f) {
        Sky sky;
        sky_default(&sky);
        sky.strength = g_demo_sky;
        SkyStats ss;
        int filled = sky_apply(&f, &cam, &sky, &ss);
        printf("sky: %d background px of %d filled (%ld covered left alone), disc %ld px, mean level %.1f\n",
               filled, W * H, ss.covered, ss.disc, ss.pixels ? ss.lum_sum / (double)ss.pixels : 0.0);
    }

    /* ink runs BEFORE the type: every glyph edge is a silhouette against the background, so the outline
       pass was darkening the sign it was supposed to frame (7023 ink px, and the text read olive). */
    int inked = ink_pass(&f, 0.02f, 0.86f, 0.70f);

    /* Occlusion before the post stack: bloom and the grade read the shaded surface, and an occlusion term
       applied after them would have to be un-graded first. Radius 0.55 m is the character's shoulder — the
       scale at which a body darkens the floor it stands on. */
    if (g_demo_ao > 0.0f) {
        AoParams ao = {0.55f, g_demo_ao, 16};
        AoStats as;
        int n = ao_pass(&f, &cam, &ao, &as);
        if (n > 0)
            printf("ao: %d px, %ld darkened, mean occlusion %.3f\n", n, as.darkened,
                   as.pixels ? as.occ_sum / (double)as.pixels : 0.0);
    }

    /* a shop sign, in world, the way these films tell their story */
    /* The post stack runs on the graded image: bloom picks the sign's highlights off the wall, a light
       vignette holds the eye in the middle, and grain keeps the flat areas from looking like plastic. */
    {
        PostParams post;
        post_defaults(&post);
        post.tonemap = 0;            /* already display-referred after the grade: no second curve */
        post.bloom_threshold = 0.55f;
        post.bloom_strength = 0.55f;
        post.bloom_radius = 6;
        post.vignette = 0.35f;
        post.grain = 0.02f;
        post.seed = 11;
        post_frame(&f, post);
    }

    /* mood first, then type: a grade applied after the sign turned cream vinyl into dark blue and
       made it unreadable in the rain. Everything painted runs after the grade. */
    grade_pass(&f, grade_night());

    /* The grade is a preset; the look is a lattice. Built here rather than shipped as data so the whole
       path (curve -> lattice -> trilinear sample -> 8-bit) is exercised by the demo, not just the tests. */
    Lut3D look;
    if (lut_alloc(&look, 9) == 0) {
        lut_from_curve(&look, 0.18f, 0.01f, 1.05f);
        lut_apply_frame(&look, &f, 0.55f);
        lut_free(&look);
    }
    uint8_t sign_col[3] = {252, 246, 226};
    draw_text3d(&f, &cam, "DRINK MORE MILK", v3(0.0f, 2.42f, -4.6f), 0.030f, sign_col, 0);
    /* Shallow focus on the character: the wall behind and the ground in front fall away, which is the
       whole look of both reference films. Applied before the caption so the type stays crisp. */
    DofParams shot = {4.6f, 2.2f, 7.0f, 3};
    dof_pass(&f, shot);

    uint8_t cap_col[3] = {255, 255, 255}, cap_out[3] = {12, 10, 14};
    draw_caption_o(&f, "FORTY YEARS", 0.045f, 4.0f, cap_col, cap_out, 2);
    write_ppm("/tmp/wu3d.ppm", &f);
    printf("wrote /tmp/wu3d.ppm (%dx%d, %d ink px)\n", W, H, inked);
    frame_release(&f);
    node_free(s.root);
}

#ifndef WU3D_NO_MAIN
int main(int argc, char **argv)
{
    int bench_frames = 0;
    for (int i = 1; i < argc; ++i)
        if (strcmp(argv[i], "--bench") == 0) bench_frames = (i + 1 < argc) ? atoi(argv[i + 1]) : 10;
    int threads = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) threads = atoi(argv[i + 1]);
        if (strcmp(argv[i], "--ao") == 0 && i + 1 < argc) g_demo_ao = (float)atof(argv[i + 1]);
        if (strncmp(argv[i], "--ao=", 5) == 0) g_demo_ao = (float)atof(argv[i] + 5);
        if (strcmp(argv[i], "--sky") == 0) g_demo_sky = 1.0f;
        if (strncmp(argv[i], "--sky=", 6) == 0) g_demo_sky = (float)atof(argv[i] + 6);
    }
    threads = wu_resolve_threads(threads);
    if (bench_frames > 0) {
        run_bench(bench_frames, threads);
        printf("\n%d passed, %d failed\n", g_pass, g_fail);
        return g_fail ? 1 : 0;
    }
    if (!(argc > 1 && strcmp(argv[1], "--no-test") == 0)) test_all();
    render_demo();
    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
#endif  /* WU3D_NO_MAIN */
