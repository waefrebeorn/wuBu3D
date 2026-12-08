/* planar_probe -- route-C planar reflection spike (docs/research/PLANAR_REFLECTION.md).
 *
 * Renders a floor plane with a red box standing on it, shades normally, then for
 * floor pixels reflects the view ray about the floor normal and analytic-raycasts
 * the box list. Corridor test: the red reflection must appear in the floor,
 * geometrically under the box -- and nowhere else.
 *
 * Env: WU_PLANAR_STRENGTH (0..1, default 0.85), WU_PLANAR_RIPPLE (0 off, default 0)
 * Output: binary PPM to stdout path argv[1]. Control: strength 0 = plain floor.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/wu_frame.h"
#include "../src/wu_mesh.h"
#include "../src/wu_scene.h"
#include "../src/wu_camera.h"
#include "../src/wu_render.h"
#include "../src/wu_shade.h"
#include "../src/wu_f16.h"

typedef struct { V3 lo, hi; float col[3]; } PAABB;

static int ray_aabb(V3 o, V3 d, const PAABB *b, float *t_out)
{
    float tmin = 0.0f, tmax = 1e30f;
    const float oo[3] = { o.x, o.y, o.z }, dd[3] = { d.x, d.y, d.z };
    const float lo[3] = { b->lo.x, b->lo.y, b->lo.z }, hi[3] = { b->hi.x, b->hi.y, b->hi.z };
    for (int k = 0; k < 3; ++k) {
        if (fabsf(dd[k]) < 1e-12f) { if (oo[k] < lo[k] || oo[k] > hi[k]) return 0; continue; }
        float t1 = (lo[k] - oo[k]) / dd[k], t2 = (hi[k] - oo[k]) / dd[k];
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return 0;
    }
    *t_out = tmin;
    return 1;
}

int main(int argc, char **argv)
{
    const char *out_path = argc > 1 ? argv[1] : "/tmp/wu/planar_probe.ppm";
    const int w = 320, h = 320;
    Frame f;
    if (!frame_alloc(&f, w, h, 1)) { fprintf(stderr, "alloc fail\n"); return 1; }
    Scene s;
    memset(&s, 0, sizeof(s));
    s.root = node_new("r", v3(0, 0, 0));
    /* floor: big quad at y=0 */
    Node *floor = node_new("floor", v3(0, 0, 0));
    floor->has_mesh = 1;
    mesh_push(&floor->mesh, quad_make(v3(-8, 0, -10), v3(8, 0, -10), v3(8, 0, 6), v3(-8, 0, 6),
                                      v3(0, 1, 0), 150, 140, 120));
    node_add(s.root, floor);
    /* pillar box standing on the floor (the thing to be reflected) */
    Node *box = node_new("box", v3(0.5f, 0, -3));
    box->has_mesh = 1;
    mk_box(&box->mesh, v3(0, 1.0f, 0), v3(0.45f, 1.0f, 0.45f), 220, 40, 30);
    node_add(s.root, box);
    scene_update(&s);
    f.lights[0] = v3(3, 5, 2); f.lint[0] = 30.0f;
    f.amb_sky = v3(0.25f, 0.25f, 0.28f);
    f.amb_ground = v3(0.2f, 0.18f, 0.15f);
    Cam cam = cam_make(v3(0, 2.2f, 3.5f), v3(0.3f, 0.6f, -3), 55.0f, w, h);
    render_scene_mt(&f, &cam, &s, 1, 0);
    shade_pass(&f, &cam);

    /* reflection pass over floor pixels */
    const float strength = getenv("WU_PLANAR_STRENGTH") ? atof(getenv("WU_PLANAR_STRENGTH")) : 0.85f;
    const float ripple = getenv("WU_PLANAR_RIPPLE") ? atof(getenv("WU_PLANAR_RIPPLE")) : 0.0f;
    PAABB boxes[] = {
        { v3(0.5f - 0.45f, 0, -3.45f), v3(0.5f + 0.45f, 2.0f, -2.55f), { 220, 40, 30 } },
    };
    long refl_px = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            if (f.zb[i] >= 1e29f) continue;
            V3 n = v3(wu_f16_decode(f.gnrm[i * 3]), wu_f16_decode(f.gnrm[i * 3 + 1]), wu_f16_decode(f.gnrm[i * 3 + 2]));
            if (n.y < 0.9f) continue;                       /* floor only */
            V3 P = v3(f.gwp[i * 3], f.gwp[i * 3 + 1], f.gwp[i * 3 + 2]);
            if (P.y > 0.05f || P.y < -0.05f) continue;      /* on the plane */
            V3 vd = vnorm(vsub(P, cam.eye));
            V3 nn = n;
            if (ripple > 0.0f) {
                float ph = 6.28318f * (P.x * 1.7f + P.z * 2.3f);
                nn = vnorm(v3(n.x + sinf(ph) * ripple, 1.0f, n.z + cosf(ph * 1.3f) * ripple));
            }
            V3 rd = vsub(vd, vmul(nn, 2.0f * vdot(vd, nn)));
            if (rd.y <= 0.001f) continue;
            V3 o = vadd(P, vmul(rd, 0.002f));
            float best_t = 1e30f;
            const PAABB *best = NULL;
            for (size_t bi = 0; bi < sizeof(boxes) / sizeof(boxes[0]); ++bi) {
                float t;
                if (ray_aabb(o, rd, &boxes[bi], &t) && t < best_t) { best_t = t; best = &boxes[bi]; }
            }
            if (!best) continue;
            const float fade = 1.0f / (1.0f + best_t * 0.12f);
            const float m = strength * fade;
            for (int k = 0; k < 3; ++k) {
                float cur = f.rgb[i * 3 + k];
                float want = best->col[k] * 0.9f;
                float nv = cur + (want - cur) * m;
                f.rgb[i * 3 + k] = (uint8_t)(nv < 0 ? 0 : (nv > 255 ? 255 : nv + 0.5f));
            }
            refl_px++;
        }
    fprintf(stderr, "planar_probe: %ld reflection px (strength %.2f)\n", refl_px, (double)strength);

    FILE *fp = fopen(out_path, "wb");
    if (!fp) { fprintf(stderr, "cannot open %s\n", out_path); return 1; }
    fprintf(fp, "P6\n%d %d\n255\n", w, h);
    fwrite(f.rgb, 1, (size_t)w * h * 3, fp);
    fclose(fp);
    return 0;
}
