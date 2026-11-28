/* probe_ink_shadow4 - a black CUBE in a shadow. A sphere's 18-degree segments never trip the normal
   test, so its ink only lands on the silhouette where the rim term has already lifted the value. A
   cube's 90-degree edges put ink in the middle of a face, where a black surface really is 0. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "wu_frame.h"
#include "wu_scene.h"
#include "wu_camera.h"
#include "wu_shadow.h"
#include "wu_shade.h"
#include "wu_ink.h"
#include "wu_render.h"
int frame_alloc(Frame *, int, int, int);
void frame_release(Frame *);
void render_scene_mt(Frame *, Cam *, Scene *, int, int);
static double lum(int r,int g,int b){return 0.2126*r+0.7152*g+0.0722*b;}

int main(void)
{
    exp_lut_init();
    int w = 320, h = 320;
    Frame f;
    if (!frame_alloc(&f, w, h, 1)) return 1;
    f.lights[0] = v3(0.0f, 4.0f, 0.6f); f.lint[0] = 18.0f;
    Scene s; memset(&s, 0, sizeof(s));
    s.root = node_new("r", v3(0,0,0));
    Node *fl = node_new("floor", v3(0,0,0)); fl->has_mesh = 1;
    mk_box(&fl->mesh, v3(0,-0.05f,0), v3(2.5f,0.05f,2.5f), 40,40,40);
    node_add(s.root, fl);
    Node *cube = node_new("cube", v3(0,0.6f,0)); cube->has_mesh = 1;
    mk_box(&cube->mesh, v3(0,0,0), v3(0.55f,0.6f,0.55f), 0,0,0);
    node_add(s.root, cube);
    scene_update(&s);
    shadow_build(&f, &s, f.lights[0], v3(0,0,0), 256, 80.0f, 0.02f);
    f.shadow.pcf = 9;
    Cam cam = cam_make(v3(0.0f,2.2f,3.4f), v3(0,0.3f,0), 50.0f, w, h);
    render_scene_mt(&f, &cam, &s, 1, 1);
    size_t n = (size_t)w*h;
    unsigned char *base = (unsigned char *)malloc(n*3);
    memcpy(base, f.rgb, n*3);
    float *sh = (float *)malloc(n*sizeof(float));
    for (size_t i=0;i<n;++i) sh[i] = f.zb[i]<1e30f ? shadow_at(&f, v3(f.gwp[i*3],f.gwp[i*3+1],f.gwp[i*3+2])) : 1.0f;

    for (int pass = 0; pass < 2; ++pass) {
        memcpy(f.rgb, base, n*3);
        memset(f.inkm, 0, n);
        f.ink_min_contrast = pass == 0 ? 14.0f : 0.0f;
        int painted = ink_pass(&f, 0.02f, 0.86f, 0.75f);
        int in = 0, invs = 0, low = 0, zero_surf = 0;
        double mn = 1e9, mean = 0;
        for (size_t i=0;i<n;++i) {
            if (!f.inkm[i]) continue;
            if (sh[i] >= 0.9f) continue;
            double l0 = lum(base[i*3],base[i*3+1],base[i*3+2]);
            double l1 = lum(f.rgb[i*3],f.rgb[i*3+1],f.rgb[i*3+2]);
            double c = fabs(l0-l1);
            in++; mean += c; if (c<mn) mn=c; if (c<8.0) low++; if (c<0.5) invs++; if (l0<0.5) zero_surf++;
        }
        if (in) mean /= in; else mn = 0;
        printf("floor %2d: ink %d px, in shadow %d, black-surface %d | contrast min %.1f mean %.1f | <8: %d | invisible: %d\n",
               pass==0?14:0, painted, in, zero_surf, mn, mean, low, invs);
    }
    free(base); free(sh); frame_release(&f); node_free(s.root);
    return 0;
}
