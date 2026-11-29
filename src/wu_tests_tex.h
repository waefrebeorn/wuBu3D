/* wu_tests_tex.h — helpers shared by more than one test unit.

   `tv_at` measures edge contrast in a frame: the summed squared difference between horizontally adjacent pixels in an
   11×11 patch. Two units need it (the PCF ladder and depth of field), and it used to be a file-static in whichever unit
   happened to be written first — which meant that when the depth-of-field unit was cut out of that file, the helper
   stayed behind and the new unit did not compile.

   A `static inline` in a header is the C11 answer: one definition to maintain, no exported symbol, and no link-time
   collision when several units include it. */
#ifndef WU_TESTS_TEX_H
#define WU_TESTS_TEX_H

#include "wu_frame.h"

static inline float tv_at(const Frame *f, int w, int h, int cx, int cy)
{
    float tv = 0.0f;
    for (int yy = cy - 5; yy <= cy + 5; ++yy) {
        if (yy < 0 || yy >= h) continue;
        for (int xx = cx - 5; xx < cx + 5; ++xx) {
            if (xx < 0 || xx + 1 >= w) continue;
            int p0 = (yy * w + xx) * 3, p1 = p0 + 3;
            float dd = (float)f->rgb[p0] - (float)f->rgb[p1];
            tv += dd * dd;
        }
    }
    return tv;
}

#endif /* WU_TESTS_TEX_H */
