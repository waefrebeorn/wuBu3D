/* keyboard_probe — the giant keyboard's own evidence: layout geometry and platform stills.

   --check (the gate): the key field's real extents from the built mesh — a 15u row at 5x pitch, six
   rows deep, keycap tops at KB_TOP_Y, and the spacebar centred on its 6.25u slot. A layout edit that
   breaks the ANSI sums (an overlapping row, a misplaced spacebar) fails here before a frame is cast.

   default: three stills — the board top-down three-quarter, the dog standing on the spacebar at
   KB_TOP_Y (the platform proof: paws on keycaps, board at true scale under a 0.45 m dog), and the
   spacebar dipped under press from a low front angle. */
#include "film_keyboard.h"
#define KB_INF 1e30f
#include "film_dog.h"

#include "../src/wu_camera.h"
#include "../src/wu_mesh.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* toon.c owns these two globals in every film host; the probe links the stage without toon.c's main. */
int g_labels;
int g_planar_shadow = 1;

static void bbox(const Mesh *m, V3 *mn, V3 *mx)
{
    mn->x = mn->y = mn->z = KB_INF;
    mx->x = mx->y = mx->z = -KB_INF;
    for (int i = 0; i < m->n; ++i)
        for (int k = 0; k < 4; ++k) {
            V3 v = (*mesh_at(m, i)).v[k];
            if (v.x < mn->x) mn->x = v.x;
            if (v.y < mn->y) mn->y = v.y;
            if (v.z < mn->z) mn->z = v.z;
            if (v.x > mx->x) mx->x = v.x;
            if (v.y > mx->y) mx->y = v.y;
            if (v.z > mx->z) mx->z = v.z;
        }
}

static int run_check(void)
{
    Keyboard *kb = keyboard_new();
    if (!kb) { printf("keyboard_gate: FAIL (no keyboard)\n"); return 1; }
    int fails = 0;
    V3 mn, mx;
    bbox(&kb->keys, &mn, &mx);
    float xspan = mx.x - mn.x, zspan = mx.z - mn.z;
    int ok1 = xspan > 1.40f && xspan < 1.44f;   /* 14u of centres (1.33) + one cap width (0.087) */
    printf("keys xspan %.3f (15u row) %s\n", (double)xspan, ok1 ? "ok" : "FAIL");
    if (!ok1) ++fails;
    int ok2 = zspan > 0.54f && zspan < 0.58f;
    printf("keys zspan %.3f (6 rows) %s\n", (double)zspan, ok2 ? "ok" : "FAIL");
    if (!ok2) ++fails;
    int ok3 = fabsf(mx.y - KB_TOP_Y) <= 0.003f;
    printf("keycap top %.4f (KB_TOP_Y %.3f) %s\n", (double)mx.y, (double)KB_TOP_Y, ok3 ? "ok" : "FAIL");
    if (!ok3) ++fails;
    V3 smn, smx;
    bbox(&kb->space, &smn, &smx);
    float sxspan = smx.x - smn.x, scx = (smn.x + smx.x) * 0.5f;
    int ok4 = sxspan > 0.52f && sxspan < 0.57f && fabsf(scx + 0.059f) <= 0.01f;
    printf("spacebar span %.3f centre %.3f %s\n", (double)sxspan, (double)scx, ok4 ? "ok" : "FAIL");
    if (!ok4) ++fails;
    int ok5 = kb->keys.n > 3000 && kb->space.n < kb->keys.n / 20;
    printf("quads keys %d space %d %s\n", kb->keys.n, kb->space.n, ok5 ? "ok" : "FAIL");
    if (!ok5) ++fails;
    keyboard_free(kb);
    printf("keyboard_gate: %s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}

static void probe_write_ppm(const Frame *f, const char *path)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { fprintf(stderr, "keyboard_probe: cannot write %s\n", path); return; }
    fprintf(fp, "P6\n%d %d\n255\n", f->w, f->h);
    fwrite(f->rgb, 1, (size_t)f->w * (size_t)f->h * 3, fp);
    fclose(fp);
}

static int run_render(void)
{
    const int W = 640, H = 480;
    Frame f;
    memset(&f, 0, sizeof f);
    if (!frame_alloc(&f, W, H, 1)) { printf("keyboard_probe: no frame\n"); return 1; }
    f.lights[0] = v3(0.45f, 0.75f, 0.55f);
    f.lint[0] = 1.25f;
    f.lcol[0] = v3(1, 1, 1);
    f.amb_sky = v3(0.35f, 0.38f, 0.42f);
    f.amb_ground = v3(0.30f, 0.27f, 0.24f);

    Keyboard *kb = keyboard_new();
    uint8_t coat[3] = { 228, 216, 190 };
    Dog *dog = dog_new(coat);
    if (!kb || !dog) { printf("keyboard_probe: build failed\n"); return 1; }
    Mesh ground;
    mesh_init(&ground);
    mk_rbox(&ground, v3(0, -0.03f, 0), v3(2.2f, 0.03f, 1.4f), 0.01f, 3, 128, 124, 118);

    typedef struct { const char *name; V3 eye, tgt; float tilt, press; int with_dog; } Shot;
    Shot shots[3] = {
        { "kb_top", { 1.15f, 1.35f, 1.95f }, { 0, 0.05f, 0 }, 6.0f, 0.0f, 0 },
        { "kb_dog", { 1.05f, 0.85f, 2.05f }, { 0, 0.30f, 0.05f }, 0.0f, 0.55f, 1 },
        { "kb_press", { 0.55f, 0.38f, 1.85f }, { 0, 0.06f, 0.15f }, 6.0f, 1.0f, 0 },
    };
    DogPose dp;
    memset(&dp, 0, sizeof dp);
    dp.breathe = 1.0f;
    dp.phase = 0.6f;
    dp.wag = 0.5f;
    for (int i = 0; i < 3; ++i) {
        frame_clear(&f, 0.70f, 0.74f, 0.76f);
        Cam cam = cam_make(shots[i].eye, shots[i].tgt, 40.0f, W, H);
        M4 id = m4_identity();
        draw_mesh_deferred(&f, &cam, &ground, id, 0);
        keyboard_draw(&f, &cam, kb, v3(0, 0, 0), -8.0f, shots[i].tilt, shots[i].press);
        if (shots[i].with_dog) {
            /* standing on the spacebar: ground point at KB_TOP_Y over the spacebar's centre */
            float cz = 2.5f * KB_PITCH;
            dog_draw(&f, &cam, dog, v3(-0.059f, KB_TOP_Y - 0.012f * shots[i].press, cz), 168.0f, &dp);
        }
        shade_pass(&f, &cam);
        char path[64];
        snprintf(path, sizeof path, "%s.ppm", shots[i].name);
        probe_write_ppm(&f, path);
        printf("wrote %s\n", path);
    }
    keyboard_free(kb);
    dog_free(dog);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--check") == 0) return run_check();
    return run_render();
}
