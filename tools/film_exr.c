/* film_exr — the beauty+Z+normals export, one frame of a film.

   Both render loops in film_cut.c write frames (the plain path and the shutter path), so this export is called from
   each. It used to live beside those loops; it is a device of its own — masked normals, a file name and a pass write
   — and moving it here is what keeps film_cut.c under the size gate (item 27). */
#include "wu_f16.h"
#include "../src/wu_frame.h"
#include "../src/wu_exr.h"
#include "film_exr.h"

/* RGB/normal stride in the channel-split copy below. */
#define FE_CH 3
#define EXR_STAGE_UNSET (-2) /* want sentinel before first env read */
#define EXR_DIR_MODE 0777        /* renders/ export dir mode */

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

void film_exr_frame(Frame *f, int k, int want, int w, int h)
{
    if (!f || want < 0 || k != want) return;
    /* A pixel no geometry touched still carries a normal, because the ink pass needs a unit vector there and dies on a
       zero one. A compositor needs the opposite: **no data**. So the mask is applied here, at the boundary, rather than
       forcing one convention on both consumers. */
    size_t n = (size_t)w * h;
    float *nrm = (float *)calloc(n * FE_CH, sizeof(float));
    if (!nrm) { printf("film_exr: no buffer for the normal mask\n"); return; }
    long covered = 0;
    for (size_t i = 0; i < n; ++i) {
        if (f->zb[i] < 1e29f) {                 /* the far sentinel frame_clear writes */
            nrm[i * FE_CH] = wu_f16_decode(f->gnrm[i * FE_CH]);
            nrm[i * FE_CH + 1] = wu_f16_decode(f->gnrm[i * FE_CH + 1]);
            nrm[i * FE_CH + 2] = wu_f16_decode(f->gnrm[i * FE_CH + 2]);
            covered++;
        }
    }
    char path[256];
    snprintf(path, sizeof(path), "renders/film_frame%03d.exr", k);
    int rc = exr_write_passes(path, f->hdr, f->zb, nrm, w, h);
    printf("film_exr: %s -> %d (%ld of %zu px covered)\n", path, rc, covered, n);
    free(nrm);
}

/* Toon-pipeline entry (WU_EXR_FRAME=<global frame>): the toon driver allocates f->hdr only when the env is set,
   and calls this right after shade_pass -- and on held frames too, from the reused buffer (hdr rides along). */
void film_exr_stage_export(Frame *f, int k, int w, int h)
{
    static int want = EXR_STAGE_UNSET;
    if (want == EXR_STAGE_UNSET) { const char *e = getenv("WU_EXR_FRAME"); want = e ? atoi(e) : -1; }
    if (want < 0 || !f || !f->hdr) return;
    mkdir("renders", EXR_DIR_MODE);
    film_exr_frame(f, k, want, w, h);
}
