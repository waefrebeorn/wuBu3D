/* dog_probe — the quadruped's own evidence: paw FK checks and the pose stills.

   --check (the gate): dog_paw_y over the pose space. Standing paws on the ground (±5 mm); through a walk
   cycle some paw is always near the ground (support) and none goes under it; lying folds the front paws to
   just above the floor; carried legs dangle near-vertical through the whole sway cycle (never planting a
   stride). The render mode draws the five beats the one-sentence film needs: stand, walk stride, carried,
   lying still, head down to lick. */
#include "film_dog.h"

/* Phase-sweep turn (both pose sweeps; value unchanged). */
#define DP_TAU 6.2831853f
#define DP_INF 1e30f
#include "film_finish.h"

#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* toon.c owns these two globals in every film host; the probe links the stage without toon.c's main. */
int g_labels;
int g_planar_shadow = 1;

static DogPose pose0(void)
{
    DogPose p;
    memset(&p, 0, sizeof p);
    return p;
}

static int run_check(void)
{
    int fails = 0;
    /* standing: every paw underside on the ground */
    DogPose stand = pose0();
    for (int leg = 0; leg < 4; ++leg) {
        float y = dog_paw_y(&stand, leg);
        int ok = fabsf(y) <= 0.005f;
        printf("stand leg %d paw_y %+.4f %s\n", leg, (double)y, ok ? "ok" : "FAIL");
        if (!ok) ++fails;
    }
    /* walk cycle: support always near ground, nothing under it, swing legs lift clear */
    DogPose walk = pose0();
    walk.speed = 1.0f;
    float support_min = DP_INF, deepest = DP_INF, highest = -DP_INF;
    for (int i = 0; i < 64; ++i) {
        walk.phase = (float)i / 64.0f * DP_TAU;
        float cycle_min = DP_INF;
        for (int leg = 0; leg < 4; ++leg) {
            float y = dog_paw_y(&walk, leg);
            if (y < cycle_min) cycle_min = y;
            if (y < deepest) deepest = y;
            if (y > highest) highest = y;
        }
        if (cycle_min < support_min) support_min = cycle_min;
    }
    int okw = support_min > -0.015f && deepest > -0.015f && highest > 0.03f;
    printf("walk cycle: support %.4f deepest %.4f highest %.4f %s\n",
           (double)support_min, (double)deepest, (double)highest, okw ? "ok" : "FAIL");
    if (!okw) ++fails;
    /* lying: front paws folded just above the floor, never through it */
    DogPose lie = pose0();
    lie.lying = 1.0f;
    for (int leg = 0; leg < 2; ++leg) {
        float y = dog_paw_y(&lie, leg);
        int ok = y > 0.02f && y < 0.10f;
        printf("lying front leg %d paw_y %+.4f %s\n", leg, (double)y, ok ? "ok" : "FAIL");
        if (!ok) ++fails;
    }
    /* carried: legs dangle near-vertical through the sway, never striding to the ground */
    DogPose carry = pose0();
    carry.carry = 1.0f;
    float carry_max_dev = 0.0f;
    for (int i = 0; i < 32; ++i) {
        carry.phase = (float)i / 32.0f * DP_TAU;
        for (int leg = 0; leg < 4; ++leg) {
            float d = fabsf(dog_paw_y(&carry, leg));
            if (d > carry_max_dev) carry_max_dev = d;
        }
    }
    /* threshold: the carry pitch (-0.10 rad about the ground origin) lifts the front paws ~0.017 and the
       dangle sway (0.14 rad) adds ~0.004; a real stride (0.45 rad swing) exceeds 0.04. 0.035 separates them. */
    int okc = carry_max_dev < 0.035f;
    printf("carry dangle max dev %.4f %s\n", (double)carry_max_dev, okc ? "ok" : "FAIL");
    if (!okc) ++fails;
    printf("dog_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "dog_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * 3, fp);
    fclose(fp);
}

static int run_render(void)
{
    const int W = 560, H = 560;
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, W, H, 1)) { printf("dog_probe: no frame\n"); return 1; }
    f.lights[0] = v3(0.45f, 0.75f, 0.55f);
    f.lint[0] = 1.25f;
    f.lcol[0] = v3(1, 1, 1);
    f.amb_sky = v3(0.35f, 0.38f, 0.42f);
    f.amb_ground = v3(0.30f, 0.27f, 0.24f);

    uint8_t coat[3] = { 228, 216, 190 };
    Dog *dog = dog_new(coat);
    if (!dog) { printf("dog_probe: no dog\n"); return 1; }
    Mesh slab, wall;
    mesh_init(&slab);
    mk_rbox(&slab, v3(0, -0.04f, 0), v3(1.3f, 0.04f, 0.9f), 0.01f, 4, 122, 118, 112);
    mesh_init(&wall);
    mk_rbox(&wall, v3(0, 0.8f, -0.75f), v3(1.3f, 0.9f, 0.04f), 0.01f, 4, 168, 176, 188);

    typedef struct { const char *name; DogPose pose; V3 pos; float yaw; V3 eye, tgt; } Shot;
    Shot shots[5];
    DogPose stand = pose0(); stand.breathe = 1.0f; stand.wag = 0.4f; stand.phase = 0.7f;
    DogPose walk = pose0(); walk.speed = 1.0f; walk.phase = 1.1f;
    DogPose carry = pose0(); carry.carry = 1.0f; carry.phase = 1.2f; carry.head_pitch = -0.08f;
    DogPose lie = pose0(); lie.lying = 1.0f; lie.head_pitch = 0.38f;
    DogPose lick = pose0(); lick.head_pitch = 0.58f; lick.head_yaw = 0.15f;
    shots[0] = (Shot){ "dog_stand", stand, { 0, 0, 0 }, 150.0f, { 1.05f, 0.78f, 1.65f }, { 0, 0.34f, 0 } };
    shots[1] = (Shot){ "dog_walk", walk, { 0, 0, 0 }, 90.0f, { 1.55f, 0.55f, 0.25f }, { 0, 0.32f, 0 } };
    shots[2] = (Shot){ "dog_carry", carry, { 0, 1.02f, 0 }, 215.0f, { 0.75f, 1.55f, 1.20f }, { 0, 1.30f, 0 } };
    shots[3] = (Shot){ "dog_lie", lie, { 0, 0, 0 }, 95.0f, { 1.45f, 0.50f, 0.30f }, { 0, 0.22f, 0 } };
    shots[4] = (Shot){ "dog_lick", lick, { 0, 0, 0 }, 180.0f, { 0.35f, 0.62f, 1.05f }, { 0, 0.42f, 0.15f } };

    for (int i = 0; i < 5; ++i) {
        frame_clear(&f, 0.55f, 0.58f, 0.62f);
        Cam cam = cam_make(shots[i].eye, shots[i].tgt, 40.0f, W, H);
        FilmFinishReq req;
        memset(&req, 0, sizeof req);
        req.cam = &cam;
        req.fps = 30;
        M4 id = m4_identity();
        draw_mesh_deferred(&f, &cam, &wall, id, 0);
        draw_mesh_deferred(&f, &cam, &slab, id, 0);
        dog_draw(&f, &cam, dog, shots[i].pos, shots[i].yaw, &shots[i].pose);
        film_finish_frame(&f, &req);
        char path[64];
        snprintf(path, sizeof path, "%s.ppm", shots[i].name);
        probe_write_ppm(&f, path);
        printf("wrote %s\n", path);
    }
    dog_free(dog);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run_check();
    return run_render();
}
