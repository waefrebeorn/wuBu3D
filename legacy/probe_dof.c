/* probe_dof — replicate the depth-of-field assertions and print the numbers behind them.

The suite kept reporting that the FOCAL stripe lost half its edge energy, which should be impossible:
CoC is zero there, so the pass copies the pixel through. This prints the depth, the CoC and the
before/after values at the stripe so the claim can be checked instead of argued about.
*/
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "wu_math.h"
#include "wu_camera.h"
#include "wu_frame.h"
#include "wu_mesh.h"
#include "wu_raster.h"
#include "wu_dof.h"

static float sharp(const Frame *f, int cx, int cy)
{
    float tv = 0;
    for (int y = cy - 12; y <= cy + 12; ++y) {
        if (y < 0 || y >= f->h) continue;
        for (int x = cx - 12; x < cx + 12; ++x) {
            if (x < 0 || x + 1 >= f->w) continue;
            int p0 = (y * f->w + x) * 3, p1 = p0 + 3;
            float d = (float)f->rgb[p0] - (float)f->rgb[p1];
            tv += d * d;
        }
    }
    return tv;
}

int main(void)
{
    int w = 240, h = 240;
    Frame f;
    if (!frame_alloc(&f, w, h, 0)) { printf("alloc failed\n"); return 1; }
    frame_clear(&f, 0, 0, 0);
    Cam cam = cam_make(v3(0, 0, 0), v3(0, 0, -1), 50.0f, w, h);
    f.lights[0] = v3(0.0f, 0.0f, 1.0f);
    f.lint[0] = 1.0f;

    uint8_t card[3] = {240, 240, 240}, stripe[3] = {10, 10, 10};
    const float near_z = -2.0f, far_z = -6.0f;
    const float near_cx = -0.50f, far_cx = 0.75f;
    const float near_s = 0.35f, far_s = 1.30f;
    for (int k = 0; k < 2; ++k) {
        float z = k ? far_z : near_z, cx = k ? far_cx : near_cx, s = k ? far_s : near_s;
        float zb = z - 0.02f;
        V3 a = v3(cx - s, -s, zb), b = v3(cx + s, -s, zb), c = v3(cx + s, s, zb), d = v3(cx - s, s, zb);
        shade_tri(&f, &cam, a, b, c, v3(0, 0, 1), card);
        shade_tri(&f, &cam, a, c, d, v3(0, 0, 1), card);
        float hw = s * 0.20f;
        V3 p0 = v3(cx - hw, -s * 0.9f, z), p1 = v3(cx + hw, -s * 0.9f, z);
        V3 p2 = v3(cx + hw, s * 0.9f, z), p3 = v3(cx - hw, s * 0.9f, z);
        shade_tri(&f, &cam, p0, p1, p2, v3(0, 0, 1), stripe);
        shade_tri(&f, &cam, p0, p2, p3, v3(0, 0, 1), stripe);
    }

    float ex, ey, ez;
    cam_project(&cam, cam_view(&cam, v3(near_cx - near_s * 0.20f, 0, near_z)), &ex, &ey, &ez);
    int nx = (int)ex, ny = (int)ey;
    cam_project(&cam, cam_view(&cam, v3(far_cx - far_s * 0.20f, 0, far_z)), &ex, &ey, &ez);
    int fx = (int)ex, fy = (int)ey;

    DofParams dp = {6.0f, 2.5f, 8.0f, 3};
    printf("near stripe at (%d,%d) zb=%.3f coc=%.3f sharp=%.0f\n", nx, ny,
           f.zb[ny * w + nx], dof_coc(&f, nx, ny, dp), sharp(&f, nx, ny));
    printf("far  stripe at (%d,%d) zb=%.3f coc=%.3f sharp=%.0f\n", fx, fy,
           f.zb[fy * w + fx], dof_coc(&f, fx, fy, dp), sharp(&f, fx, fy));

    uint8_t *snap = malloc((size_t)w * h * 3);
    memcpy(snap, f.rgb, (size_t)w * h * 3);
    int fi = (fy * w + fx) * 3;
    int before[3] = {f.rgb[fi], f.rgb[fi + 1], f.rgb[fi + 2]};
    dof_pass(&f, dp);
    printf("after: near sharp=%.0f  far sharp=%.0f\n", sharp(&f, nx, ny), sharp(&f, fx, fy));
    printf("far pixel before %d,%d,%d after %d,%d,%d  coc now %.3f\n",
           before[0], before[1], before[2], f.rgb[fi], f.rgb[fi + 1], f.rgb[fi + 2],
           dof_coc(&f, fx, fy, dp));
    {   /* which pixels in the far window actually moved? */
        int changed = 0, maxd = 0, worst_x = 0, worst_y = 0;
        for (int y = fy - 12; y <= fy + 12; ++y)
            for (int x = fx - 12; x <= fx + 12; ++x) {
                if (y < 0 || y >= h || x < 0 || x + 1 >= w) continue;
                int i3 = (y * w + x) * 3;
                int d = abs((int)snap[i3] - (int)f.rgb[i3]);
                if (d) { changed++; if (d > maxd) { maxd = d; worst_x = x; worst_y = y; } }
            }
        printf("far window pixels changed=%d max_delta=%d at (%d,%d) coc=%.2f z=%.2f\n",
               changed, maxd, worst_x, worst_y,
               dof_coc(&f, worst_x, worst_y, dp), f.zb[worst_y * w + worst_x]);
    }
    printf("row 120, x 132..152 (red), before was printed above; now:\n");
    for (int x = 132; x <= 152; ++x)
        printf("%3d:%3d(z%.2f,c%.2f) ", x, f.rgb[(120 * w + x) * 3], f.zb[120 * w + x],
               dof_coc(&f, x, 120, dp));
    printf("\n");
    free(snap);
    frame_release(&f);
    return 0;
}
