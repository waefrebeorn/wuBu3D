/* wu_grade implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_grade.h"
#define GRADE_CH 3 /* RGB channels per pixel */
#include <string.h>




/* The definition lives here now — that is what makes the header's `typedef struct Grade Grade;` opaque. */
struct Grade { float exposure; V3 tint; };

static const Grade G_DAY    = {1.00f, {1.00f, 1.00f, 1.00f}};
static const Grade G_NIGHT  = {0.55f, {0.62f, 0.74f, 1.18f}};
static const Grade G_SUNSET = {0.92f, {1.20f, 0.92f, 0.72f}};
static const Grade G_HORROR = {0.78f, {1.18f, 0.78f, 1.06f}};

const Grade *grade_day(void)    { return &G_DAY; }
const Grade *grade_night(void)  { return &G_NIGHT; }
const Grade *grade_sunset(void) { return &G_SUNSET; }
const Grade *grade_horror(void) { return &G_HORROR; }

Grade *grade_new(float exposure, V3 tint)
{
    Grade *g = (Grade *)malloc(sizeof *g);
    if (!g) return NULL;
    g->exposure = exposure;
    g->tint = tint;
    return g;
}

void grade_free(Grade *g) { free(g); }
float grade_exposure(const Grade *g) { return g ? g->exposure : 0.0f; }
V3 grade_tint(const Grade *g) { return g ? g->tint : v3(0, 0, 0); }

void grade_pass(Frame *f, const Grade *g)
{
    if (!f || !f->rgb || !g) return;
    int n = f->w * f->h;
    for (int i = 0; i < n; ++i) {
        float r = (float)f->rgb[i * GRADE_CH] * g->exposure * g->tint.x;
        float gg = (float)f->rgb[i * GRADE_CH + 1] * g->exposure * g->tint.y;
        float b = (float)f->rgb[i * GRADE_CH + 2] * g->exposure * g->tint.z;
        f->rgb[i * GRADE_CH] = to8(r);
        f->rgb[i * GRADE_CH + 1] = to8(gg);
        f->rgb[i * GRADE_CH + 2] = to8(b);
    }
}
