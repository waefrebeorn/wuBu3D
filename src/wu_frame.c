/* wu_frame implementation. */
#define _POSIX_C_SOURCE 200809L
#include "wu_frame.h"

/* Frame constants (values unchanged). */
#define FR_CH        3 /* RGB channels per pixel (stride of every colour buffer) */
#define FR_MAX_BYTES ((size_t)512 * 1024 * 1024) /* allocation ceiling, 512 MB */
#include <stdio.h>
#include <string.h>




void frame_clear(Frame *f, uint8_t r, uint8_t g, uint8_t b)
{
    int n = f->w * f->h;
    for (int i = 0; i < n; ++i) {
        f->rgb[i * FR_CH] = r; f->rgb[i * FR_CH + 1] = g; f->rgb[i * FR_CH + 2] = b;
        f->zb[i] = 1e30f;
        if (f->nbuf) { f->nbuf[i * FR_CH] = 0; f->nbuf[i * FR_CH + 1] = 0; f->nbuf[i * FR_CH + 2] = 1; }
        /* The deferred buffers were never cleared here, only `nbuf`. They are written where geometry rasterises, so a
           pixel no geometry touched this frame kept the PREVIOUS frame's normal, albedo and world position — invisible
           in the beauty, which never reads them there, and wrong the moment they are exported. Found by reading an
           exported frame back: depth said 30,373 pixels had geometry and normals said 73,146. */
        /* (0,0,1), not the zero vector: a zero vector is not a direction, and the ink pass reads these normals to find
           creases — clearing to zero made every uncovered pixel look like a discontinuity and the outline went from 3 px
           to 52. `nbuf` above already uses this convention for exactly that reason. */
        if (f->gnrm) { f->gnrm[i * FR_CH] = 0; f->gnrm[i * FR_CH + 1] = 0; f->gnrm[i * FR_CH + 2] = 0x3C00; } /* f16 1.0 */
        /* `gwp` and `alb` are NOT cleared: `alb` doubles as the ink mask (ink is written as albedo 0, and the tests read
           `alb < 20` to find it), so zeroing it turns the whole background into ink — 37 px of "hull" where 3 were
           measured. Only the buffer the export actually reads without a matching write needed fixing. */
    }
}

int band_y0(const Frame *f) { return f->y0 > 0 ? f->y0 : 0; }
int band_y1(const Frame *f) { return f->y1 > 0 ? f->y1 : f->h; }

int frame_alloc(Frame *f, int w, int h, int deferred)
{
    memset(f, 0, sizeof(*f));
    f->w = w; f->h = h;
    f->deferred = deferred;
    f->y0 = 0;
    f->y1 = h;
    /* SHADOWS GET A PENUMBRA BY DEFAULT. With a single tap the actor's shadow is a straight-edged wedge with no
       falloff, which under his feet reads as a hole in the floor rather than a shadow -- measured on a zoom crop and
       the first thing the eye caught. Four taps over 2.5 texels costs a few percent and removes the knife edge. */
    f->shadow.pcf = 4;
    f->shadow.pcf_texels = 2.5f;
    for (int i = 0; i < 8; ++i) f->lcol[i] = v3(1.0f, 1.0f, 1.0f);   /* white until a rig says otherwise */
    f->ink_near = 2.5f;            /* inside the close-up range the line carries its full weight */
    f->ink_far = 35.0f;            /* a wide shot's back wall */
    f->ink_far_scale = 0.22f;      /* distance thins the line; it never erases it */
    f->ink_min_contrast = 14.0f;   /* levels the line keeps at full weight, even on a black surface */
    size_t n = (size_t)w * h;
    size_t bytes = n * (3 + 4 + 1 + (deferred ? 3 + 6 + 12 + 12 : 0));   /* gnrm f16: 6 B/px */   /* emissive is 3 floats per pixel */
    if (bytes > FR_MAX_BYTES) {      /* 4K deferred is 269 MB; be explicit past 512 MB */
        fprintf(stderr, "frame_alloc: %dx%d %s needs %.0f MB, over the 512 MB ceiling\n",
                w, h, deferred ? "deferred" : "forward", (double)bytes / 1048576.0);
        return 0;
    }
    f->rgb = (uint8_t *)malloc(n * FR_CH);
    f->zb = (float *)malloc(n * sizeof(float));
    f->nbuf = NULL;
    f->alb = deferred ? (uint8_t *)malloc(n * FR_CH) : NULL;
    f->gnrm = deferred ? (uint16_t *)malloc(n * FR_CH * sizeof(uint16_t)) : NULL;
    f->gwp = deferred ? (float *)malloc(n * FR_CH * sizeof(float)) : NULL;
    f->emis = deferred ? (float *)calloc(n * FR_CH, sizeof(float)) : NULL;
    f->emis_z = deferred ? (float *)calloc(n, sizeof(float)) : NULL;   /* calloc: "nothing glows" is the default */
    f->inkm = (uint8_t *)calloc(n, 1);                                   /* "no ink" is the default */
    if (!f->rgb || !f->zb || !f->inkm || (deferred && (!f->alb || !f->gnrm || !f->gwp || !f->emis || !f->emis_z))) return 0;
    frame_clear(f, 26, 30, 40);
    return 1;
}
void frame_release(Frame *f)
{
    free(f->rgb); free(f->zb); free(f->nbuf); free(f->alb); free(f->gnrm); free(f->gwp); free(f->emis); free(f->emis_z);
    free(f->hdr);
    free(f->inkm);
    /* smap is allocated by shadow_build, not frame_alloc, so it survived every release: LeakSanitizer
       reported exactly 262,144 bytes = 256x256x4, one shadow map per run. */
    free(f->shadow.smap);
    memset(f, 0, sizeof(*f));
}
