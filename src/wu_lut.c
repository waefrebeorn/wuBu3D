/* wu_lut implementation: one trilinear sampler, used by both the float and the frame entry points. */
#define _POSIX_C_SOURCE 200809L
#include "wu_lut.h"

#include <string.h>

static inline float cl01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

int lut_alloc(Lut3D *l, int size)
{
    if (!l || size < 2) return -1;
    size_t n = (size_t)size * size * size * 3;
    l->tab = (float *)malloc(n * sizeof(float));
    if (!l->tab) { l->size = 0; return -2; }
    l->size = size;
    return 0;
}

void lut_free(Lut3D *l)
{
    if (!l) return;
    free(l->tab);
    l->tab = NULL;
    l->size = 0;
}

int lut_identity(Lut3D *l)
{
    if (!l || !l->tab || l->size < 2) return -1;
    int size = l->size;
    float maxi = (float)(size - 1);
    for (int b = 0; b < size; ++b)
        for (int g = 0; g < size; ++g)
            for (int r = 0; r < size; ++r) {
                int idx = ((b * size + g) * size + r) * 3;
                l->tab[idx] = (float)r / maxi;
                l->tab[idx + 1] = (float)g / maxi;
                l->tab[idx + 2] = (float)b / maxi;
            }
    return 0;
}

/* y = lift + ((x^1/gamma) + contrast*(x-0.5)*(1-|2x-1|)) * (1-2*lift): the classic S-curve shoulder.
   Not a film emulation — it is the plumbing a measured look plugs into. */
int lut_from_curve(Lut3D *l, float contrast, float lift, float gamma)
{
    if (!l || !l->tab || l->size < 2) return -1;
    int size = l->size;
    float maxi = (float)(size - 1);
    float g = gamma > 0.01f ? gamma : 1.0f;
    for (int b = 0; b < size; ++b)
        for (int gg = 0; gg < size; ++gg)
            for (int r = 0; r < size; ++r) {
                float v[3] = {(float)r / maxi, (float)gg / maxi, (float)b / maxi};
                int idx = ((b * size + gg) * size + r) * 3;
                for (int c = 0; c < 3; ++c) {
                    float x = powf(cl01(v[c]), 1.0f / g);
                    x = x + contrast * (x - 0.5f) * (1.0f - fabsf(2.0f * x - 1.0f));
                    x = lift + x * (1.0f - 2.0f * lift);
                    l->tab[idx + c] = cl01(x);
                }
            }
    return 0;
}

/* The one sampler. Everything else in this file calls it. */
int lut_apply(const Lut3D *l, float *rgb, int n, float strength)
{
    if (!l || !l->tab || l->size < 2 || !rgb || n < 1) return -1;
    const float *tab = l->tab;
    int size = l->size;
    float s = cl01(strength);
    float maxi = (float)(size - 1);
    for (int i = 0; i < n; ++i) {
        float r = cl01(rgb[i * 3]) * maxi;
        float g = cl01(rgb[i * 3 + 1]) * maxi;
        float b = cl01(rgb[i * 3 + 2]) * maxi;
        int r0 = (int)r, g0 = (int)g, b0 = (int)b;
        if (r0 > size - 2) r0 = size - 2;
        if (g0 > size - 2) g0 = size - 2;
        if (b0 > size - 2) b0 = size - 2;
        float fr = r - (float)r0, fg = g - (float)g0, fb = b - (float)b0;
        for (int c = 0; c < 3; ++c) {
            float acc = 0.0f;
            for (int dr = 0; dr < 2; ++dr)
                for (int dg = 0; dg < 2; ++dg)
                    for (int db = 0; db < 2; ++db) {
                        int idx = (((b0 + db) * size + (g0 + dg)) * size + (r0 + dr)) * 3 + c;
                        float w = (dr ? fr : 1.0f - fr) * (dg ? fg : 1.0f - fg) * (db ? fb : 1.0f - fb);
                        acc += tab[idx] * w;
                    }
            rgb[i * 3 + c] = cl01(rgb[i * 3 + c] * (1.0f - s) + acc * s);
        }
    }
    return 0;
}

/* The engine writes 8-bit frames: convert at the edge, sample, convert back. */
int lut_apply_frame(const Lut3D *l, Frame *f, float strength)
{
    if (!l || !f || !f->rgb || f->w <= 0 || f->h <= 0) return -1;
    int n = f->w * f->h;
    float *buf = (float *)malloc((size_t)n * 3 * sizeof(float));
    if (!buf) return -2;
    for (int i = 0; i < n * 3; ++i) buf[i] = (float)f->rgb[i] * (1.0f / 255.0f);
    int rc = lut_apply(l, buf, n, strength);
    if (rc == 0)
        for (int i = 0; i < n * 3; ++i)
            f->rgb[i] = (uint8_t)(cl01(buf[i]) * 255.0f + 0.5f);
    free(buf);
    return rc;
}

int lut_write_cube(const Lut3D *l, const char *path)
{
    if (!l || !l->tab || l->size < 2 || !path) return -1;
    FILE *f = fopen(path, "w");
    if (!f) return -2;
    fprintf(f, "TITLE \"wu3d\"\nLUT_3D_SIZE %d\n", l->size);
    for (int b = 0; b < l->size; ++b)
        for (int g = 0; g < l->size; ++g)
            for (int r = 0; r < l->size; ++r) {
                int idx = ((b * l->size + g) * l->size + r) * 3;
                fprintf(f, "%.6f %.6f %.6f\n", l->tab[idx], l->tab[idx + 1], l->tab[idx + 2]);
            }
    fclose(f);
    return 0;
}

/* Reads back exactly the format above, so a look can round-trip through disk without drifting. */
int lut_read_cube(Lut3D *l, const char *path)
{
    if (!l || !path) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -2;
    char line[256];
    int size = -1;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "LUT_3D_SIZE", 11) == 0) {
            if (sscanf(line + 11, "%d", &size) != 1) size = -1;
            break;
        }
    }
    if (size < 2) { fclose(f); return -3; }
    if (lut_alloc(l, size) != 0) { fclose(f); return -2; }
    int n = size * size * size, got = 0;
    while (got < n && fgets(line, sizeof(line), f)) {
        float a, b, c;
        if (sscanf(line, "%f %f %f", &a, &b, &c) != 3) continue;   /* TITLE / comments / blanks */
        l->tab[got * 3] = a;
        l->tab[got * 3 + 1] = b;
        l->tab[got * 3 + 2] = c;
        got++;
    }
    if (got < n) { fclose(f); lut_free(l); return -4; }
    fclose(f);
    return 0;
}
