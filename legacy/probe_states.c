/* probe_states.c — attack the changes themselves, not the features they added.

   Each block prints what the change now does to a case the change was not designed for. Run this before
   claiming anything is done: a green suite says the tests pass, not that the engine still works.

   A. backface culling vs two-sided geometry (cards, leaves, decals, 2.5D layers)
   B. shadow map: geometry straddling the light's near plane, and geometry outside its frustum
   C. node_add appending instead of prepending: cost of building a wide scene
   D. deferred G-buffer memory at production resolutions
*/
#define WU3D_NO_MAIN
#include "wu_logic.h"

static int count_covered(Frame *f)
{
    int n = 0;
    for (int i = 0; i < f->w * f->h; ++i) n += f->zb[i] < 1e30f;
    return n;
}

static void probe_card(void)
{
    const int W = 160, H = 160;
    Frame f;
    if (!frame_alloc(&f, W, H, 1)) return;
    f.lights[0] = v3(0, 2, 3); f.lint[0] = 20.0f;
    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("r", v3(0, 0, 0));
    Node *card = node_new("card", v3(0, 0, -3));
    card->has_mesh = 1;
    /* a card wound so its normal points AWAY from the camera: the back of a leaf, a decal, a painted
       backdrop. Cartoons are full of these. */
    V3 a = v3(-1, -1, 0), b = v3(1, -1, 0), c = v3(1, 1, 0), d = v3(-1, 1, 0);
    V3 back = v3(0, 0, -1);
    mesh_push(&card->mesh, quad_make(a, b, c, d, back, 220, 120, 60));
    node_add(s.root, card);
    scene_update(&s);
    Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, W, H);
    render_scene_mt(&f, &cam, &s, 1, 1);
    printf("A1 one-sided card facing away: %d px (0 is CORRECT — the cull works)\n", count_covered(&f));
    card->two_sided = 1;
    render_scene_mt(&f, &cam, &s, 1, 1);
    printf("A2 two-sided card facing away: %d px (0 would be the regression)\n", count_covered(&f));
    printf("A  tris_culled: %ld\n", f.tris_culled);
    frame_release(&f);
    node_free(s.root);
}

static void probe_shadow_edges(void)
{
    const int W = 120, H = 120;
    Frame f;
    if (!frame_alloc(&f, W, H, 1)) return;
    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("r", v3(0, 0, 0));
    Node *floor_n = node_new("floor", v3(0, 0, 0));
    floor_n->has_mesh = 1;
    mk_box(&floor_n->mesh, v3(0, -0.05f, 0), v3(3.0f, 0.05f, 3.0f), 200, 200, 200);
    node_add(s.root, floor_n);
    Node *ball = node_new("ball", v3(0, 0.5f, 0));
    ball->has_mesh = 1;
    mk_sphere(&ball->mesh, v3(0, 0, 0), 0.5f, 16, 12, 200, 60, 60);
    node_add(s.root, ball);
    scene_update(&s);

    /* light 0.6 above the ball: the ball straddles a tight light cone, and half of it sits behind the
       light's near plane, which is where shadow_raster_tri gives up */
    V3 light = v3(0.0f, 1.1f, 0.0f);
    int written = shadow_build(&f, &s, light, v3(0, 0, 0), 256, 80.0f, 0.02f);
    int empty = 0;
    for (int i = 0; i < 256 * 256; ++i) empty += f.smap[i] >= 1e30f;
    printf("B  light 1.1 above floor: %d texels written, %d empty\n", written, empty);
    frame_release(&f);
    node_free(s.root);
}

static void probe_node_add(void)
{
    Node *root = node_new("root", v3(0, 0, 0));
    double t0 = now_ms();
    for (int i = 0; i < 5000; ++i) {
        char nm[24];
        snprintf(nm, sizeof(nm), "n%d", i);
        node_add(root, node_new(nm, v3((float)i, 0, 0)));
    }
    printf("C  5000 children appended in %.1f ms\n", now_ms() - t0);
    node_free(root);
}

static void probe_memory(void)
{
    const int sizes[3][2] = {{540, 960}, {1080, 1920}, {2160, 3840}};
    for (int k = 0; k < 3; ++k) {
        size_t px = (size_t)sizes[k][0] * sizes[k][1];
        size_t bytes = px * (3 + 4 + 3 + 12 + 12);       /* rgb, zb, alb, gnrm, gwp */
        printf("D  %4dx%-4d deferred: %.1f MB\n", sizes[k][0], sizes[k][1], (double)bytes / 1048576.0);
    }
}

static void probe_memory_guard(void)
{
    Frame big;
    int ok = frame_alloc(&big, 5000, 5000, 1);      /* ~1.2 GB deferred */
    printf("E  5000x5000 deferred alloc: %s\n", ok ? "ALLOWED (guard failed)" : "refused (guard works)");
    if (ok) frame_release(&big);
}

int main(void)
{
    exp_lut_init();
    probe_card();
    probe_shadow_edges();
    probe_node_add();
    probe_memory();
    probe_memory_guard();
    return 0;
}
