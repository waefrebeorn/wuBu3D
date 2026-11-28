/* wu_grade implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_grade.h"
#include <stdio.h>
#include <string.h>




const Grade GRADE_DAY = {1.00f, {1.00f, 1.00f, 1.00f}};
const Grade GRADE_NIGHT = {0.55f, {0.62f, 0.74f, 1.18f}};
const Grade GRADE_SUNSET = {0.92f, {1.20f, 0.92f, 0.72f}};
const Grade GRADE_HORROR = {0.78f, {1.18f, 0.78f, 1.06f}};

void grade_pass(Frame *f, Grade g)
{
    int n = f->w * f->h;
    for (int i = 0; i < n; ++i) {
        float r = (float)f->rgb[i * 3] * g.exposure * g.tint.x;
        float gg = (float)f->rgb[i * 3 + 1] * g.exposure * g.tint.y;
        float b = (float)f->rgb[i * 3 + 2] * g.exposure * g.tint.z;
        f->rgb[i * 3] = to8(r);
        f->rgb[i * 3 + 1] = to8(gg);
        f->rgb[i * 3 + 2] = to8(b);
    }
}
