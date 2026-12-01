/* wu_mask.c — the one place a mask pixel is given an owner. See wu_mask.h for why the owner is geometric. */
#include "wu_mask.h"

#include <string.h>

int wu_mask_attribute(const float *mask_z, const float *other_z, const float *scene_z,
                      int w, int h, int flat, WuMask *out)
{
    if (!mask_z || !scene_z || !out || w < 2 || h < 2) return 0;
    memset(out, 0, sizeof *out);
    out->probe_x = out->probe_y = -1;
    out->probe_gap = -1.0f;
    const float *ob = flat ? NULL : other_z;
    const int mid = h / 2;
    int lo = -1, hi = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            const float cz = mask_z[i];
            if (cz >= WU_MASK_FAR) continue;
            if (lo < 0) lo = y;
            hi = y;
            if (ob && ob[i] < WU_MASK_FAR) {
                const float d = cz - ob[i];
                if (d > WU_MASK_TOUCH_EPS) {
                    /* THE OTHER BODY OWNS THIS PIXEL: named and measured from its own depth buffer, not inferred. */
                    out->hidden++;
                    out->over++;
                    if (y >= mid) out->below++;
                    continue;
                }
                if (d > 0.0f) out->touch++;
            }
            if (scene_z[i] < cz - WU_MASK_FIT_EPS) {
                out->hidden++;
                if (y >= mid) out->below++;
                const float gap = cz - scene_z[i];
                if (gap > out->probe_gap) { out->probe_gap = gap; out->probe_x = x; out->probe_y = y; }
                continue;
            }
            out->seen++;
            if (scene_z[i] < cz + WU_MASK_FIT_EPS) out->fit++;
            else out->stray++;
        }
    }
    out->fh = lo >= 0 ? (float)(hi - lo + 1) / (float)h : 0.0f;
    return out->seen + out->hidden > 0;
}
